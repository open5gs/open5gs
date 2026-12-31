/*
 * Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>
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

#include "nudm-handler.h"
#include "sbi-path.h"

/* This SMF does not support Ethernet and Unstructured for any DNN. */
static bool is_ip_session_type(uint8_t session_type)
{
    return session_type == OGS_PDU_SESSION_TYPE_IPV4 ||
            session_type == OGS_PDU_SESSION_TYPE_IPV6 ||
            session_type == OGS_PDU_SESSION_TYPE_IPV4V6;
}

/*
 * IP types that the SMF configuration (smf.session.subnet) supports for the
 * DNN. A subnet without any usable address has pool.size 0. Do not check
 * pool.avail: when all addresses are in use, the type is still supported and
 * smf_sess_set_ue_ip() reports the lack of resources.
 */
static uint8_t get_configured_ip_types(const char *dnn)
{
    ogs_pfcp_subnet_t *subnet = NULL;
    uint8_t configured_ip_types = 0;

    ogs_assert(dnn);

    ogs_list_for_each(&ogs_pfcp_self()->subnet_list, subnet) {
        if (strlen(subnet->dnn) && ogs_strcasecmp(subnet->dnn, dnn) != 0)
            continue;
        if (subnet->pool.size == 0)
            continue;

        /* AF_UNSPEC serves both, as in ogs_pfcp_find_subnet_by_dnn() */
        if (subnet->family == AF_INET || subnet->family == AF_UNSPEC)
            configured_ip_types |= OGS_PDU_SESSION_TYPE_IPV4;
        if (subnet->family == AF_INET6 || subnet->family == AF_UNSPEC)
            configured_ip_types |= OGS_PDU_SESSION_TYPE_IPV6;
    }

    return configured_ip_types;
}

/* Returns #50 or #51 if only one IP version is allowed, otherwise 0. */
static uint8_t get_ip_version_limited_gsm_cause(uint8_t allowed_ip_types)
{
    if (allowed_ip_types == OGS_PDU_SESSION_TYPE_IPV4)
        return OGS_5GSM_CAUSE_PDU_SESSION_TYPE_IPV4_ONLY_ALLOWED;
    if (allowed_ip_types == OGS_PDU_SESSION_TYPE_IPV6)
        return OGS_5GSM_CAUSE_PDU_SESSION_TYPE_IPV6_ONLY_ALLOWED;
    return 0;
}

/*
 * IPv4 and IPv6 are both allowed, but not in one IPv4v6 session. Select one
 * of them: the default type first, or the other one if the default type has
 * no address left. If neither has an address, smf_sess_set_ue_ip() fails.
 */
static uint8_t select_ipv4_or_ipv6(uint8_t default_type, const char *dnn)
{
    bool ipv4_available = ogs_pfcp_find_subnet_by_dnn(AF_INET, dnn) != NULL;
    bool ipv6_available = ogs_pfcp_find_subnet_by_dnn(AF_INET6, dnn) != NULL;

    if (default_type == OGS_PDU_SESSION_TYPE_IPV6 && ipv6_available)
        return OGS_PDU_SESSION_TYPE_IPV6;
    if (ipv4_available)
        return OGS_PDU_SESSION_TYPE_IPV4;
    return OGS_PDU_SESSION_TYPE_IPV6;
}

/*
 * Select the PDU session type from the UE request, the subscription and
 * the SMF configuration (TS 23.501 5.8.2.2.1, TS 24.501 6.4.1.3).
 *
 * IPv4(1), IPv6(2) and IPv4v6(3) work as a bit mask, so the selected type is
 * (requested & allowed), as in esm_check_pdn_type() of the MME:
 *   - IPv4v6 is reduced to the single IP version that is allowed.
 *   - IPv4 or IPv6 is accepted if only IPv4v6 is subscribed.
 *
 * If the request is accepted, sets sess->ip_version_limited_gsm_cause.
 *
 * Returns 0 if the request shall be rejected, and sets
 *   - reject_cause : 5GSM cause of TS 24.501 6.4.1.4.1
 *   - app_errno    : application error of TS 29.502 Table 6.1.7.3-1
 */
