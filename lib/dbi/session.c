/*
 * Copyright (C) 2019-2024 by Sukchan Lee <acetcom@gmail.com>
 *
 * This file is part of Open5GS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ogs-dbi.h"

/* Find the session in the document of the subscriber */
static int subscriber_session_data(
        const char *supi, const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data)
{
    int rv = OGS_OK;
    bson_t *document = NULL;
    bson_iter_t iter;
    bson_iter_t child1_iter, child2_iter, child3_iter, child4_iter;
    const char *utf8 = NULL;
    uint32_t length = 0;
    bool found = false;

    ogs_assert(supi);
    ogs_assert(dnn);
    ogs_assert(session_data);

    document = ogs_dbi_subscriber_find(supi);
    if (!document) {
        ogs_warn("[%s] Cannot find subscriber", supi);

        rv = OGS_ERROR;
        goto out;
    }

    /* Finding Session for S_NSSAI+DNN */
    if (!bson_iter_init(&iter, document)) {
        ogs_error("bson_iter_init failed in this document");

        rv = OGS_ERROR;
        goto out;
    }

    while (bson_iter_next(&iter)) {
        const char *key = bson_iter_key(&iter);
        if (!strcmp(key, OGS_SLICE_STRING) && BSON_ITER_HOLDS_ARRAY(&iter)) {
            bson_iter_recurse(&iter, &child1_iter);
            while (bson_iter_next(&child1_iter)) {
                bool sst_presence = false;
                uint8_t sst;
                ogs_uint24_t sd;

                sst = 0;
                sd.v = OGS_S_NSSAI_NO_SD_VALUE;

                bson_iter_recurse(&child1_iter, &child2_iter);
                while (bson_iter_next(&child2_iter)) {
                    const char *child2_key = bson_iter_key(&child2_iter);

                    if (!strcmp(child2_key, OGS_SST_STRING) &&
                        BSON_ITER_HOLDS_INT32(&child2_iter)) {
                        sst_presence = true;
                        sst = bson_iter_int32(&child2_iter);
                    } else if (!strcmp(child2_key, OGS_SD_STRING) &&
                        BSON_ITER_HOLDS_UTF8(&child2_iter)) {
                        utf8 = bson_iter_utf8(&child2_iter, &length);
                        ogs_assert(utf8);
                        sd = ogs_s_nssai_sd_from_string(utf8);
                    } else if (!strcmp(child2_key, OGS_SESSION_STRING) &&
                        BSON_ITER_HOLDS_ARRAY(&child2_iter)) {
                        bson_iter_recurse(&child2_iter, &child3_iter);
                    }
                }

                if (!sst_presence) {
                    ogs_error("No SST");
                    continue;
                }

                if (s_nssai && s_nssai->sst != sst) continue;

                if (s_nssai &&
                    s_nssai->sd.v != OGS_S_NSSAI_NO_SD_VALUE &&
                    sd.v != OGS_S_NSSAI_NO_SD_VALUE) {
                    if (s_nssai->sd.v != sd.v) continue;
                }

                while (bson_iter_next(&child3_iter)) {
                    bson_iter_recurse(&child3_iter, &child4_iter);
                    while (bson_iter_next(&child4_iter)) {
                        const char *child4_key = bson_iter_key(&child4_iter);
                        if (!strcmp(child4_key, OGS_NAME_STRING) &&
                            BSON_ITER_HOLDS_UTF8(&child4_iter)) {
                            utf8 = bson_iter_utf8(&child4_iter, &length);
                            if (ogs_strncasecmp(utf8, dnn, length) == 0) {
                                found = true;
                                goto done;
                            }
                        }
                    }
                }
            }
        }
    }

done:
    if (found == false) {
        ogs_error("Cannot find SUPI[%s] S_NSSAI[SST:%d SD:0x%x] DNN[%s]",
                supi,
                s_nssai ? s_nssai->sst : 0,
                s_nssai ? s_nssai->sd.v : 0,
                dnn);

        rv = OGS_ERROR;
        goto out;
    }

    /* The PCF passes a slice, and the PCRF does not */
    rv = ogs_dbi_parse_session_data(
            &child3_iter, supi, dnn, s_nssai != NULL, session_data);
    if (rv != OGS_OK)
        ogs_error("[%s] Invalid session [%s]", supi, dnn);

out:
    if (document) bson_destroy(document);

    return rv;
}

