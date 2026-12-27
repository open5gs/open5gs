/*
 * Copyright (C) 2026 by Sukchan Lee <acetcom@gmail.com>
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
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "yaml-document-private.h"

/*
 * A policy is converted to a document, and its sessions are read by the code
 * that reads the sessions of a subscriber. The result is stored in policy.c,
 * where the PCF and PCRF look for the policy of a UE. How the slice and session
 * of a policy are found is not the same as for a subscriber.
 */

static const ogs_dbi_field_t session_fields[] = {
    { .key = OGS_NAME_STRING, .type = OGS_DBI_FIELD_STRING,
        .max = OGS_MAX_DNN_LEN, .required = true },
    { .key = OGS_TYPE_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = OGS_PDU_SESSION_TYPE_IPV4V6, .required = true },
    { .key = OGS_AMBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields, .required = true },
    { .key = OGS_QOS_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_session_qos_fields, .required = true },
    { .key = OGS_PCC_RULE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_pcc_rule_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_PCC_RULE },
    { .key = NULL },
};

static const ogs_dbi_field_t slice_fields[] = {
    { .key = OGS_SST_STRING, .type = OGS_DBI_FIELD_INT32, .max = UINT8_MAX,
        .required = true },
    { .key = OGS_SD_STRING, .type = OGS_DBI_FIELD_HEX, .max = 6 },
    { .key = OGS_DEFAULT_INDICATOR_STRING, .type = OGS_DBI_FIELD_BOOL },
    { .key = OGS_SESSION_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t plmn_id_fields[] = {
    { .key = "mcc", .type = OGS_DBI_FIELD_BCD, .min = 3, .max = 3,
        .required = true },
    { .key = "mnc", .type = OGS_DBI_FIELD_BCD, .min = 2, .max = 3,
        .required = true },
    { .key = NULL },
};

/* policy_add() reads supi_range. It also checks that there is a supi_range or
 * a plmn_id. */
static const ogs_dbi_field_t policy_fields[] = {
    { .key = "supi_range", .type = OGS_DBI_FIELD_CUSTOM },
    { .key = "plmn_id", .type = OGS_DBI_FIELD_OBJECT,
        .child = plmn_id_fields },
    { .key = OGS_SLICE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = slice_fields, .max_num_of_item = OGS_MAX_NUM_OF_SLICE,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t pcrf_policy_fields[] = {
    { .key = "supi_range", .type = OGS_DBI_FIELD_CUSTOM, .required = true },
    { .key = OGS_SESSION_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static void session_log(const ogs_session_data_t *session_data)
{
    int i, j;

    ogs_assert(session_data);

    ogs_info("NAME[%s]", session_data->session.name);
    ogs_info("QCI[%d]", session_data->session.qos.index);
    ogs_info("ARP[%d:%d:%d]",
            session_data->session.qos.arp.priority_level,
            session_data->session.qos.arp.pre_emption_capability,
            session_data->session.qos.arp.pre_emption_vulnerability);
    ogs_info("AMBR[Downlink:%lld:Uplink:%lld]",
            (long long)session_data->session.ambr.downlink,
            (long long)session_data->session.ambr.uplink);

    for (i = 0; i < session_data->num_of_pcc_rule; i++) {
        const ogs_pcc_rule_t *pcc_rule = &session_data->pcc_rule[i];

        ogs_info("PCC_RULE[%d]", i+1);
        ogs_info("  ID[%s]", pcc_rule->id);
        ogs_info("  NAME[%s]", pcc_rule->name);
        ogs_info("  QCI[%d]", pcc_rule->qos.index);
        ogs_info("  ARP[%d:%d:%d]",
                pcc_rule->qos.arp.priority_level,
                pcc_rule->qos.arp.pre_emption_capability,
                pcc_rule->qos.arp.pre_emption_vulnerability);
        ogs_info("  MBR[Downlink:%lld:Uplink:%lld]",
                (long long)pcc_rule->qos.mbr.downlink,
                (long long)pcc_rule->qos.mbr.uplink);
        ogs_info("  GBR[Downlink:%lld:Uplink:%lld]",
                (long long)pcc_rule->qos.gbr.downlink,
                (long long)pcc_rule->qos.gbr.uplink);
        ogs_info("  NUM_OF_FLOW [%d]", pcc_rule->num_of_flow);

        for (j = 0; j < pcc_rule->num_of_flow; j++) {
            ogs_info("    DIRECTION[%d]", pcc_rule->flow[j].direction);
            ogs_info("    DESCRIPTION[%s]", pcc_rule->flow[j].description);
        }
    }
}

/* Add the sessions in the list that parent points to */
static int sessions_add(
        ogs_dbi_policy_slice_t *slice, const bson_iter_t *parent)
{
    int rv;
    bson_iter_t list, iter, name_iter;

    ogs_assert(slice);
    ogs_assert(parent);

    /* The table of fields has checked the types and required keys */
    ogs_assert(bson_iter_recurse(parent, &list));
    while (bson_iter_next(&list)) {
        const char *name = NULL;
        ogs_dbi_policy_session_t *session = NULL;

        ogs_assert(bson_iter_recurse(&list, &iter));
        ogs_assert(bson_iter_find_descendant(
                    &iter, OGS_NAME_STRING, &name_iter));
        name = bson_iter_utf8(&name_iter, NULL);

        session = ogs_dbi_policy_session_add(slice, name);
        if (!session) {
            ogs_error("ogs_dbi_policy_session_add() failed [DNN:%s]", name);
            return OGS_ERROR;
        }

        rv = ogs_dbi_parse_session_data(
                &list, "policy", name, true, &session->data);
        if (rv != OGS_OK) {
            ogs_error("ogs_dbi_parse_session_data() failed [DNN:%s]",
                    name);
            return rv;
        }

        session_log(&session->data);
    }

    return OGS_OK;
}

/* Add the slice that parent points to */
static int slice_add(
        ogs_dbi_policy_t *policy, const bson_iter_t *parent)
{
    int rv;
    bson_iter_t iter, session_iter;
    ogs_s_nssai_t s_nssai;
    bool default_indicator = false;
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(policy);
    ogs_assert(parent);

    memset(&s_nssai, 0, sizeof(s_nssai));
    s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    ogs_assert(bson_iter_recurse(parent, &iter));
    while (bson_iter_next(&iter)) {
        const char *key = bson_iter_key(&iter);

        if (!strcmp(key, OGS_SST_STRING))
            s_nssai.sst = bson_iter_int32(&iter);
        else if (!strcmp(key, OGS_SD_STRING))
            s_nssai.sd.v =
                ogs_s_nssai_sd_from_string(bson_iter_utf8(&iter, NULL)).v;
        else if (!strcmp(key, OGS_DEFAULT_INDICATOR_STRING))
            default_indicator = bson_iter_bool(&iter);
    }

    slice = ogs_dbi_policy_slice_add(policy, &s_nssai);
    if (!slice) {
        ogs_error("ogs_dbi_policy_slice_add() failed [SST:%d,SD:0x%x]",
                s_nssai.sst, s_nssai.sd.v);
        return OGS_ERROR;
    }
    slice->data.default_indicator = default_indicator;

    ogs_assert(bson_iter_recurse(parent, &iter));
    ogs_assert(bson_iter_find_descendant(
                &iter, OGS_SESSION_STRING, &session_iter));
    rv = sessions_add(slice, &session_iter);
    if (rv != OGS_OK)
        ogs_error("sessions_add() failed [SST:%d,SD:0x%x]",
                s_nssai.sst, s_nssai.sd.v);

    return rv;
}

static int slices_add(
        ogs_dbi_policy_t *policy, const bson_t *document)
{
    int rv;
    bson_iter_t iter, list;

    ogs_assert(policy);
    ogs_assert(document);

    ogs_assert(bson_iter_init_find(&iter, document, OGS_SLICE_STRING));
    ogs_assert(bson_iter_recurse(&iter, &list));
    while (bson_iter_next(&list)) {
        rv = slice_add(policy, &list);
        if (rv != OGS_OK) {
            ogs_error("slice_add() failed");
            return rv;
        }
    }

    return OGS_OK;
}

/* pcrf.policy has its sessions directly under the policy. EPC has no S-NSSAI,
 * so put them in a default slice. */
static int pcrf_sessions_add(
        ogs_dbi_policy_t *policy, const bson_t *document)
{
    int rv;
    bson_iter_t iter;
    ogs_s_nssai_t s_nssai;
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(policy);
    ogs_assert(document);

    s_nssai.sst = 1;
    s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    slice = ogs_dbi_policy_slice_add(policy, &s_nssai);
    if (!slice) {
        ogs_error("ogs_dbi_policy_slice_add() failed");
        return OGS_ERROR;
    }
    slice->data.default_indicator = true;

    ogs_assert(bson_iter_init_find(&iter, document, OGS_SESSION_STRING));
    rv = sessions_add(slice, &iter);
    if (rv != OGS_OK)
        ogs_error("sessions_add() failed");

    return rv;
}

/*
 * Parse one or more ranges, such as 999700000000001-999700000099999. Both start
 * and end must be provided, and start must not be greater than end.
 */
static int supi_range_parse(
        ogs_yaml_iter_t *parent, ogs_supi_range_t *supi_range)
{
    ogs_yaml_iter_t range_iter;

    ogs_assert(parent);
    ogs_assert(supi_range);

    memset(supi_range, 0, sizeof(ogs_supi_range_t));

    if (ogs_yaml_iter_recurse_values(parent, &range_iter) != OGS_OK) {
        ogs_error("Cannot read supi_range");
        return OGS_ERROR;
    }

    do {
        char *v = NULL;
        char *start_str = NULL, *end_str = NULL;

        if (ogs_yaml_iter_type(&range_iter) == YAML_SEQUENCE_NODE) {
            if (!ogs_yaml_iter_next(&range_iter))
                break;
        }

        v = (char *)ogs_yaml_iter_value(&range_iter);

        if (v) {
            if (supi_range->num >= OGS_MAX_NUM_OF_SUPI_RANGE) {
                ogs_error("Too many entries in supi_range, up to %d",
                        OGS_MAX_NUM_OF_SUPI_RANGE);
                return OGS_ERROR;
            }

            /* Split the string on '-' */
            start_str = strsep(&v, "-");
            if (start_str == NULL || strlen(start_str) == 0) {
                ogs_error("No starter bound in supi_range");
                return OGS_ERROR;
            }

            end_str = v;
            if (end_str == NULL || strlen(end_str) == 0) {
                ogs_error("No upper bound in supi_range: %s", start_str);
                return OGS_ERROR;
            }

            if (ogs_uint64_from_string_decimal(
                        &supi_range->start[supi_range->num],
                        start_str) == false) {
                ogs_error("Invalid supi_range starter bound: %s", start_str);
                return OGS_ERROR;
            }
            if (ogs_uint64_from_string_decimal(
                        &supi_range->end[supi_range->num],
                        end_str) == false) {
                ogs_error("Invalid supi_range upper bound: %s", end_str);
                return OGS_ERROR;
            }

            if (supi_range->start[supi_range->num] >
                    supi_range->end[supi_range->num]) {
                ogs_error("Invalid supi_range: %s is greater than %s",
                        start_str, end_str);
                return OGS_ERROR;
            }

            supi_range->num++;
        }

    } while (ogs_yaml_iter_type(&range_iter) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

/* Leave supi_range->num as 0 if there is no supi_range */
static int supi_range_read(
        const ogs_yaml_iter_t *policy, ogs_supi_range_t *supi_range)
{
    int rv;
    ogs_yaml_iter_t iter;

    ogs_assert(policy);
    ogs_assert(supi_range);

    memset(supi_range, 0, sizeof(*supi_range));

    memcpy(&iter, policy, sizeof(iter));
    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);

        if (!key) {
            ogs_error("Invalid key in policy");
            return OGS_ERROR;
        }
        if (strcmp(key, "supi_range"))
            continue;

        rv = supi_range_parse(&iter, supi_range);
        if (rv != OGS_OK) {
            ogs_error("supi_range_parse() failed");
            return rv;
        }
        /* An empty list would make the policy apply to every SUPI */
        if (!supi_range->num) {
            ogs_error("At least 1 range is required in `supi_range`");
            return OGS_ERROR;
        }

        /* The caller rejects a second supi_range */
        break;
    }

    return OGS_OK;
}

/* Return false if there is no plmn_id */
static bool plmn_id_read(const bson_t *document, ogs_plmn_id_t *plmn_id)
{
    bson_iter_t iter, mcc, mnc;
    const char *mnc_string = NULL;

    ogs_assert(document);
    ogs_assert(plmn_id);

    if (!bson_iter_init_find(&iter, document, "plmn_id"))
        return false;

    ogs_assert(bson_iter_init(&iter, document));
    ogs_assert(bson_iter_find_descendant(&iter, "plmn_id.mcc", &mcc));
    ogs_assert(bson_iter_init(&iter, document));
    ogs_assert(bson_iter_find_descendant(&iter, "plmn_id.mnc", &mnc));

    mnc_string = bson_iter_utf8(&mnc, NULL);
    ogs_plmn_id_build(plmn_id, atoi(bson_iter_utf8(&mcc, NULL)),
            atoi(mnc_string), strlen(mnc_string));

    return true;
}

static int policy_add(ogs_yaml_iter_t *iter, bool pcrf_format)
{
    int rv;
    bson_t *document = NULL;
    ogs_supi_range_t supi_range;
    ogs_plmn_id_t plmn_id;
    bool plmn_id_presence;
    ogs_dbi_policy_t *policy = NULL;

    ogs_assert(iter);

    rv = supi_range_read(iter, &supi_range);
    if (rv != OGS_OK) {
        ogs_error("supi_range_read() failed");
        return rv;
    }

    document = bson_new();

    rv = ogs_dbi_append_yaml_mapping(document,
            pcrf_format ? pcrf_policy_fields : policy_fields, iter);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_append_yaml_mapping() failed");
        goto out;
    }

    plmn_id_presence = plmn_id_read(document, &plmn_id);
    if (!supi_range.num && !plmn_id_presence) {
        ogs_error("No supi_range or plmn_id in policy");
        rv = OGS_ERROR;
        goto out;
    }

    /* On failure, ogs_dbi_policy_final() removes the policy */
    policy = ogs_dbi_policy_add(
            supi_range.num ? &supi_range : NULL,
            plmn_id_presence ? &plmn_id : NULL);
    if (!policy) {
        ogs_error("ogs_dbi_policy_add() failed");
        rv = OGS_ERROR;
        goto out;
    }

    if (pcrf_format)
        rv = pcrf_sessions_add(policy, document);
    else
        rv = slices_add(policy, document);
    if (rv != OGS_OK)
        ogs_error("Cannot add the sessions of the policy");

out:
    bson_destroy(document);

    return rv;
}

static int policies_check(void)
{
    ogs_dbi_policy_t *policy = NULL;

    ogs_list_for_each(&ogs_dbi_policy_self()->policy_list, policy) {
        ogs_dbi_policy_slice_t *slice = NULL;
        bool default_indicator = false;

        ogs_list_for_each(&policy->slice_list, slice) {
            if (slice->data.default_indicator == true)
                default_indicator = true;

            if (ogs_list_count(&slice->sess_list) == 0) {
                ogs_error("At least 1 Session is required");
                return OGS_ERROR;
            }
        }

        if (default_indicator == false) {
            ogs_error("At least 1 Default S-NSSAI is required");
            return OGS_ERROR;
        }
    }

    return OGS_OK;
}

static int policies_add(ogs_yaml_iter_t *parent, bool pcrf_format)
{
    int rv;
    int index = 0;
    ogs_yaml_iter_t list, iter;

    ogs_assert(parent);

    /* pcf.yaml or pcrf.yaml has the key twice. ogs_dbi_parse_policy_file()
     * has checked that policy_file is not used in addition. */
    if (ogs_dbi_policy_self()->policy_presence) {
        ogs_error("Duplicate key `policy`");
        return OGS_ERROR;
    }
    ogs_dbi_policy_self()->policy_presence = true;

    ogs_yaml_iter_recurse(parent, &list);
    rv = ogs_yaml_iter_require_type(
            &list, OGS_POLICY_STRING, YAML_SEQUENCE_NODE);
    if (rv != OGS_OK) {
        ogs_error("Expected a list for `policy`");
        return rv;
    }

    while (ogs_yaml_iter_next(&list)) {
        ogs_yaml_iter_recurse(&list, &iter);
        rv = ogs_yaml_iter_require_type(
                &iter, OGS_POLICY_STRING, YAML_MAPPING_NODE);
        if (rv != OGS_OK) {
            ogs_error("Expected a mapping for `policy[%d]`", index);
            return rv;
        }

        rv = policy_add(&iter, pcrf_format);
        if (rv != OGS_OK) {
            ogs_error("Invalid `policy[%d]`", index);
            return rv;
        }

        index++;
    }

    rv = policies_check();
    if (rv != OGS_OK)
        ogs_error("policies_check() failed");

    return rv;
}

int ogs_dbi_parse_policy_conf(ogs_yaml_iter_t *parent)
{
    return policies_add(parent, false);
}

int ogs_dbi_parse_pcrf_policy_conf(ogs_yaml_iter_t *parent)
{
    return policies_add(parent, true);
}

static ogs_dbi_media_type_e media_type_from_string(const char *string)
{
    ogs_assert(string);

    if (!strcmp(string, "audio"))
        return OGS_DBI_MEDIA_TYPE_AUDIO;
    if (!strcmp(string, "video"))
        return OGS_DBI_MEDIA_TYPE_VIDEO;
    if (!strcmp(string, "control"))
        return OGS_DBI_MEDIA_TYPE_CONTROL;
    if (!strcmp(string, "application"))
        return OGS_DBI_MEDIA_TYPE_APPLICATION;

    return OGS_DBI_MEDIA_TYPE_NONE;
}

int ogs_dbi_parse_qos_profiles_conf(ogs_yaml_iter_t *parent)
{
    ogs_yaml_iter_t profile_array, profile_iter;
    ogs_dbi_policy_context_t *self = ogs_dbi_policy_self();

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &profile_array);
    do {
        const char *reference = NULL;
        const char *media_type_string = NULL;
        const char *qos_index_string = NULL;
        const char *name = NULL; /* Identifies the entry in the logs */
        ogs_dbi_media_type_e media_type = OGS_DBI_MEDIA_TYPE_NONE;
        ogs_dbi_qos_profile_t *qos_profile = NULL;
        char *end = NULL;
        long qos_index = 0;

        OGS_YAML_ARRAY_NEXT(&profile_array, &profile_iter);
        while (ogs_yaml_iter_next(&profile_iter)) {
            const char *profile_key = ogs_yaml_iter_key(&profile_iter);
            if (!profile_key) {
                ogs_error("Invalid key in qos_profiles");
                return OGS_ERROR;
            }

            if (!strcmp(profile_key, "reference")) {
                reference = ogs_yaml_iter_value(&profile_iter);
                if (!reference) {
                    ogs_error("Cannot read qos_profiles.reference");
                    return OGS_ERROR;
                }
            } else if (!strcmp(profile_key, "media_type")) {
                media_type_string = ogs_yaml_iter_value(&profile_iter);
                if (!media_type_string) {
                    ogs_error("Cannot read qos_profiles.media_type");
                    return OGS_ERROR;
                }
            } else if (!strcmp(profile_key, "qos_index")) {
                qos_index_string = ogs_yaml_iter_value(&profile_iter);
                if (!qos_index_string) {
                    ogs_error("Cannot read qos_profiles.qos_index");
                    return OGS_ERROR;
                }
            } else {
                ogs_warn("unknown qos_profiles key `%s`", profile_key);
            }
        }

        /* A key without a value is read as an empty string */
        if (reference && !reference[0])
            reference = NULL;

        if (!reference && !media_type_string) {
            ogs_warn("Ignore qos_profiles entry "
                    "without reference or media_type");
            goto next;
        }
        name = reference ? reference : media_type_string;

        if (media_type_string) {
            media_type = media_type_from_string(media_type_string);
            if (media_type == OGS_DBI_MEDIA_TYPE_NONE) {
                ogs_warn("Ignore qos_profiles[%s] invalid media_type [%s]",
                        name, media_type_string);
                goto next;
            }
        }

        if (!qos_index_string || !qos_index_string[0]) {
            ogs_warn("Ignore qos_profiles[%s] without qos_index", name);
            goto next;
        }

        qos_index = strtol(qos_index_string, &end, 10);
        if (*end || qos_index <= 0 || qos_index > UINT8_MAX) {
            ogs_warn("Ignore qos_profiles[%s] invalid qos_index [%s]",
                    name, qos_index_string);
            goto next;
        }

        if (reference && ogs_dbi_qos_profile_find_by_reference(reference)) {
            ogs_warn("Ignore duplicate qos_profiles reference [%s]", reference);
            goto next;
        }

        if (media_type != OGS_DBI_MEDIA_TYPE_NONE &&
            ogs_dbi_qos_profile_find_by_media_type(media_type)) {
            ogs_warn("Ignore qos_profiles[%s] duplicate media_type [%s]",
                    name, media_type_string);
            goto next;
        }

        if (self->num_of_qos_profile >= OGS_DBI_MAX_NUM_OF_QOS_PROFILE) {
            ogs_warn("Ignore qos_profiles[%s] beyond max [%d]",
                    name, OGS_DBI_MAX_NUM_OF_QOS_PROFILE);
            goto next;
        }

        qos_profile = &self->qos_profile[self->num_of_qos_profile];
        if (reference) {
            qos_profile->reference = ogs_strdup(reference);
            if (!qos_profile->reference) {
                ogs_error("No memory for qos_profiles[%s]", reference);
                return OGS_ERROR;
            }
        }
        qos_profile->media_type = media_type;
        qos_profile->qos_index = (uint8_t)qos_index;
        self->num_of_qos_profile++;

next:
        ;
    } while (ogs_yaml_iter_type(&profile_array) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

int ogs_dbi_parse_policy_file(const char *path)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;

    if (!path)
        return OGS_OK;

    rv = ogs_dbi_load_yaml_file(
            path, OGS_POLICY_STRING, "qos_profiles", &document);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_load_yaml_file() failed");
        return rv;
    }

    if (ogs_dbi_policy_self()->policy_presence) {
        ogs_error("`policy` is configured both in '%s' and by the NF", path);
        rv = OGS_ERROR;
        goto out;
    }

    ogs_yaml_iter_init_file(&root_iter, document, path);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);

        /* ogs_dbi_load_yaml_file() has checked the top-level keys */
        ogs_assert(root_key);

        if (!strcmp(root_key, OGS_POLICY_STRING)) {
            rv = ogs_dbi_parse_policy_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("Cannot parse policy in '%s'", path);
                goto out;
            }
        } else if (!strcmp(root_key, "qos_profiles")) {
            if (ogs_dbi_policy_self()->num_of_qos_profile) {
                ogs_error("`qos_profiles` is configured both in '%s' "
                        "and by the NF", path);
                rv = OGS_ERROR;
                goto out;
            }

            rv = ogs_dbi_parse_qos_profiles_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("Cannot parse qos_profiles in '%s'", path);
                goto out;
            }
        }
    }

out:
    /* The policies and QoS profiles have copies of all values */
    ogs_yaml_free_file(document);

    return rv;
}