static uint8_t select_ip_session_type(smf_sess_t *sess, const char *dnn,
        OpenAPI_pdu_session_types_t *subscribed_types,
        uint8_t *reject_cause, ogs_sbi_app_errno_e *app_errno)
{
    OpenAPI_lnode_t *node = NULL;
    uint8_t requested_type = sess->ue_session_type;
    uint8_t default_type = subscribed_types->default_session_type;
    uint8_t selected_type = 0;
    uint8_t subscribed_ip_types = 0;
    uint8_t allowed_ip_types = 0;
    bool ipv4v6_subscribed = (default_type == OGS_PDU_SESSION_TYPE_IPV4V6);

    /*
     * TS 29.503 Table 6.1.6.2.11-1:
     * allowedSessionTypes are allowed in addition to defaultSessionType.
     */
    if (is_ip_session_type(default_type))
        subscribed_ip_types |= default_type;

    OpenAPI_list_for_each(subscribed_types->allowed_session_types, node) {
        uint8_t subscribed_type = (uintptr_t)node->data;

        if (is_ip_session_type(subscribed_type))
            subscribed_ip_types |= subscribed_type;
        if (subscribed_type == OGS_PDU_SESSION_TYPE_IPV4V6)
            ipv4v6_subscribed = true;
    }

    allowed_ip_types = subscribed_ip_types & get_configured_ip_types(dnn);

    /*
     * The UE did not request a valid type, so use the default type of the
     * subscription (TS 29.503 Table 6.1.6.2.11-1, defaultSessionType).
     */
    if (requested_type == SMF_UE_SESSION_TYPE_NOT_REQUESTED)
        requested_type = default_type;

    /*
     * Check this before using the bit mask:
     * Ethernet(5) has the same bit as IPv4(1).
     */
    if (!is_ip_session_type(requested_type)) {
        ogs_error("PDU session type [%d] is not supported", requested_type);
        *reject_cause = OGS_5GSM_CAUSE_UNKNOWN_PDU_SESSION_TYPE;
        *app_errno = OGS_SBI_APP_ERRNO_PDUTYPE_NOT_SUPPORTED;
        return 0;
    }

    selected_type = requested_type & allowed_ip_types;
    if (selected_type == 0) {
        ogs_error("PDU session type [%d] is not allowed "
                "[subscribed:%d, allowed:%d]",
                requested_type, subscribed_ip_types, allowed_ip_types);

        *reject_cause = get_ip_version_limited_gsm_cause(allowed_ip_types);
        if (*reject_cause == 0)
            *reject_cause = OGS_5GSM_CAUSE_UNKNOWN_PDU_SESSION_TYPE;

        /* If it is subscribed, the SMF configuration does not support it. */
        if (requested_type & subscribed_ip_types)
            *app_errno = OGS_SBI_APP_ERRNO_PDUTYPE_NOT_SUPPORTED;
        else
            *app_errno = OGS_SBI_APP_ERRNO_PDUTYPE_DENIED;
        return 0;
    }

    /*
     * TS 24.501 6.4.1.3: with #50 or #51 in the accept message, the UE shall
     * not request the other IP version. So decide the cause here, from what
     * is allowed. Do not decide it from the type of the established session:
     * that is also IPv4 or IPv6 when the other one has no address left.
     */
    sess->ip_version_limited_gsm_cause = 0;
    if (sess->ue_session_type == OGS_PDU_SESSION_TYPE_IPV4V6)
        sess->ip_version_limited_gsm_cause =
            get_ip_version_limited_gsm_cause(allowed_ip_types);

    if (selected_type == OGS_PDU_SESSION_TYPE_IPV4V6 && !ipv4v6_subscribed)
        selected_type = select_ipv4_or_ipv6(default_type, dnn);

    return selected_type;
}

static void send_session_type_reject(smf_sess_t *sess, ogs_sbi_stream_t *stream,
        uint8_t reject_cause, ogs_sbi_app_errno_e app_errno)
{
    const char *title = "PDU session type is not allowed";
    ogs_pkbuf_t *n1smbuf = NULL;

    if (HOME_ROUTED_ROAMING_IN_HSMF(sess)) {
        smf_sbi_send_pdu_session_create_error(stream,
                OGS_SBI_HTTP_STATUS_FORBIDDEN, app_errno,
                reject_cause, title, NULL, NULL);
        return;
    }

    /* Without the N1 message, the AMF still gets the HTTP error. */
    n1smbuf = gsm_build_pdu_session_establishment_reject(sess, reject_cause);
    if (!n1smbuf)
        ogs_error("[%d] gsm_build_pdu_session_establishment_reject() failed",
                sess->psi);

    /* n1smbuf is freed in this function */
    smf_sbi_send_sm_context_create_error(stream,
            OGS_SBI_HTTP_STATUS_FORBIDDEN, app_errno, title, NULL, n1smbuf);
}