int ogs_dbi_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data)
{
    int rv;

    ogs_assert(supi);
    ogs_assert(dnn);
    ogs_assert(session_data);

    rv = ogs_dbi_policy_session_data(
            supi, plmn_id, s_nssai, dnn, session_data);
    if (rv == OGS_NOTFOUND) {
        /* No policy matches. A subscriber that is not found is only a
         * warning, as it can be removed while the UE is attached. */
        rv = subscriber_session_data(supi, s_nssai, dnn, session_data);
        if (rv != OGS_OK)
            ogs_warn("[%s] subscriber_session_data() failed", supi);
    } else if (rv != OGS_OK) {
        /* The policy replaces the subscription. Do not look further, even if
         * the policy does not have the slice or the DNN. */
        ogs_error("[%s] ogs_dbi_policy_session_data() failed", supi);
    }

    return rv;
}

int ogs_dbi_parse_session_data(const bson_iter_t *iter,
        const char *supi, const char *dnn, bool pre_emption_required,
        ogs_session_data_t *session_data)
{
    bson_iter_t child4_iter, child5_iter, child6_iter;
    bson_iter_t child7_iter, child8_iter, child9_iter;
    const char *utf8 = NULL;
    uint32_t length = 0;
    ogs_session_t *session = NULL;

    ogs_assert(iter);
    ogs_assert(supi);
    ogs_assert(dnn);
    ogs_assert(session_data);

    session = &session_data->session;
    if (!BSON_ITER_HOLDS_DOCUMENT(iter) ||
        !bson_iter_recurse(iter, &child4_iter)) {
        ogs_error("[%s] Session [%s] is not a document", supi, dnn);
        return OGS_ERROR;
    }
    while (bson_iter_next(&child4_iter)) {
        const char *child4_key = bson_iter_key(&child4_iter);
        if (!strcmp(child4_key, OGS_NAME_STRING) &&
            BSON_ITER_HOLDS_UTF8(&child4_iter)) {
            utf8 = bson_iter_utf8(&child4_iter, &length);
            if (session->name)
                ogs_free(session->name);
            session->name = ogs_strndup(utf8, length);
            ogs_assert(session->name);
        } else if (!strcmp(child4_key, OGS_TYPE_STRING) &&
            BSON_ITER_HOLDS_INT32(&child4_iter)) {
            session->session_type = bson_iter_int32(&child4_iter);
        } else if (!strcmp(child4_key, OGS_LBO_ROAMING_ALLOWED_STRING) &&
            BSON_ITER_HOLDS_BOOL(&child4_iter)) {
            session->lbo_roaming_allowed = bson_iter_bool(&child4_iter);
        } else if (!strcmp(child4_key, OGS_QOS_STRING) &&
            BSON_ITER_HOLDS_DOCUMENT(&child4_iter)) {
            bson_iter_recurse(&child4_iter, &child5_iter);
            while (bson_iter_next(&child5_iter)) {
                const char *child5_key = bson_iter_key(&child5_iter);
                if (!strcmp(child5_key, OGS_INDEX_STRING) &&
                    BSON_ITER_HOLDS_INT32(&child5_iter)) {
                    session->qos.index = bson_iter_int32(&child5_iter);
                } else if (!strcmp(child5_key, OGS_ARP_STRING) &&
                    BSON_ITER_HOLDS_DOCUMENT(&child5_iter)) {
                    bson_iter_recurse(&child5_iter, &child6_iter);
                    while (bson_iter_next(&child6_iter)) {
                        const char *child6_key = bson_iter_key(&child6_iter);
                        if (!strcmp(child6_key, OGS_PRIORITY_LEVEL_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            session->qos.arp.priority_level =
                                bson_iter_int32(&child6_iter);
                        } else if (!strcmp(child6_key,
                                    OGS_PRE_EMPTION_CAPABILITY_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            session->qos.arp.pre_emption_capability =
                                bson_iter_int32(&child6_iter);
                        } else if (!strcmp(child6_key,
                                    OGS_PRE_EMPTION_VULNERABILITY_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            session->qos.arp.pre_emption_vulnerability =
                                bson_iter_int32(&child6_iter);
                        }
                    }
                }
            }
        } else if (!strcmp(child4_key, OGS_AMBR_STRING) &&
            BSON_ITER_HOLDS_DOCUMENT(&child4_iter)) {
            bson_iter_recurse(&child4_iter, &child5_iter);
            while (bson_iter_next(&child5_iter)) {
                const char *child5_key = bson_iter_key(&child5_iter);
                if (!strcmp(child5_key, OGS_DOWNLINK_STRING) &&
                        BSON_ITER_HOLDS_DOCUMENT(&child5_iter)) {
                    uint8_t unit = 0;
                    int n;

                    bson_iter_recurse(&child5_iter, &child6_iter);
                    while (bson_iter_next(&child6_iter)) {
                        const char *child6_key = bson_iter_key(&child6_iter);
                        if (!strcmp(child6_key, OGS_VALUE_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            session->ambr.downlink =
                                bson_iter_int32(&child6_iter);
                        } else if (!strcmp(child6_key, OGS_UNIT_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            unit = bson_iter_int32(&child6_iter);
                        }
                    }

                    for (n = 0; n < unit; n++)
                        session->ambr.downlink *= 1000;
                } else if (!strcmp(child5_key, OGS_UPLINK_STRING) &&
                        BSON_ITER_HOLDS_DOCUMENT(&child5_iter)) {
                    uint8_t unit = 0;
                    int n;

                    bson_iter_recurse(&child5_iter, &child6_iter);
                    while (bson_iter_next(&child6_iter)) {
                        const char *child6_key = bson_iter_key(&child6_iter);
                        if (!strcmp(child6_key, OGS_VALUE_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            session->ambr.uplink =
                                bson_iter_int32(&child6_iter);
                        } else if (!strcmp(child6_key, OGS_UNIT_STRING) &&
                            BSON_ITER_HOLDS_INT32(&child6_iter)) {
                            unit = bson_iter_int32(&child6_iter);
                        }
                    }

                    for (n = 0; n < unit; n++)
                        session->ambr.uplink *= 1000;
                }

            }
        } else if (!strcmp(child4_key, OGS_IPV4_FRAMED_ROUTES_STRING) &&
            BSON_ITER_HOLDS_ARRAY(&child4_iter)) {
            int i = 0;

            /*
             * Framed routes are subscriber data and the same field is also
             * parsed by ogs_dbi_subscription_data() (lib/dbi/subscription.c).
             * They are read here as well because in EPC only the PCRF can
             * deliver them to the PGW-C: S6a and GTPv2 have no room for them,
             * so the PCRF sends them in the Gx CCA (Framed-Route /
             * Framed-IPv6-Route). See the comment on ogs_session_t in
             * lib/proto/types.h.
             *
             * The PCF also goes through this function but does not use the
             * result: in 5GC the SMF gets framed routes from the UDM.
             *
             * session_data is memset() by the caller, so there is nothing to
             * free before allocating.
             */
            session->ipv4_framed_routes = ogs_calloc(
                    OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                    sizeof(session->ipv4_framed_routes[0]));
            ogs_assert(session->ipv4_framed_routes);

            bson_iter_recurse(&child4_iter, &child5_iter);
            while (bson_iter_next(&child5_iter) &&
                    i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI) {
                const char *route;

                if (!BSON_ITER_HOLDS_UTF8(&child5_iter))
                    continue;
                route = bson_iter_utf8(&child5_iter, &length);
                session->ipv4_framed_routes[i] = ogs_strndup(route, length);
                ogs_assert(session->ipv4_framed_routes[i]);
                i++;
            }
        } else if (!strcmp(child4_key, OGS_IPV6_FRAMED_ROUTES_STRING) &&
            BSON_ITER_HOLDS_ARRAY(&child4_iter)) {
            int i = 0;

            /* Same as ipv4_framed_routes above */
            session->ipv6_framed_routes = ogs_calloc(
                    OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                    sizeof(session->ipv6_framed_routes[0]));
            ogs_assert(session->ipv6_framed_routes);

            bson_iter_recurse(&child4_iter, &child5_iter);
            while (bson_iter_next(&child5_iter) &&
                    i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI) {
                const char *route;

                if (!BSON_ITER_HOLDS_UTF8(&child5_iter))
                    continue;
                route = bson_iter_utf8(&child5_iter, &length);
                session->ipv6_framed_routes[i] = ogs_strndup(route, length);
                ogs_assert(session->ipv6_framed_routes[i]);
                i++;
            }
        } else if (!strcmp(child4_key, OGS_PCC_RULE_STRING) &&
            BSON_ITER_HOLDS_ARRAY(&child4_iter)) {
            int i;

            /* Free all PCC Rule present in the session */
            for (i = 0; i < session_data->num_of_pcc_rule; i++)
                OGS_PCC_RULE_FREE(&session_data->pcc_rule[i]);

            session_data->num_of_pcc_rule = 0;
            bson_iter_recurse(&child4_iter, &child5_iter);
            while (bson_iter_next(&child5_iter)) {
                ogs_pcc_rule_t *pcc_rule = NULL;
                int32_t capability = 0, vulnerability = 0;

                if (session_data->num_of_pcc_rule >= OGS_MAX_NUM_OF_PCC_RULE) {
                    ogs_error("[%s] Ignore PCC Rule; max %d reached",
                            supi, OGS_MAX_NUM_OF_PCC_RULE);
                    break;
                }
                pcc_rule = &session_data->pcc_rule[session_data->num_of_pcc_rule];

                /* Include the current rule in caller cleanup on a parse error. */
                session_data->num_of_pcc_rule++;
                if (!BSON_ITER_HOLDS_DOCUMENT(&child5_iter) ||
                    !bson_iter_recurse(&child5_iter, &child6_iter)) {
                    ogs_error("Invalid PCC rule [%d] for SUPI[%s] DNN[%s]",
                            session_data->num_of_pcc_rule - 1, supi, dnn);
                    return OGS_ERROR;
                }
                while (bson_iter_next(&child6_iter)) {
                    const char *child6_key = bson_iter_key(&child6_iter);

                    if (!strcmp(child6_key, OGS_QOS_STRING) &&
                        BSON_ITER_HOLDS_DOCUMENT(&child6_iter)) {
                        bson_iter_recurse(&child6_iter, &child7_iter);
                        while (bson_iter_next(&child7_iter)) {
                            const char *child7_key =
                                bson_iter_key(&child7_iter);
                            if (!strcmp(child7_key, OGS_INDEX_STRING) &&
                                BSON_ITER_HOLDS_INT32(&child7_iter)) {
                                pcc_rule->qos.index =
                                    bson_iter_int32(&child7_iter);
                            } else if (!strcmp(child7_key, OGS_ARP_STRING) &&
                                BSON_ITER_HOLDS_DOCUMENT(&child7_iter)) {
                                bson_iter_recurse(&child7_iter, &child8_iter);
                                while (bson_iter_next(&child8_iter)) {
                                    const char *child8_key =
                                        bson_iter_key(&child8_iter);
                                    if (!strcmp(child8_key,
                                                OGS_PRIORITY_LEVEL_STRING) &&
                                        BSON_ITER_HOLDS_INT32(&child8_iter)) {
                                        pcc_rule->qos.arp.priority_level =
                                            bson_iter_int32(&child8_iter);
                                    } else if (!strcmp(child8_key,
                                        OGS_PRE_EMPTION_CAPABILITY_STRING) &&
                                        BSON_ITER_HOLDS_INT32(&child8_iter)) {
                                        capability =
                                                bson_iter_int32(&child8_iter);
                                    } else if (!strcmp(child8_key,
                                        OGS_PRE_EMPTION_VULNERABILITY_STRING) &&
                                        BSON_ITER_HOLDS_INT32(&child8_iter)) {
                                        vulnerability =
                                            bson_iter_int32(&child8_iter);
                                    }
                                }
                            } else if (!strcmp(child7_key, OGS_MBR_STRING) &&
                                BSON_ITER_HOLDS_DOCUMENT(&child7_iter)) {
                                bson_iter_recurse(&child7_iter, &child8_iter);
                                while (bson_iter_next(&child8_iter)) {
                                    const char *child8_key =
                                        bson_iter_key(&child8_iter);
                                    if (!strcmp(child8_key,
                                                OGS_DOWNLINK_STRING) &&
                                        BSON_ITER_HOLDS_DOCUMENT(
                                            &child8_iter)) {
                                        uint8_t unit = 0;
                                        int n;

                                        bson_iter_recurse(
                                                &child8_iter, &child9_iter);
                                        while (bson_iter_next(&child9_iter)) {
                                            const char *child9_key =
                                                bson_iter_key(&child9_iter);
                                            if (!strcmp(child9_key,
                                                        OGS_VALUE_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                pcc_rule->qos.mbr.downlink =
                                                    bson_iter_int32(
                                                            &child9_iter);
                                            } else if (!strcmp(child9_key,
                                                        OGS_UNIT_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                unit = bson_iter_int32(
                                                        &child9_iter);
                                            }
                                        }

                                        for (n = 0; n < unit; n++)
                                            pcc_rule->qos.mbr.downlink *= 1000;

                                    } else if (!strcmp(child8_key,
                                                OGS_UPLINK_STRING) &&
                                        BSON_ITER_HOLDS_DOCUMENT(
                                            &child8_iter)) {
                                        uint8_t unit = 0;
                                        int n;

                                        bson_iter_recurse(
                                                &child8_iter, &child9_iter);
                                        while (bson_iter_next(&child9_iter)) {
                                            const char *child9_key =
                                                bson_iter_key(&child9_iter);
                                            if (!strcmp(child9_key,
                                                        OGS_VALUE_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                pcc_rule->qos.mbr.uplink =
                                                    bson_iter_int32(
                                                            &child9_iter);
                                            } else if (!strcmp(child9_key,
                                                        OGS_UNIT_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                unit = bson_iter_int32(
                                                        &child9_iter);
                                            }
                                        }

                                        for (n = 0; n < unit; n++)
                                            pcc_rule->qos.mbr.uplink *= 1000;
                                    }
                                }
                            } else if (!strcmp(child7_key, OGS_GBR_STRING) &&
                                BSON_ITER_HOLDS_DOCUMENT(&child7_iter)) {
                                bson_iter_recurse(&child7_iter, &child8_iter);
                                while (bson_iter_next(&child8_iter)) {
                                    const char *child8_key =
                                        bson_iter_key(&child8_iter);
                                    if (!strcmp(child8_key,
                                                OGS_DOWNLINK_STRING) &&
                                        BSON_ITER_HOLDS_DOCUMENT(
                                            &child8_iter)) {
                                        uint8_t unit = 0;
                                        int n;

                                        bson_iter_recurse(
                                                &child8_iter, &child9_iter);
                                        while (bson_iter_next(&child9_iter)) {
                                            const char *child9_key =
                                                bson_iter_key(&child9_iter);
                                            if (!strcmp(child9_key,
                                                        OGS_VALUE_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                pcc_rule->qos.gbr.downlink =
                                                    bson_iter_int32(
                                                            &child9_iter);
                                            } else if (!strcmp(child9_key,
                                                        OGS_UNIT_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                unit = bson_iter_int32(
                                                        &child9_iter);
                                            }
                                        }

                                        for (n = 0; n < unit; n++)
                                            pcc_rule->qos.gbr.downlink *= 1000;

                                    } else if (!strcmp(child8_key,
                                                OGS_UPLINK_STRING) &&
                                        BSON_ITER_HOLDS_DOCUMENT(
                                            &child8_iter)) {
                                        uint8_t unit = 0;
                                        int n;

                                        bson_iter_recurse(
                                                &child8_iter, &child9_iter);
                                        while (bson_iter_next(&child9_iter)) {
                                            const char *child9_key =
                                                bson_iter_key(&child9_iter);
                                            if (!strcmp(child9_key,
                                                        OGS_VALUE_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                pcc_rule->qos.gbr.uplink =
                                                    bson_iter_int32(
                                                            &child9_iter);
                                            } else if (!strcmp(child9_key,
                                                        OGS_UNIT_STRING) &&
                                                BSON_ITER_HOLDS_INT32(
                                                    &child9_iter)) {
                                                unit = bson_iter_int32(
                                                        &child9_iter);
                                            }
                                        }

                                        for (n = 0; n < unit; n++)
                                            pcc_rule->qos.gbr.uplink *= 1000;
                                    }
                                }
                            }
                        }
                    } else if (!strcmp(child6_key, OGS_FLOW_STRING) &&
                        BSON_ITER_HOLDS_ARRAY(&child6_iter)) {
                        bson_iter_recurse(&child6_iter, &child7_iter);
                        while (bson_iter_next(&child7_iter)) {
                            ogs_flow_t *flow = NULL;
                            const char *description = NULL;
                            int32_t direction = 0;

                            if (pcc_rule->num_of_flow >=
                                OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE) {
                                ogs_error("[%s] Ignore Flow; max %d reached",
                                        supi, OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE);
                                break;
                            }
                            flow = &pcc_rule->flow[pcc_rule->num_of_flow];

                            if (!BSON_ITER_HOLDS_DOCUMENT(&child7_iter) ||
                                !bson_iter_recurse(&child7_iter, &child8_iter)) {
                                ogs_error("Invalid flow [%d] in PCC rule [%d] "
                                        "for SUPI[%s] DNN[%s]", pcc_rule->num_of_flow,
                                        session_data->num_of_pcc_rule - 1, supi, dnn);
                                return OGS_ERROR;
                            }
                            while (bson_iter_next(&child8_iter)) {
                                const char *child8_key =
                                    bson_iter_key(&child8_iter);
                                if (!strcmp(child8_key, OGS_DIRECTION_STRING) &&
                                    BSON_ITER_HOLDS_INT32(&child8_iter)) {
                                    direction =
                                        bson_iter_int32(&child8_iter);
                                } else if (!strcmp(child8_key,
                                            OGS_DESCRIPTION_STRING) &&
                                    BSON_ITER_HOLDS_UTF8(&child8_iter)) {
                                    description = bson_iter_utf8(
                                            &child8_iter, NULL);
                                }
                            }

                            /* Validate the BSON integer before narrowing it.
                             * Only publish flows that cleanup can free. */
                            if (!description || !description[0]) {
                                ogs_error("Missing PCC flow description: "
                                        "SUPI[%s] DNN[%s] rule[%d] flow[%d]",
                                        supi, dnn, session_data->num_of_pcc_rule - 1,
                                        pcc_rule->num_of_flow);
                                return OGS_ERROR;
                            }
                            if (direction != OGS_FLOW_UPLINK_ONLY &&
                                direction != OGS_FLOW_DOWNLINK_ONLY &&
                                direction != OGS_FLOW_BIDIRECTIONAL) {
                                ogs_error("Invalid PCC flow direction [%d]: "
                                        "SUPI[%s] DNN[%s] rule[%d] flow[%d]",
                                        direction, supi, dnn, session_data->num_of_pcc_rule - 1,
                                        pcc_rule->num_of_flow);
                                return OGS_ERROR;
                            }
                            flow->direction = direction;
                            flow->description = ogs_strdup(description);
                            ogs_assert(flow->description);
                            pcc_rule->num_of_flow++;
                        }
                    }
                }

                /* The PCF needs explicit SBI ARP values. In EPC, Gx supplies
                 * defaults. */
                if (pre_emption_required &&
                    ((capability != OGS_5GC_PRE_EMPTION_DISABLED &&
                      capability != OGS_5GC_PRE_EMPTION_ENABLED) ||
                     (vulnerability != OGS_5GC_PRE_EMPTION_DISABLED &&
                      vulnerability != OGS_5GC_PRE_EMPTION_ENABLED))) {
                    ogs_error("Invalid PCC ARP for SUPI[%s] DNN[%s] rule[%d]: "
                            "capability[%d] vulnerability[%d]", supi, dnn,
                            session_data->num_of_pcc_rule - 1, capability, vulnerability);
                    return OGS_ERROR;
                }
                pcc_rule->qos.arp.pre_emption_capability = capability;
                pcc_rule->qos.arp.pre_emption_vulnerability = vulnerability;

                /* EPC: Charing-Rule-Name */
                ogs_assert(!pcc_rule->name);
                pcc_rule->name = ogs_msprintf("%s-g%d", dnn, session_data->num_of_pcc_rule);
                ogs_assert(pcc_rule->name);

                /* 5GC: PCC-Rule-Id */
                ogs_assert(!pcc_rule->id);
                pcc_rule->id = ogs_msprintf("%s-n%d", dnn, session_data->num_of_pcc_rule);
                ogs_assert(pcc_rule->id);

                pcc_rule->precedence = session_data->num_of_pcc_rule;
            }
        }
    }

    return OGS_OK;
}