bool smf_nudm_sdm_handle_get(smf_sess_t *sess, ogs_sbi_stream_t *stream,
        ogs_sbi_message_t *recvmsg)
{
    int r;
    char *strerror = NULL;
    uint8_t cause_value = 0;
    uint8_t reject_cause = 0;
    ogs_sbi_app_errno_e app_errno = OGS_SBI_APP_ERRNO_NULL;
    smf_ue_t *smf_ue = NULL;
    ogs_pkbuf_t *n1smbuf = NULL;
    char requested_sd[sizeof("ffffff")];

    OpenAPI_session_management_subscription_data_t
        *SessionManagementSubscriptionData = NULL;
    OpenAPI_list_t *dnnConfigurationList = NULL;
    OpenAPI_map_t *dnnConfigurationMap = NULL;
    OpenAPI_dnn_configuration_t *dnnConfiguration = NULL;
    OpenAPI_pdu_session_types_t *pduSessionTypeList = NULL;
    OpenAPI_ssc_modes_t *sscModeList = NULL;
    OpenAPI_subscribed_default_qos_t *_5gQoSProfile = NULL;
    OpenAPI_ambr_t *sessionAmbr = NULL;
    ogs_bitrate_t session_ambr = { 0, 0 };
    OpenAPI_list_t *staticIpAddress = NULL;
    OpenAPI_ip_address_t *ipAddress = NULL;
    OpenAPI_list_t *ipv4FrameRouteList = NULL;
    OpenAPI_list_t *ipv6FrameRouteList = NULL;
    OpenAPI_lnode_t *node = NULL, *node2 = NULL;

    ogs_assert(sess);
    ogs_assert(stream);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);
    ogs_assert(recvmsg);

    if ((!recvmsg->SessionManagementSubscriptionDataList) ||
        (recvmsg->SessionManagementSubscriptionDataList->count == 0))
    {
        strerror = ogs_msprintf("[%s:%d] No SessionManagementSubscriptionDataList",
                smf_ue->supi, sess->psi);
        goto cleanup;
    }

    /*
     * TS 29.503, Table 6.1.3.8.3.1-1: a query without SD matches all
     * slices with the requested SST. Select this session's S-NSSAI
     * before reading the DNN configuration.
     */
    ogs_snprintf(requested_sd, sizeof(requested_sd),
            "%06x", sess->s_nssai.sd.v);
    OpenAPI_list_for_each(recvmsg->SessionManagementSubscriptionDataList, node)
    {
        OpenAPI_session_management_subscription_data_t *item = node->data;

        if (!item || !item->single_nssai)
            continue;
        if (item->single_nssai->sst != sess->s_nssai.sst)
            continue;

        if (item->single_nssai->sd) {
            if (ogs_strcasecmp(item->single_nssai->sd, requested_sd) != 0)
                continue;
        } else if (sess->s_nssai.sd.v != OGS_S_NSSAI_NO_SD_VALUE) {
            continue;
        }

        SessionManagementSubscriptionData = item;
        break;
    }

    if (!SessionManagementSubscriptionData) {
        strerror = ogs_msprintf("[%s:%d] No SM subscription data for "
                "S-NSSAI[SST:%d SD:0x%s]", smf_ue->supi, sess->psi,
                sess->s_nssai.sst, requested_sd);
        ogs_assert(strerror);
        ogs_error("%s", strerror);

        /* The response may also be filtered by DNN, so it only tells us
         * that the subscription does not cover this session request. */
        if (HOME_ROUTED_ROAMING_IN_HSMF(sess)) {
            smf_sbi_send_pdu_session_create_error(stream,
                    OGS_SBI_HTTP_STATUS_FORBIDDEN,
                    OGS_SBI_APP_ERRNO_SUBSCRIPTION_DENIED,
                    OGS_5GSM_CAUSE_REQUESTED_SERVICE_OPTION_NOT_SUBSCRIBED,
                    strerror, NULL, NULL);
        } else {
            n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
                    OGS_5GSM_CAUSE_REQUESTED_SERVICE_OPTION_NOT_SUBSCRIBED);
            ogs_assert(n1smbuf);
            smf_sbi_send_sm_context_create_error(stream,
                    OGS_SBI_HTTP_STATUS_FORBIDDEN,
                    OGS_SBI_APP_ERRNO_SUBSCRIPTION_DENIED,
                    strerror, NULL, n1smbuf);
        }
        ogs_free(strerror);
        return false;
    }

    dnnConfigurationList =
        SessionManagementSubscriptionData->dnn_configurations;
    if (!dnnConfigurationList) {
        strerror = ogs_msprintf("[%s:%d] No dnnConfigurations",
                smf_ue->supi, sess->psi);
        ogs_assert(strerror);

        n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
            OGS_5GSM_CAUSE_MISSING_OR_UNKNOWN_DNN);
        ogs_assert(n1smbuf);

        ogs_error("%s", strerror);
        smf_sbi_send_sm_context_create_error(stream,
                OGS_SBI_HTTP_STATUS_NOT_FOUND, OGS_SBI_APP_ERRNO_NULL,
                strerror, NULL, n1smbuf);
        ogs_free(strerror);

        return false;
    }

    OpenAPI_list_for_each(dnnConfigurationList, node) {
        dnnConfigurationMap = node->data;
        if (dnnConfigurationMap) {
            if (!dnnConfigurationMap->key) {
                ogs_error("No dnnConfigurationMap->key");
                continue;
            }

            dnnConfiguration = dnnConfigurationMap->value;
            if (!dnnConfiguration) {
                ogs_error("No dnnConfiguration");
                continue;
            }

            pduSessionTypeList = dnnConfiguration->pdu_session_types;
            if (!pduSessionTypeList) {
                ogs_error("No pduSessionTypes");
                continue;
            }

            sscModeList = dnnConfiguration->ssc_modes;
            if (!sscModeList) {
                ogs_error("No sscModes");
                continue;
            }

            sessionAmbr = dnnConfiguration->session_ambr;
            if (!sessionAmbr) {
                ogs_error("No Session-AMBR");
                continue;
            }

            if (sess->session.name &&
                ogs_strcasecmp(sess->session.name,
                    dnnConfigurationMap->key) != 0)
                continue;

            /*
             * Issue #5403: do not replace a type that is not allowed with
             * the default type. The UE could not use such a session.
             * Reject it here, before the UE IP address is allocated and
             * the PFCP session is established.
             */
            sess->session.session_type = select_ip_session_type(
                    sess, dnnConfigurationMap->key, pduSessionTypeList,
                    &reject_cause, &app_errno);
            if (!sess->session.session_type) {
                ogs_error("[%d] Reject PDU session [5GSM cause:%d]",
                        sess->psi, reject_cause);
                send_session_type_reject(sess, stream, reject_cause, app_errno);
                return false;
            }

            if (sess->ue_ssc_mode) {
                OpenAPI_list_for_each(sscModeList->allowed_ssc_modes, node2) {
                    if (node2->data) {
                        uint8_t allowed_ssc_mode = (uintptr_t)node2->data;
                        if (sess->ue_ssc_mode == allowed_ssc_mode) {
                            sess->session.ssc_mode = sess->ue_ssc_mode;
                            break;
                        }
                    }
                }

                if (sess->ue_ssc_mode == sscModeList->default_ssc_mode) {
                    sess->session.ssc_mode = sess->ue_ssc_mode;
                }
            } else {
                sess->session.ssc_mode = sscModeList->default_ssc_mode;
            }

            if (!sess->session.ssc_mode) {
                ogs_error("SSCMode is not allowed");
                continue;
            }

            /*
             * Issue #5327: the Session-AMBR is sent to the UE (NAS) and
             * to the gNB (NGAP). A malformed or zero rate would make the
             * encoder fail or assert later, so reject the PDU session here.
             * Do not just skip this DNN: SSC mode has already been set
             * from it, and the session would go on with no Session-AMBR.
             */
            if (!ogs_sbi_parse_ambr(&session_ambr,
                        sessionAmbr->uplink, sessionAmbr->downlink)) {
                strerror = ogs_msprintf("[%s:%d] Invalid sessionAmbr "
                        "in DNN [%s]", smf_ue->supi, sess->psi,
                        dnnConfigurationMap->key);
            } else if (!session_ambr.uplink || !session_ambr.downlink) {
                /*
                 * TS 24.501 9.11.4.14: this SMF sends the Session-AMBR to
                 * the UE in the PDU Session Establishment Accept, and
                 * ogs_nas_bitrate_from_uint64() asserts on a zero rate.
                 */
                strerror = ogs_msprintf("[%s:%d] Zero sessionAmbr "
                        "[UL:%s, DL:%s] in DNN [%s]", smf_ue->supi, sess->psi,
                        sessionAmbr->uplink, sessionAmbr->downlink,
                        dnnConfigurationMap->key);
            }

            if (strerror) {

                n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
                    OGS_5GSM_CAUSE_REQUEST_REJECTED_UNSPECIFIED);
                ogs_assert(n1smbuf);

                ogs_error("%s", strerror);
                smf_sbi_send_sm_context_create_error(stream,
                        OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                        OGS_SBI_APP_ERRNO_NULL, strerror, NULL, n1smbuf);
                ogs_free(strerror);

                return false;
            }

            memcpy(&sess->session.ambr, &session_ambr,
                    sizeof(sess->session.ambr));

            _5gQoSProfile = dnnConfiguration->_5g_qos_profile;
            if (_5gQoSProfile) {
                sess->session.qos.index = _5gQoSProfile->_5qi;
                sess->session.qos.arp.priority_level =
                    _5gQoSProfile->priority_level;
                if (_5gQoSProfile->arp) {
                    sess->session.qos.arp.priority_level =
                            _5gQoSProfile->arp->priority_level;
                    if (_5gQoSProfile->arp->preempt_cap ==
                            OpenAPI_preemption_capability_MAY_PREEMPT) {
                        sess->session.qos.arp.pre_emption_capability =
                            OGS_5GC_PRE_EMPTION_ENABLED;
                    } else if (_5gQoSProfile->arp->preempt_cap ==
                            OpenAPI_preemption_capability_NOT_PREEMPT) {
                        sess->session.qos.arp.pre_emption_capability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    } else {
                        ogs_error("[%s:%d] Invalid ARP preemptCap [%d]",
                                smf_ue->supi, sess->psi,
                                _5gQoSProfile->arp->preempt_cap);
                        continue;
                    }

                    if (_5gQoSProfile->arp->preempt_vuln ==
                            OpenAPI_preemption_vulnerability_PREEMPTABLE) {
                        sess->session.qos.arp.pre_emption_vulnerability =
                            OGS_5GC_PRE_EMPTION_ENABLED;
                    } else if (_5gQoSProfile->arp->preempt_vuln ==
                            OpenAPI_preemption_vulnerability_NOT_PREEMPTABLE) {
                        sess->session.qos.arp.pre_emption_vulnerability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    } else {
                        ogs_error("[%s:%d] Invalid ARP preemptVuln [%d]",
                                smf_ue->supi, sess->psi,
                                _5gQoSProfile->arp->preempt_vuln);
                        continue;
                    }
                }
            }

            staticIpAddress = dnnConfiguration->static_ip_address;
            if (staticIpAddress) {
                OpenAPI_list_for_each(staticIpAddress, node2) {
                    if (node2->data) {
                        ipAddress = node2->data;
                        if (ipAddress) {
                            int rv;
                            bool ipv4 = false, ipv6 = false;
                            ogs_ipsubnet_t ipsub4, ipsub6;
                            if (ipAddress->ipv4_addr) {
                                rv = ogs_ipsubnet(&ipsub4,
                                        ipAddress->ipv4_addr, NULL);
                                if (rv == OGS_OK) ipv4 = true;
                            }
                            if (ipAddress->ipv6_addr) {
                                rv = ogs_ipsubnet(&ipsub6,
                                        ipAddress->ipv6_addr, NULL);
                                if (rv == OGS_OK) ipv6 = true;
                            }

                            if (ipv4 && ipv6) {
                                sess->session.ue_ip.addr = ipsub4.sub[0];
                                memcpy(sess->session.ue_ip.addr6,
                                        ipsub6.sub, OGS_IPV6_LEN);
                            } else if (ipv4) {
                                sess->session.ue_ip.addr = ipsub4.sub[0];
                            } else if (ipv6) {
                                memcpy(sess->session.ue_ip.addr6,
                                        ipsub6.sub, OGS_IPV6_LEN);
                            }
                        }
                    }
                }
            }

            /*
             * Framed routes from the UDM (TS 29.503 ipv4FrameRouteList /
             * ipv6FrameRouteList, plain CIDR). This is the 5GC way; the EPC
             * PGW-C gets the same data from the PCRF over Gx instead - see
             * src/smf/gx-handler.c and the comment on ogs_session_t in
             * lib/proto/types.h.
             */
            ipv4FrameRouteList = dnnConfiguration->ipv4_frame_route_list;
            if (ipv4FrameRouteList) {
                int i;
                for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
                    if (!sess->session.ipv4_framed_routes ||
                        !sess->session.ipv4_framed_routes[i])
                        break;
                    ogs_free(sess->session.ipv4_framed_routes[i]);
                }
                if (!sess->session.ipv4_framed_routes)
                    sess->session.ipv4_framed_routes = ogs_calloc(
                            OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                            sizeof(sess->session.ipv4_framed_routes[0]));
                i = 0;
                OpenAPI_list_for_each(ipv4FrameRouteList, node2) {
                    OpenAPI_frame_route_info_t *route = node2->data;
                    if (i >= OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI) break;
                    if (!route) continue;
                    sess->session.ipv4_framed_routes[i++] = ogs_strdup(route->ipv4_mask);
                }
            }

            ipv6FrameRouteList = dnnConfiguration->ipv6_frame_route_list;
            if (ipv6FrameRouteList) {
                int i;
                for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
                    if (!sess->session.ipv6_framed_routes ||
                        !sess->session.ipv6_framed_routes[i])
                        break;
                    ogs_free(sess->session.ipv6_framed_routes[i]);
                }
                if (!sess->session.ipv6_framed_routes)
                    sess->session.ipv6_framed_routes = ogs_calloc(
                            OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                            sizeof(sess->session.ipv6_framed_routes[0]));
                i = 0;
                OpenAPI_list_for_each(ipv6FrameRouteList, node2) {
                    OpenAPI_frame_route_info_t *route = node2->data;
                    if (i >= OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI) break;
                    if (!route) continue;
                    sess->session.ipv6_framed_routes[i++] = ogs_strdup(route->ipv6_prefix);
                }
            }

            /* Succeeded to get PDU Session */
            if (!sess->session.name)
                sess->session.name = ogs_strdup(dnnConfigurationMap->key);
            ogs_assert(sess->session.name);

            break;
        }
    }

    if (!sess->session.name) {
        strerror = ogs_msprintf("[%s:%d] No DNN", smf_ue->supi, sess->psi);
        ogs_assert(strerror);

        n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
            OGS_5GSM_CAUSE_MISSING_OR_UNKNOWN_DNN_IN_A_SLICE);
        ogs_assert(n1smbuf);

        ogs_error("%s", strerror);
        smf_sbi_send_sm_context_create_error(stream,
                OGS_SBI_HTTP_STATUS_FORBIDDEN,
                OGS_SBI_APP_ERRNO_DNN_DENIED,
                strerror, NULL, n1smbuf);
        ogs_free(strerror);

        return false;
    }

    if (!sess->session.ssc_mode) {
        strerror = ogs_msprintf("[%s:%d] SSCMode is not allowed",
                smf_ue->supi, sess->psi);
        ogs_assert(strerror);

        n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
            OGS_5GSM_CAUSE_NOT_SUPPORTED_SSC_MODE);
        ogs_assert(n1smbuf);

        ogs_error("%s", strerror);
        smf_sbi_send_sm_context_create_error(stream,
                OGS_SBI_HTTP_STATUS_FORBIDDEN,
                OGS_SBI_APP_ERRNO_SSC_DENIED,
                strerror, NULL, n1smbuf);
        ogs_free(strerror);

        return false;
    }

    /* Set UE IP Address to the Default DL PDR */
    cause_value = smf_sess_set_ue_ip(sess);

    if (cause_value == OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE) {
        strerror = ogs_msprintf("[%s:%d] No IP addresses available",
                smf_ue->supi, sess->psi);
        ogs_assert(strerror);

        n1smbuf = gsm_build_pdu_session_establishment_reject(sess,
            OGS_5GSM_CAUSE_INSUFFICIENT_RESOURCES_FOR_SPECIFIC_SLICE_AND_DNN);
        ogs_assert(n1smbuf);

        ogs_error("%s", strerror);
        smf_sbi_send_sm_context_create_error(stream,
                OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                OGS_SBI_APP_ERRNO_NULL, strerror, NULL, n1smbuf);
        ogs_free(strerror);

        return false;
    }

    ogs_assert(cause_value == OGS_PFCP_CAUSE_REQUEST_ACCEPTED);


    r = smf_sbi_discover_and_send(OpenAPI_service_name_nudm_sdm, NULL,
            smf_nudm_sdm_build_subscription, sess, stream, 0,
            (char *)OGS_SBI_RESOURCE_NAME_SM_DATA);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    return true;

cleanup:
    ogs_assert(strerror);

    ogs_error("%s", strerror);
    ogs_assert(true ==
        ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
            recvmsg, strerror, NULL, NULL));
    ogs_free(strerror);

    return false;
}

bool smf_nudm_sdm_handle_subscription(smf_sess_t *sess, ogs_sbi_stream_t *stream,
        ogs_sbi_message_t *recvmsg)
{
    int r;
    int rv;
    char *strerror = NULL;
    smf_ue_t *smf_ue;

    ogs_sbi_header_t header;
    ogs_sbi_message_t message;

    bool rc;
    ogs_sbi_client_t *client = NULL;
    OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
    char *fqdn = NULL;
    uint16_t fqdn_port = 0;
    ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);
    ogs_assert(smf_ue->supi);


    if (!recvmsg->http.location) {
        strerror = ogs_msprintf("[%s] No http.location", smf_ue->supi);
        goto cleanup;
    }

    memset(&header, 0, sizeof(header));
    header.uri = recvmsg->http.location;

    rv = ogs_sbi_parse_header(&message, &header);
    if (rv != OGS_OK) {
        strerror = ogs_msprintf("[%s] Cannot parse http.location [%s]",
            smf_ue->supi, recvmsg->http.location);
        goto cleanup;
    }

    if (!message.h.resource.component[2]) {
        ogs_sbi_header_free(&header);
        strerror = ogs_msprintf("[%s] No Subscription ID [%s]",
            smf_ue->supi, recvmsg->http.location);
        goto cleanup;
    }

    rc = ogs_sbi_getaddr_from_uri(
            &scheme, &fqdn, &fqdn_port, &addr, &addr6, header.uri);
    if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
        ogs_sbi_header_free(&header);
        strerror = ogs_msprintf("[%s] Invalid URI [%s]",
                smf_ue->supi, header.uri);
        goto cleanup;
    }

    client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
    if (!client) {
        ogs_debug("[%s] ogs_sbi_client_add()", smf_ue->supi);
        client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) {
            strerror = ogs_msprintf("[%s] ogs_sbi_client_add() failed",
                    smf_ue->supi);

            ogs_sbi_header_free(&header);

            ogs_free(fqdn);
            ogs_freeaddrinfo(addr);
            ogs_freeaddrinfo(addr6);

            goto cleanup;
        }
    }

    OGS_SBI_SETUP_CLIENT(&sess->data_change_subscription, client);

    ogs_free(fqdn);
    ogs_freeaddrinfo(addr);
    ogs_freeaddrinfo(addr6);

    UDM_SDM_STORE(sess, header.uri, message.h.resource.component[2]);

    ogs_sbi_header_free(&header);


    /*********************************************************************
     * If NOT Home-Routed Roaming,
     * Send HTTP_STATUS_CREATED(/nsmf-pdusession/v1/sm-context) to the AMF
     *********************************************************************/
    if (!HOME_ROUTED_ROAMING_IN_HSMF(sess)) {
        smf_sbi_send_sm_context_created_data(sess, stream);
        stream = NULL;
    }

    r = smf_sbi_discover_and_send(
            OpenAPI_service_name_npcf_smpolicycontrol, NULL,
            smf_npcf_smpolicycontrol_build_create, sess, stream, 0, NULL);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    return true;

cleanup:
    ogs_assert(strerror);

    ogs_error("%s", strerror);
    ogs_assert(true ==
        ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
            recvmsg, strerror, NULL, NULL));
    ogs_free(strerror);

    return false;
}
