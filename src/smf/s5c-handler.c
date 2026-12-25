/*
 * Copyright (C) 2019-2026 by Sukchan Lee <acetcom@gmail.com>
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

#include "event.h"
#include "context.h"
#include "gtp-path.h"
#include "fd-path.h"
#include "s5c-build.h"
#include "s5c-handler.h"
#include "pfcp-path.h"

#include "ipfw/ipfw2.h"

/* TS 29.274 8.14: the PAA length is fixed by the PDN type it announces */
static uint16_t paa_len_by_session_type(uint8_t session_type)
{
    switch (session_type) {
    case OGS_PDU_SESSION_TYPE_IPV4:
        return OGS_PAA_IPV4_LEN;
    case OGS_PDU_SESSION_TYPE_IPV6:
        return OGS_PAA_IPV6_LEN;
    case OGS_PDU_SESSION_TYPE_IPV4V6:
        return OGS_PAA_IPV4V6_LEN;
    default:
        return 0;
    }
}

static void pfcp_sess_timeout(ogs_pfcp_xact_t *xact, void *data)
{
    smf_sess_t *sess = NULL;
    ogs_pool_id_t sess_id = OGS_INVALID_POOL_ID;
    uint8_t type;

    ogs_assert(xact);
    type = xact->seq[0].type;

    ogs_assert(data);
    sess_id = OGS_POINTER_TO_UINT(data);
    ogs_assert(sess_id >= OGS_MIN_POOL_ID && sess_id <= OGS_MAX_POOL_ID);

    sess = smf_sess_find_by_id(sess_id);
    if (!sess) {
        ogs_error("Session has already been removed [%d]", type);
        return;
    }

    switch (type) {
    case OGS_PFCP_SESSION_ESTABLISHMENT_REQUEST_TYPE:
        ogs_error("No PFCP session establishment response");
        break;
    case OGS_PFCP_SESSION_MODIFICATION_REQUEST_TYPE:
        ogs_error("No PFCP session modification response");
        break;
    case OGS_PFCP_SESSION_DELETION_REQUEST_TYPE:
        ogs_error("No PFCP session deletion response");
        break;
    default:
        ogs_error("Not implemented [type:%d]", type);
        break;
    }
}

static ogs_inline uint32_t get_sender_f_teid(
        smf_sess_t *sess, ogs_gtp2_sender_f_teid_t *sender_f_teid)
{
    return sess ? sess->sgw_s5c_teid :
                sender_f_teid && sender_f_teid->teid_presence == true ?
                    sender_f_teid->teid : 0;
}

void smf_s5c_handle_echo_request(
        ogs_gtp_xact_t *xact, ogs_gtp2_echo_request_t *req)
{
    ogs_assert(xact);
    ogs_assert(req);

    ogs_debug("[PGW] Receiving Echo Request");
    /* FIXME : Before implementing recovery counter correctly,
     *         I'll re-use the recovery value in request message */
    ogs_gtp2_send_echo_response(xact, req->recovery.u8, 0);
}

void smf_s5c_handle_echo_response(
        ogs_gtp_xact_t *xact, ogs_gtp2_echo_response_t *req)
{
    /* Not Implemented */
}

uint8_t smf_s5c_handle_create_session_request(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_create_session_request_t *req)
{
    char buf1[OGS_ADDRSTRLEN];
    char buf2[OGS_ADDRSTRLEN];
    char msisdn_bcd[OGS_MAX_MSISDN_BCD_LEN+1];

    int i, rv;
    int bearer_count;
    uint8_t cause_value = 0;

    ogs_gtp2_uli_t uli;

    smf_ue_t *smf_ue = NULL;

    ogs_gtp2_f_teid_t *sgw_s5c_teid, *sgw_s5u_teid;
    ogs_paa_t paa;
    uint8_t paa_session_type = 0;
    uint16_t paa_len = 0;
    smf_sess_t *handover_from = NULL;
    ogs_gtp2_indication_t *indication = NULL;
    smf_bearer_t *bearer = NULL;
    ogs_gtp2_bearer_qos_t bearer_qos;
    ogs_gtp2_ambr_t *ambr = NULL;
    uint16_t decoded = 0;

    ogs_assert(sess);
    ogs_assert(xact);
    ogs_assert(req);

    ogs_debug("Create Session Request");

    cause_value = OGS_GTP2_CAUSE_REQUEST_ACCEPTED;

    if (req->imsi.presence == 0) {
        ogs_error("No IMSI");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }
    if (req->sender_f_teid_for_control_plane.presence == 0) {
        ogs_error("No TEID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    } else if (ogs_gtp2_f_teid_check(
                &req->sender_f_teid_for_control_plane) != OGS_OK) {
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
    }
    if (req->bearer_contexts_to_be_created[0].presence == 0) {
        ogs_error("No Bearer");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (req->bearer_contexts_to_be_created[0].eps_bearer_id.presence == 0) {
        ogs_error("No EPS Bearer ID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (req->bearer_contexts_to_be_created[0].bearer_level_qos.presence == 0) {
        ogs_error("No EPS Bearer QoS");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (req->pdn_address_allocation.presence == 0) {
        ogs_error("No PAA");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    } else if (req->pdn_address_allocation.data == NULL ||
            req->pdn_address_allocation.len < 1) {
        ogs_error("No PDN type in PAA IE [Length:%d]",
                req->pdn_address_allocation.len);
        cause_value = OGS_GTP2_CAUSE_INVALID_LENGTH;
    } else {
        paa_session_type = ((ogs_paa_t *)
                req->pdn_address_allocation.data)->session_type;
        paa_len = paa_len_by_session_type(paa_session_type);
        if (paa_len == 0) {
            ogs_error("Unknown PDN type [%d] in PAA IE", paa_session_type);
            cause_value = OGS_GTP2_CAUSE_PREFERRED_PDN_TYPE_NOT_SUPPORTED;
        } else if (req->pdn_address_allocation.len != paa_len) {
            ogs_error("Invalid PAA IE [PDN type:%d Length:%d]",
                    paa_session_type, req->pdn_address_allocation.len);
            cause_value = OGS_GTP2_CAUSE_INVALID_LENGTH;
        }
    }
    if (req->aggregate_maximum_bit_rate.presence &&
        req->aggregate_maximum_bit_rate.len != sizeof(ogs_gtp2_ambr_t)) {
        ogs_error("Invalid AMBR IE [Length:%d]",
                req->aggregate_maximum_bit_rate.len);
        cause_value = OGS_GTP2_CAUSE_INVALID_LENGTH;
    }
    if (req->serving_network.presence == 0) {
        ogs_error("No Serving Network");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }
    if (req->serving_network.data == NULL) {
        ogs_error("No Data in Serving Network");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }
    if (req->serving_network.len != OGS_PLMN_ID_LEN) {
        ogs_error("Invalid Len[%d] in Serving Network",
                req->serving_network.len);
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }

    if (!ogs_diam_is_relay_or_app_advertised(OGS_DIAM_GX_APPLICATION_ID)) {
        ogs_error("No Gx Diameter Peer");
        cause_value = OGS_GTP2_CAUSE_REMOTE_PEER_NOT_RESPONDING;
    }
    switch (sess->gtp_rat_type) {
    case OGS_GTP2_RAT_TYPE_EUTRAN:
        if (req->bearer_contexts_to_be_created[0].
                s5_s8_u_sgw_f_teid.presence == 0) {
            ogs_error("No S5/S8 SGW GTP-U TEID");
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        } else if (ogs_gtp2_f_teid_check(&req->bearer_contexts_to_be_created[0].
                    s5_s8_u_sgw_f_teid) != OGS_OK) {
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
        if (req->user_location_information.presence == 0) {
            ogs_error("No UE Location Information");
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        }
        break;
    case OGS_GTP2_RAT_TYPE_WLAN:
        if (!ogs_diam_is_relay_or_app_advertised(OGS_DIAM_S6B_APPLICATION_ID)) {
            ogs_error("No S6b Diameter Peer");
            cause_value = OGS_GTP2_CAUSE_REMOTE_PEER_NOT_RESPONDING;
        }
        if (req->bearer_contexts_to_be_created[0].
                s2b_u_epdg_f_teid_5.presence == 0) {
            ogs_error("No S2b ePDG GTP-U TEID");
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        } else if (ogs_gtp2_f_teid_check(&req->bearer_contexts_to_be_created[0].
                    s2b_u_epdg_f_teid_5) != OGS_OK) {
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
        break;
    default:
        ogs_error("Unknown RAT Type [%d]", req->rat_type.u8);
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED)
        return cause_value;

    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    /* TS 29.274 8.11, TS 29.002 ISDN-AddressString */
    if (req->msisdn.presence == 1) {
        if (req->msisdn.len > sizeof(smf_ue->msisdn)) {
            ogs_error("MSISDN wrong size %u > %zu",
                    req->msisdn.len, sizeof(smf_ue->msisdn));
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
        if (req->msisdn.len > 0 &&
            !ogs_buffer_to_bcd(req->msisdn.data, req->msisdn.len,
                msisdn_bcd, sizeof(msisdn_bcd))) {
            ogs_error("Invalid MSISDN [len:%d]", req->msisdn.len);
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
    }

    /* Set Selection Mode, TS 29.274 8.58 */
    if (req->selection_mode.presence == 1) {
        sess->gtp.selection_mode = req->selection_mode.u8 & 0x03;
        if (sess->gtp.selection_mode > 2)
            sess->gtp.selection_mode = 2;
    }

    if (sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_EUTRAN) {
        /* User Location Inforation is mandatory only for E-UTRAN */
        if (req->user_location_information.presence == 0) {
            ogs_error("No User Location Information(ULI)");
            return OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        }
        decoded = ogs_gtp2_parse_uli(&uli, &req->user_location_information);
        if (decoded == 0 || req->user_location_information.len != decoded) {
            ogs_error("Invalid User Location Information(ULI)");
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
        memcpy(&sess->e_tai, &uli.tai, sizeof(sess->e_tai));
        memcpy(&sess->e_cgi, &uli.e_cgi, sizeof(sess->e_cgi));

    } else if (sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_WLAN) {
        /* Even after handover to WLAN,
         * there must be at least one EUTRAN session */
        smf_sess_t *eutran_sess = smf_sess_find_by_apn(
                smf_ue, sess->session.name, OGS_GTP2_RAT_TYPE_EUTRAN);
        if (eutran_sess) {
            /* Need to check handover is possible */
            int eutran_session_count = 0;
            ogs_list_reverse_for_each(&smf_ue->sess_list, eutran_sess) {
                if (eutran_sess->gtp_rat_type != OGS_GTP2_RAT_TYPE_EUTRAN)
                    continue;
                if (strcmp(eutran_sess->session.name, sess->session.name) == 0)
                    continue;

                eutran_session_count++;
            }

            if (eutran_session_count < 1) {
                ogs_error("Cannot handover to WLAN");
                return OGS_GTP2_CAUSE_MULTIPLE_ACCESSES_TO_A_PDN_CONNECTION_NOT_ALLOWED;
            }
        }
    }

    /* Serving Network */
    ogs_nas_to_plmn_id(&sess->serving_plmn_id, req->serving_network.data);

    /* Select PGW based on UE Location Information */
    smf_sess_select_upf(sess);

    if (!sess->pfcp_node) {
        ogs_error("[%s:%s] No UPF available for session",
                  smf_ue->imsi_bcd, sess->session.name);
        return OGS_GTP2_CAUSE_SYSTEM_FAILURE;
    }

    /* Check if selected PGW is associated with SMF */
    if (!OGS_FSM_CHECK(&sess->pfcp_node->sm, smf_pfcp_state_associated)) {
        ogs_error("[%s:%s] selected UPF is not assocated with SMF",
                  smf_ue->imsi_bcd, sess->session.name);
        return OGS_GTP2_CAUSE_REMOTE_PEER_NOT_RESPONDING;
    }

    /* UE IP Address */
    memset(&paa, 0, sizeof(paa));
    memcpy(&paa, req->pdn_address_allocation.data,
            req->pdn_address_allocation.len);

    /* Store UE Session Type (IPv4, IPv6, IPv4v6) */
    sess->ue_session_type = paa.session_type;

    /* Initially Set Session Type from UE */
    sess->session.session_type = sess->ue_session_type;
    rv = ogs_paa_to_ip(&paa, &sess->session.ue_ip);
    ogs_assert(rv == OGS_OK);

    /*
     * IP address preservation (TS 23.402): a PDN connection handed over
     * between E-UTRAN and WLAN (Handover Indication set) keeps the UE IP
     * of the same APN on the other access.
     */
    if (req->indication_flags.presence &&
        req->indication_flags.data && req->indication_flags.len)
        indication = req->indication_flags.data;

    if (indication && indication->handover_indication &&
        (sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_EUTRAN ||
         sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_WLAN)) {
        handover_from = smf_sess_find_by_apn(smf_ue, sess->session.name,
                sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_EUTRAN ?
                    OGS_GTP2_RAT_TYPE_WLAN : OGS_GTP2_RAT_TYPE_EUTRAN);
        if (handover_from &&
            !OGS_FSM_CHECK(&handover_from->sm, smf_gsm_state_operational))
            handover_from = NULL;
    }

    if (handover_from) {
        /* Keep the PDN type of the other access */
        if (sess->session.session_type == OGS_PDU_SESSION_TYPE_IPV4V6) {
            if (handover_from->ipv4 && !handover_from->ipv6)
                sess->session.session_type = OGS_PDU_SESSION_TYPE_IPV4;
            else if (!handover_from->ipv4 && handover_from->ipv6)
                sess->session.session_type = OGS_PDU_SESSION_TYPE_IPV6;
        }

        if ((sess->session.session_type == OGS_PDU_SESSION_TYPE_IPV4 &&
                !handover_from->ipv4) ||
            (sess->session.session_type == OGS_PDU_SESSION_TYPE_IPV6 &&
                !handover_from->ipv6)) {
            ogs_warn("[%s:%s] Handover: PDN type [%d] does not match "
                    "the other access, UE IP is not preserved",
                    smf_ue->imsi_bcd, sess->session.name,
                    sess->session.session_type);
            handover_from = NULL;
        }
    }

    if (handover_from) {
        if (handover_from->ipv4 &&
            sess->session.session_type != OGS_PDU_SESSION_TYPE_IPV6) {
            if (sess->session.ue_ip.addr &&
                sess->session.ue_ip.addr != handover_from->ipv4->addr[0])
                ogs_warn("[%s:%s] Handover: requested IPv4 differs from "
                        "the other access", smf_ue->imsi_bcd,
                        sess->session.name);
            sess->session.ue_ip.addr = handover_from->ipv4->addr[0];
        }
        if (handover_from->ipv6 &&
            sess->session.session_type != OGS_PDU_SESSION_TYPE_IPV4)
            memcpy(sess->session.ue_ip.addr6,
                    handover_from->ipv6->addr, OGS_IPV6_LEN);
    }

    /* Set UE IP Address */
    rv = smf_sess_set_ue_ip(sess);
    if (rv != OGS_PFCP_CAUSE_REQUEST_ACCEPTED) {
        /* only two possibilities are:
         * OGS_PFCP_CAUSE_ALL_DYNAMIC_ADDRESS_ARE_OCCUPIED
         * OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE
         */
        ogs_error("Failed to set UE IP Address");
        switch(rv) {
        case OGS_PFCP_CAUSE_ALL_DYNAMIC_ADDRESS_ARE_OCCUPIED:
            cause_value = OGS_GTP2_CAUSE_ALL_DYNAMIC_ADDRESSES_ARE_OCCUPIED;
            break;
        case OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE:
            cause_value = OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE;
            break;
        default:
            cause_value = OGS_GTP2_CAUSE_REQUEST_REJECTED_REASON_NOT_SPECIFIED;
            break;
        }
        return cause_value;
    }

    if (handover_from)
        ogs_info("[%s:%s] Handover: UE IP of the other access is preserved",
                smf_ue->imsi_bcd, sess->session.name);

    ogs_info("UE IMSI[%s] APN[%s] IPv4[%s] IPv6[%s]",
        smf_ue->imsi_bcd,
        sess->session.name,
        sess->ipv4 ? OGS_INET_NTOP(&sess->ipv4->addr, buf1) : "",
        sess->ipv6 ? OGS_INET6_NTOP(&sess->ipv6->addr, buf2) : "");

    /* Control Plane(DL) : SGW-S5C */
    sgw_s5c_teid = req->sender_f_teid_for_control_plane.data;
    ogs_assert(sgw_s5c_teid);
    /* sess->sgw_s5c_teid has already been updated in SMF-SM */
    if (sess->sgw_s5c_teid != be32toh(sgw_s5c_teid->teid)) {
        ogs_error("SGW-S5C TEID mismatch (sess=0x%x, msg=0x%x)",
                sess->sgw_s5c_teid, be32toh(sgw_s5c_teid->teid));
        return OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND;
    }
    rv = ogs_gtp2_f_teid_to_ip(sgw_s5c_teid, &sess->sgw_s5c_ip);
    if (rv != OGS_OK) {
        ogs_error("Invalid SGW-S5C TEID");
        return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
    }

    ogs_debug("    SGW_S5C_TEID[0x%x] SMF_N4_TEID[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    /* Remove all previous bearer */
    smf_bearer_remove_all(sess);

    /* Setup Bearer */
    bearer_count = 0;

    for (i = 0; i < OGS_BEARER_PER_UE; i++) {
        if (req->bearer_contexts_to_be_created[i].presence == 0)
            break;

        bearer_count++;

        if (bearer_count > 1) {
            ogs_error("Unexpected multiple Bearer Contexts in "
                    "Create Session Request");
            smf_bearer_remove_all(sess);
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }

        if (req->bearer_contexts_to_be_created[i].eps_bearer_id.presence == 0) {
            ogs_error("No EPS Bearer ID");
            smf_bearer_remove_all(sess);
            return OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        }
        if (smf_bearer_find_by_ebi(sess,
                    req->bearer_contexts_to_be_created[i].eps_bearer_id.u8)) {
            ogs_error("Duplicate EPS Bearer ID [%u] in "
                    "Create Session Request",
                    req->bearer_contexts_to_be_created[i].eps_bearer_id.u8);
            smf_bearer_remove_all(sess);
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }

        if (req->bearer_contexts_to_be_created[i].
                bearer_level_qos.presence == 0) {
            ogs_error("No Bearer QoS");
            smf_bearer_remove_all(sess);
            return OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        }

        decoded = ogs_gtp2_parse_bearer_qos(&bearer_qos,
                &req->bearer_contexts_to_be_created[i].bearer_level_qos);
        if (GTP2_BEARER_QOS_LEN != decoded) {
            ogs_error("Invalid Bearer QoS IE in Create Session Request "
                    "(decoded=%d, expected=%d)", decoded, GTP2_BEARER_QOS_LEN);
            smf_bearer_remove_all(sess);
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }

        bearer = smf_bearer_add(sess);
        ogs_assert(bearer);

        /* Set Bearer EBI */
        bearer->ebi = req->bearer_contexts_to_be_created[i].eps_bearer_id.u8;

        switch (sess->gtp_rat_type) {
        case OGS_GTP2_RAT_TYPE_EUTRAN:
            sgw_s5u_teid = req->bearer_contexts_to_be_created[i].
                s5_s8_u_sgw_f_teid.data;
            ogs_assert(sgw_s5u_teid);
            bearer->sgw_s5u_teid = be32toh(sgw_s5u_teid->teid);
            rv = ogs_gtp2_f_teid_to_ip(sgw_s5u_teid, &bearer->sgw_s5u_ip);
            if (rv != OGS_OK) {
                ogs_error("Invalid SGW-S5U TEID");
                smf_bearer_remove_all(sess);
                return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
            }
            break;
        case OGS_GTP2_RAT_TYPE_WLAN:
            sgw_s5u_teid = req->bearer_contexts_to_be_created[i].
                s2b_u_epdg_f_teid_5.data;
            ogs_assert(sgw_s5u_teid);
            bearer->sgw_s5u_teid = be32toh(sgw_s5u_teid->teid);
            rv = ogs_gtp2_f_teid_to_ip(sgw_s5u_teid, &bearer->sgw_s5u_ip);
            if (rv != OGS_OK) {
                ogs_error("Invalid SGW-S5U TEID");
                smf_bearer_remove_all(sess);
                return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
            }
            break;
        default:
            ogs_error("Unknown RAT Type [%d]", sess->gtp_rat_type);
            ogs_assert_if_reached();
        }

        ogs_debug("    SGW_S5U_TEID[0x%x] PGW_S5U_TEID[0x%x]",
                bearer->sgw_s5u_teid, bearer->pgw_s5u_teid);

        /* Set Session QoS from Default Bearer Level QoS */
        if (i == 0) {
            sess->session.qos.index = bearer_qos.qci;
            sess->session.qos.arp.priority_level = bearer_qos.priority_level;
            sess->session.qos.arp.pre_emption_capability =
                            bearer_qos.pre_emption_capability;
            sess->session.qos.arp.pre_emption_vulnerability =
                            bearer_qos.pre_emption_vulnerability;
        }
    }

    if (bearer_count == 0) {
        ogs_error("No Bearer Context");
        smf_bearer_remove_all(sess);
        return OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    /* Set AMBR if available */
    if (req->aggregate_maximum_bit_rate.presence) {
        /*
         * Ch 8.7. Aggregate Maximum Bit Rate(AMBR) in TS 29.274 V15.9.0
         *
         * AMBR is defined in clause 9.9.4.2 of 3GPP TS 24.301 [23],
         * but it shall be encoded as shown in Figure 8.7-1 as
         * Unsigned32 binary integer values in kbps (1000 bits per second).
         */
        ambr = req->aggregate_maximum_bit_rate.data;
        sess->session.ambr.downlink = be32toh(ambr->downlink) * 1000;
        sess->session.ambr.uplink = be32toh(ambr->uplink) * 1000;
    }

    /* ePCO */
    if (req->extended_protocol_configuration_options.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_epco,
                &req->extended_protocol_configuration_options);

    /* PCO */
    } else if (req->protocol_configuration_options.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_pco,
                &req->protocol_configuration_options);
    }

    /* APCO */
    if (req->additional_protocol_configuration_options_apco.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_apco,
                &req->additional_protocol_configuration_options_apco);
    }

    /* Set User Location Information */
    if (req->user_location_information.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.user_location_information,
                &req->user_location_information);
    }

    /* Set UE Timezone */
    if (req->ue_time_zone.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_timezone, &req->ue_time_zone);
    }

    if (req->charging_characteristics.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.charging_characteristics, &req->charging_characteristics);
    }

    /* Set IMEI(SV) */
    if (req->me_identity.presence && req->me_identity.len > 0) {
        /* Do not cut a longer one down to a valid IMEI(SV). The Gn handler
         * rejects it too. */
        if (req->me_identity.len > sizeof(smf_ue->imeisv)) {
            ogs_error("IMEI(SV) wrong size %u > %zu",
                    req->me_identity.len, sizeof(smf_ue->imeisv));
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }

        /* Decode first : on failure imeisv_bcd is unchanged, so imeisv and
         * imeisv_len must still belong to it. */
        if (!ogs_buffer_to_bcd(req->me_identity.data, req->me_identity.len,
                    smf_ue->imeisv_bcd, sizeof(smf_ue->imeisv_bcd))) {
            ogs_error("Invalid IMEI(SV) [len:%d]", req->me_identity.len);
            return OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        }
        smf_ue->imeisv_len = req->me_identity.len;
        memcpy(smf_ue->imeisv,
            (uint8_t*)req->me_identity.data, smf_ue->imeisv_len);
    }

    /* Set Node Identifier */
    if (req->aaa_server_identifier.presence) {
        ogs_gtp2_node_identifier_t node_identifier;
        decoded = ogs_gtp2_parse_node_identifier(
                &node_identifier, &req->aaa_server_identifier);
        if (req->aaa_server_identifier.len == decoded) {
            if (sess->aaa_server_identifier.name)
                ogs_free(sess->aaa_server_identifier.name);
            sess->aaa_server_identifier.name = ogs_memdup(
                node_identifier.name, node_identifier.name_len+1);
            ogs_assert(sess->aaa_server_identifier.name);
            sess->aaa_server_identifier.name[node_identifier.name_len] = 0;

            if (sess->aaa_server_identifier.realm)
                ogs_free(sess->aaa_server_identifier.realm);
            sess->aaa_server_identifier.realm = ogs_memdup(
                node_identifier.realm, node_identifier.realm_len+1);
            ogs_assert(sess->aaa_server_identifier.realm);
            sess->aaa_server_identifier.realm[node_identifier.realm_len] = 0;
        } else {
            ogs_error("Invalid AAA Server Identifier [%d != %d]",
                    req->aaa_server_identifier.len, decoded);
            ogs_log_hexdump(OGS_LOG_ERROR,
                    req->aaa_server_identifier.data,
                    req->aaa_server_identifier.len);
        }
    }

    /* A rejected request must preserve the MSISDN shared by this UE's sessions. */
    if (req->msisdn.presence == 1) {
        smf_ue->msisdn_len = req->msisdn.len;
        if (smf_ue->msisdn_len > 0) {
            memcpy(smf_ue->msisdn, req->msisdn.data, smf_ue->msisdn_len);
            ogs_cpystrn(smf_ue->msisdn_bcd, msisdn_bcd,
                    sizeof(smf_ue->msisdn_bcd));
        }
    }

    return OGS_GTP2_CAUSE_REQUEST_ACCEPTED;
}

uint8_t smf_s5c_handle_delete_session_request(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_delete_session_request_t *req)
{
    ogs_debug("Delete Session Request");

    ogs_assert(xact);
    ogs_assert(req);

    if (!ogs_diam_is_relay_or_app_advertised(OGS_DIAM_GX_APPLICATION_ID)) {
        ogs_error("No Gx Diameter Peer");
        return OGS_GTP2_CAUSE_REMOTE_PEER_NOT_RESPONDING;
    }

    if (sess->gtp_rat_type == OGS_GTP2_RAT_TYPE_WLAN) {
        if (!ogs_diam_is_relay_or_app_advertised(OGS_DIAM_S6B_APPLICATION_ID)) {
            ogs_error("No S6b Diameter Peer");
            return OGS_GTP2_CAUSE_REMOTE_PEER_NOT_RESPONDING;
        }
    }

    /* PCO
     * 3GPP TS 29.274 version 10.5.0, Table 7.2.9.1-1
     * If the UE includes the PCO IE, then the MME/SGSN shall copy
     * the content of this IE transparently from the PCO IE included by the UE.
     * If SGW receives the PCO IE, SGW shall forward it to PGW.
     */
    if (req->protocol_configuration_options.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_pco,
                &req->protocol_configuration_options);
    } else {
        /*
         * Clear contents to reflect whether PCO IE was included or not as part
         * of session deletion procedure
         */
        OGS_TLV_CLEAR_DATA(&sess->gtp.ue_pco);
    }

    /* APCO not present in Session deletion procedure, hence no need to clear it here. */

    if (req->extended_protocol_configuration_options.presence) {
        OGS_TLV_STORE_DATA(&sess->gtp.ue_epco,
                &req->extended_protocol_configuration_options);
    } else {
        /*
         * Clear contents to reflect whether PCO IE was included or not as part
         * of session deletion procedure
         */
        OGS_TLV_CLEAR_DATA(&sess->gtp.ue_epco);
    }

    ogs_debug("    SGW_S5C_TEID[0x%x] SMF_N4_TEID[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    return OGS_GTP2_CAUSE_REQUEST_ACCEPTED;
}

void smf_s5c_handle_modify_bearer_request(
        smf_sess_t *sess, ogs_gtp_xact_t *gtp_xact,
        ogs_pkbuf_t *gtpbuf, ogs_gtp2_modify_bearer_request_t *req,
        ogs_gtp2_sender_f_teid_t *sender_f_teid)
{
    int rv, i;
    uint8_t cause_value = 0;
    uint64_t flags = 0;
    uint32_t ebi_seen = 0;

    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *bearer = NULL;

    ogs_debug("Modify Bearer Request");

    ogs_assert(gtp_xact);
    ogs_assert(req);
    ogs_assert(sender_f_teid);

    /************************
     * Check Session Context
     ************************/
    cause_value = OGS_GTP2_CAUSE_REQUEST_ACCEPTED;

    if (req->sender_f_teid_for_control_plane.presence == 1 &&
        ogs_gtp2_f_teid_check(&req->sender_f_teid_for_control_plane) !=
            OGS_OK)
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
    for (i = 0; i < OGS_BEARER_PER_UE &&
            req->bearer_contexts_to_be_modified[i].presence; i++) {
        ogs_gtp2_tlv_bearer_context_t *ctx =
            &req->bearer_contexts_to_be_modified[i];
        uint8_t ebi;

        if (ctx->s4_u_sgsn_f_teid.presence &&
            ogs_gtp2_f_teid_check(&ctx->s4_u_sgsn_f_teid) != OGS_OK)
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;

        if (!ctx->eps_bearer_id.presence)
            continue;

        ebi = ctx->eps_bearer_id.u8;
        if (ebi < 5 || ebi > 15) {
            ogs_error("Invalid EPS Bearer ID in Modify Bearer Request "
                    "[bearer-index:%d, EBI:%d]", i, ebi);
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
            break;
        }
        if (ebi_seen & (1u << ebi)) {
            ogs_error("Duplicate EPS Bearer ID in Modify Bearer Request "
                    "[bearer-index:%d, EBI:%d]", i, ebi);
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
            break;
        }
        ebi_seen |= (1u << ebi);
    }

    if (!sess) {
        ogs_error("No Context");
        cause_value = OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND;
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_gtp2_send_error_message(
                gtp_xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_MODIFY_BEARER_RESPONSE_TYPE, cause_value);
        return;
    }

    /********************
     * Check ALL Context
     ********************/
    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    /* Control Plane(DL) : SGW-S5C */
    if (req->sender_f_teid_for_control_plane.presence == 1) {
        ogs_gtp2_f_teid_t *sgw_s5c_teid =
            req->sender_f_teid_for_control_plane.data;
        ogs_assert(sgw_s5c_teid);
        sess->sgw_s5c_teid = be32toh(sgw_s5c_teid->teid);
        rv = ogs_gtp2_f_teid_to_ip(sgw_s5c_teid, &sess->sgw_s5c_ip);
        ogs_assert(rv == OGS_OK);

        OGS_SETUP_GTP_NODE(sess, gtp_xact->gnode);

        ogs_debug("    SGW_S5C_TEID[0x%x] SMF_N4_TEID[0x%x]",
                sess->sgw_s5c_teid, sess->smf_n4_teid);
    }

    /* Check Modify Bearer */
    ogs_list_init(&sess->qos_flow_to_modify_list);

    for (i = 0; i < OGS_BEARER_PER_UE; i++) {
        if (req->bearer_contexts_to_be_modified[i].presence == 0)
            break;
        if (req->bearer_contexts_to_be_modified[i].
                eps_bearer_id.presence == 0) {
            ogs_error("No EPS Bearer ID");
            break;
        }
        /* EPS Bearer ID */
        bearer = smf_bearer_find_by_ebi(sess,
                    req->bearer_contexts_to_be_modified[i].eps_bearer_id.u8);
        if (!bearer) {
            ogs_error("No Bearer Context");
            break;
        }

        if (req->bearer_contexts_to_be_modified[i].s4_u_sgsn_f_teid.presence) {
            ogs_pfcp_far_t *far = NULL;
            ogs_gtp2_f_teid_t *sgw_s5u_teid = NULL;

            ogs_ip_t remote_ip;
            ogs_ip_t zero_ip;

            /* Data Plane(DL) : SGW-S5U */
            sgw_s5u_teid = req->bearer_contexts_to_be_modified[i].
                            s4_u_sgsn_f_teid.data;
            ogs_assert(sgw_s5u_teid);
            rv = ogs_gtp2_f_teid_to_ip(sgw_s5u_teid, &remote_ip);
            if (rv != OGS_OK) {
                ogs_error("Invalid SGW-S5U F-TEID [EBI:%d]", bearer->ebi);
                ogs_gtp2_send_error_message(gtp_xact,
                        get_sender_f_teid(sess, sender_f_teid),
                        OGS_GTP2_MODIFY_BEARER_RESPONSE_TYPE,
                        OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT);
                return;
            }

            memset(&zero_ip, 0, sizeof(ogs_ip_t));
            if (memcmp(&bearer->sgw_s5u_ip, &zero_ip, sizeof(ogs_ip_t)) != 0 &&
                memcmp(&bearer->sgw_s5u_ip,
                    &remote_ip, sizeof(ogs_ip_t)) != 0) {

                ogs_assert(sess->pfcp_node);

                /* eNB IP is changed during handover */
                if (sess->pfcp_node->up_function_features.empu) {
                    flags |= OGS_PFCP_MODIFY_END_MARKER;
                } else {
                    ogs_error("UPF does not support End Marker");
                }
            }

            far = bearer->dl_far;
            ogs_assert(far);

            rv = ogs_pfcp_ip_to_outer_header_creation(&remote_ip,
                    &far->outer_header_creation,
                    &far->outer_header_creation_len);
            if (rv != OGS_OK) {
                ogs_error("Cannot set the downlink outer header [EBI:%d]",
                        bearer->ebi);
                ogs_gtp2_send_error_message(gtp_xact,
                        get_sender_f_teid(sess, sender_f_teid),
                        OGS_GTP2_MODIFY_BEARER_RESPONSE_TYPE,
                        OGS_GTP2_CAUSE_SYSTEM_FAILURE);
                return;
            }

            bearer->sgw_s5u_ip = remote_ip;
            bearer->sgw_s5u_teid = be32toh(sgw_s5u_teid->teid);
            far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
            far->outer_header_creation.teid = bearer->sgw_s5u_teid;

            ogs_list_add(&sess->qos_flow_to_modify_list,
                            &bearer->to_modify_node);

            ogs_debug("    SGW_S5U_TEID[0x%x] PGW_S5U_TEID[0x%x]",
                    bearer->sgw_s5u_teid, bearer->pgw_s5u_teid);
        }
    }

    if (ogs_list_count(&sess->qos_flow_to_modify_list)) {
        ogs_pfcp_xact_t *pfcp_xact = NULL;

        /* Need to modify SGW-S5U */
        pfcp_xact = ogs_pfcp_xact_local_create(
                        sess->pfcp_node, pfcp_sess_timeout,
                        OGS_UINT_TO_POINTER(sess->id));
        ogs_assert(pfcp_xact);

        pfcp_xact->epc = true; /* EPC PFCP transaction */
        pfcp_xact->assoc_xact_id = gtp_xact->id;
        pfcp_xact->modify_flags =
            flags|OGS_PFCP_MODIFY_SESSION|
            OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_ACTIVATE;

        pfcp_xact->gtp_pti = OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED;
        pfcp_xact->gtp_cause = OGS_GTP2_CAUSE_UNDEFINED_VALUE;
        pfcp_xact->local_seid = sess->smf_n4_seid;

        ogs_assert(gtpbuf);
        pfcp_xact->gtpbuf = ogs_pkbuf_copy(gtpbuf);
        ogs_assert(pfcp_xact->gtpbuf);

        ogs_assert(OGS_OK == smf_pfcp_send_modify_list(
                sess, smf_n4_build_qos_flow_to_modify_list, pfcp_xact, 0));

    } else {

        /* Check if Handover from Non-3GPP to 3GPP */
        ogs_gtp2_indication_t *indication = NULL;

        ogs_assert(OGS_OK ==
            smf_gtp2_send_modify_bearer_response(sess, gtp_xact, req, false));

        if (req->indication_flags.presence &&
            req->indication_flags.data && req->indication_flags.len) {
            indication = req->indication_flags.data;
        }

        if (indication && indication->handover_indication) {
            /*
             * Handover from Non-3GPP to 3GPP.
             *
             * The Modify Bearer Response has already been sent above, so the
             * 3GPP-side procedure has completed successfully. Deactivating the
             * old WLAN session is a best-effort cleanup step: if no matching
             * WLAN session exists (e.g. it was already released, or the
             * handover indication was set without a Non-3GPP leg), there is
             * simply nothing to deactivate. A peer must not be able to crash
             * the SMF by triggering this path, so log and continue instead of
             * asserting.
             */
            rv = smf_epc_pfcp_send_deactivation(sess,
                    OGS_GTP2_CAUSE_ACCESS_CHANGED_FROM_NON_3GPP_TO_3GPP);
            if (rv != OGS_OK)
                ogs_error("smf_epc_pfcp_send_deactivation() failed "
                        "[cause:ACCESS_CHANGED_FROM_NON_3GPP_TO_3GPP]");
        }
    }
}

void smf_s5c_handle_create_bearer_response(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_create_bearer_response_t *rsp)
{
    int rv;
    uint8_t cause_value;
    ogs_gtp2_cause_t *cause = NULL;
    ogs_gtp2_f_teid_t *sgw_s5u_teid = NULL, *pgw_s5u_teid = NULL;
    smf_bearer_t *bearer = NULL;
    ogs_pool_id_t bearer_id = OGS_INVALID_POOL_ID;
    ogs_pfcp_far_t *dl_far = NULL;
    ogs_ip_t remote_ip;

    ogs_assert(sess);
    ogs_assert(rsp);

    ogs_debug("Create Bearer Response");

    /********************
     * Check Transaction
     ********************/
    ogs_assert(xact);

    bearer_id = OGS_POINTER_TO_UINT(xact->data);
    ogs_assert(bearer_id >= OGS_MIN_POOL_ID && bearer_id <= OGS_MAX_POOL_ID);

    rv = ogs_gtp_xact_commit(xact);
    ogs_expect(rv == OGS_OK);

    /********************
     * Check ALL Context
     ********************/
    bearer = smf_bearer_find_by_id(bearer_id);
    if (!bearer) {
        ogs_error("Bearer has already been removed");
        return;
    }

    /*****************************************
     * Check Mandatory/Conditional IE Missing
     *****************************************/
    cause_value = OGS_GTP2_CAUSE_REQUEST_ACCEPTED;

    if (rsp->bearer_contexts.presence == 0) {
        ogs_error("No Bearer");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (rsp->bearer_contexts.eps_bearer_id.presence == 0) {
        ogs_error("No EPS Bearer ID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (rsp->bearer_contexts.s5_s8_u_pgw_f_teid.presence &&
        rsp->bearer_contexts.s5_s8_u_sgw_f_teid.presence) {
        if (ogs_gtp2_f_teid_check(
                &rsp->bearer_contexts.s5_s8_u_pgw_f_teid) != OGS_OK ||
            ogs_gtp2_f_teid_check(
                &rsp->bearer_contexts.s5_s8_u_sgw_f_teid) != OGS_OK)
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        if (rsp->bearer_contexts.s5_s8_u_pgw_f_teid.presence)
            pgw_s5u_teid = rsp->bearer_contexts.s5_s8_u_pgw_f_teid.data;
        if (rsp->bearer_contexts.s5_s8_u_sgw_f_teid.presence)
            sgw_s5u_teid = rsp->bearer_contexts.s5_s8_u_sgw_f_teid.data;
    }

    if (rsp->bearer_contexts.s2b_u_pgw_f_teid.presence &&
        rsp->bearer_contexts.s2b_u_epdg_f_teid_8.presence) {
        if (ogs_gtp2_f_teid_check(
                &rsp->bearer_contexts.s2b_u_pgw_f_teid) != OGS_OK ||
            ogs_gtp2_f_teid_check(
                &rsp->bearer_contexts.s2b_u_epdg_f_teid_8) != OGS_OK)
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_INCORRECT;
        if (rsp->bearer_contexts.s2b_u_pgw_f_teid.presence)
            pgw_s5u_teid = rsp->bearer_contexts.s2b_u_pgw_f_teid.data;
        if (rsp->bearer_contexts.s2b_u_epdg_f_teid_8.presence)
            sgw_s5u_teid = rsp->bearer_contexts.s2b_u_epdg_f_teid_8.data;
    }

    if (!pgw_s5u_teid) {
        ogs_error("No PGW TEID");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }
    if (!sgw_s5u_teid) {
        ogs_error("No SGW TEID");
        cause_value = OGS_GTP2_CAUSE_CONDITIONAL_IE_MISSING;
    }

    if (rsp->cause.presence == 0) {
        ogs_error("No Cause");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (rsp->bearer_contexts.cause.presence == 0) {
        ogs_error("No Bearer Cause");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED)
        goto remove_bearer;

    /********************
     * Check Cause Value
     ********************/
    cause = rsp->bearer_contexts.cause.data;
    ogs_assert(cause);
    cause_value = cause->value;
    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_error("GTP Bearer Cause [VALUE:%d]", cause_value);
        goto remove_bearer;
    }

    cause = rsp->cause.data;
    ogs_assert(cause);
    cause_value = cause->value;
    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_error("GTP Cause [Value:%d]", cause_value);
        goto remove_bearer;
    }

    /********************
     * Check ALL Context
     ********************/
    ogs_assert(bearer);
    ogs_assert(sess);

    /* Find the Bearer by PGW-S5U-TEID */
    ogs_assert(pgw_s5u_teid);
    bearer = smf_bearer_find_by_pgw_s5u_teid(sess, be32toh(pgw_s5u_teid->teid));
    if (!bearer) {
        ogs_error("smf_bearer_find_by_pgw_s5u_teid() failed");
        return;
    }

    /* Data Plane(DL) : SGW-S5U */
    ogs_assert(sgw_s5u_teid);
    rv = ogs_gtp2_f_teid_to_ip(sgw_s5u_teid, &remote_ip);
    if (rv != OGS_OK) {
        ogs_error("Invalid SGW-S5U F-TEID [EBI:%d]",
                rsp->bearer_contexts.eps_bearer_id.u8);
        goto remove_bearer;
    }

    ogs_debug("Create Bearer Response : SGW[0x%x] --> SMF[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    /* Setup FAR */
    dl_far = bearer->dl_far;
    ogs_assert(dl_far);

    rv = ogs_pfcp_ip_to_outer_header_creation(&remote_ip,
            &dl_far->outer_header_creation,
            &dl_far->outer_header_creation_len);
    if (rv != OGS_OK) {
        ogs_error("Cannot set the downlink outer header [EBI:%d]",
                rsp->bearer_contexts.eps_bearer_id.u8);
        goto remove_bearer;
    }

    bearer->ebi = rsp->bearer_contexts.eps_bearer_id.u8;
    bearer->sgw_s5u_ip = remote_ip;
    bearer->sgw_s5u_teid = be32toh(sgw_s5u_teid->teid);

    if (bearer->delete_when_created) {
        /*
         * The PCC rule was removed while the Create Bearer Request was
         * waiting for this response.  The EPS Bearer ID is known now:
         * deactivate the bearer instead of activating it, and the Delete
         * Bearer Request follows as for any removed PCC rule.
         */
        ogs_assert(OGS_OK ==
            smf_epc_pfcp_send_one_bearer_modification_request(
                bearer, OGS_INVALID_POOL_ID,
                OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_DEACTIVATE,
                OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED,
                OGS_GTP2_CAUSE_UNDEFINED_VALUE));
        return;
    }

    dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
    dl_far->outer_header_creation.teid = bearer->sgw_s5u_teid;

    ogs_assert(OGS_OK ==
        smf_epc_pfcp_send_one_bearer_modification_request(
            bearer, OGS_INVALID_POOL_ID,
            OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_ACTIVATE,
            OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED,
            OGS_GTP2_CAUSE_UNDEFINED_VALUE));
    return;

remove_bearer:
    /* The UPF already has rules for this dedicated bearer. */
    rv = smf_epc_pfcp_send_one_bearer_modification_request(
            bearer, OGS_INVALID_POOL_ID, OGS_PFCP_MODIFY_REMOVE,
            OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED,
            OGS_GTP2_CAUSE_UNDEFINED_VALUE);
    if (rv != OGS_OK)
        ogs_error("Cannot remove bearer [%d]", bearer->id);
}

void smf_s5c_handle_update_bearer_response(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_update_bearer_response_t *rsp)
{
    int rv;
    uint8_t cause_value;
    ogs_gtp2_cause_t *cause = NULL;
    uint64_t gtp_flags = 0;
    uint64_t pfcp_flags = 0;
    smf_bearer_t *bearer = NULL;
    ogs_pool_id_t bearer_id = OGS_INVALID_POOL_ID;

    ogs_assert(sess);
    ogs_assert(rsp);

    ogs_debug("Update Bearer Response");

    /********************
     * Check Transaction
     ********************/
    ogs_assert(xact);
    gtp_flags = xact->update_flags;
    ogs_assert(gtp_flags);

    bearer_id = OGS_POINTER_TO_UINT(xact->data);
    ogs_assert(bearer_id >= OGS_MIN_POOL_ID && bearer_id <= OGS_MAX_POOL_ID);

    rv = ogs_gtp_xact_commit(xact);
    ogs_expect(rv == OGS_OK);

    /*****************************************
     * Check Mandatory/Conditional IE Missing
     *****************************************/
    cause_value = OGS_GTP2_CAUSE_REQUEST_ACCEPTED;

    if (rsp->bearer_contexts.presence == 0) {
        ogs_error("No Bearer");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (rsp->bearer_contexts.eps_bearer_id.presence == 0) {
        ogs_error("No EPS Bearer ID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (rsp->cause.presence == 0) {
        ogs_error("No Cause");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (rsp->bearer_contexts.cause.presence == 0) {
        ogs_error("No Bearer Cause");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        return;
    }

    /********************
     * Check Cause Value
     ********************/
    ogs_assert(cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED);

    cause = rsp->bearer_contexts.cause.data;
    ogs_assert(cause);
    cause_value = cause->value;
    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_error("GTP Bearer Cause [VALUE:%d]", cause_value);
        return;
    }

    cause = rsp->cause.data;
    ogs_assert(cause);
    cause_value = cause->value;
    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_error("GTP Cause [Value:%d]", cause_value);
        return;
    }

    /********************
     * Check ALL Context
     ********************/
    bearer = smf_bearer_find_by_id(bearer_id);
    if (!bearer) {
        ogs_error("Bearer has already been removed");
        return;
    }

    ogs_debug("    SGW_S5C_TEID[0x%x] SMF_N4_TEID[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    ogs_debug("Update Bearer Response : SGW[0x%x] --> SMF[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    if (gtp_flags & OGS_GTP_MODIFY_TFT_UPDATE) {
        pfcp_flags |= OGS_PFCP_MODIFY_EPC_TFT_UPDATE;
        smf_bearer_tft_update(bearer);
    }

    if (gtp_flags & OGS_GTP_MODIFY_QOS_UPDATE) {
        pfcp_flags |= OGS_PFCP_MODIFY_EPC_QOS_UPDATE;
        smf_bearer_qos_update(bearer);
    }

    if (pfcp_flags)
        ogs_assert(OGS_OK ==
            smf_epc_pfcp_send_one_bearer_modification_request(
                bearer, OGS_INVALID_POOL_ID, pfcp_flags,
                OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED,
                OGS_GTP2_CAUSE_UNDEFINED_VALUE));
}

/* return true if entire session must be released */
bool smf_s5c_handle_delete_bearer_response(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_delete_bearer_response_t *rsp)
{
    int rv;
    uint8_t cause_value;
    smf_bearer_t *bearer = NULL;
    ogs_pool_id_t bearer_id = OGS_INVALID_POOL_ID;

    ogs_assert(sess);
    ogs_assert(rsp);

    ogs_debug("Delete Bearer Response");

    /********************
     * Check Transaction
     ********************/
    ogs_assert(xact);

    bearer_id = OGS_POINTER_TO_UINT(xact->data);
    ogs_assert(bearer_id >= OGS_MIN_POOL_ID && bearer_id <= OGS_MAX_POOL_ID);

    rv = ogs_gtp_xact_commit(xact);
    ogs_expect(rv == OGS_OK);

    bearer = smf_bearer_find_by_id(bearer_id);
    if (!bearer) {
        ogs_error("Bearer has already been removed");
        /* Release entire session: */
        return true;
    }

    if (rsp->linked_eps_bearer_id.presence) {
        /*
         * 1. SMF sends Delete Bearer Request(DEFAULT BEARER) to SGW/MME.
         * 2. MME sends Delete Bearer Response to SGW/SMF.
         *
         * OR
         *
         * 1. SMF sends Delete Bearer Request(DEFAULT BEARER) to ePDG.
         * 2. ePDG sends Delete Bearer Response(DEFAULT BEARER) to SMF.
         */
        if (rsp->cause.presence) {
            ogs_gtp2_cause_t *cause = rsp->cause.data;
            ogs_assert(cause);

            cause_value = cause->value;
            if (cause->value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
            } else {
                ogs_error("GTP Cause [Value:%d]", cause_value);
            }
        } else {
            ogs_error("No Cause");
        }
        /* Release entire session: */
        return true;
    }

    /*
     * 1. MME sends Bearer Resource Command to SGW/SMF.
     * 2. SMF sends Delete Bearer Request(DEDICATED BEARER) to SGW/MME
     * 3. MME sends Delete Bearer Response(DEDICATED BEARER) to SGW/SMF
     *
     * OR
     *
     * 1. SMF sends Delete Bearer Request(DEDICATED BEARER) to SGW/MME
     * 2. MME sends Delete Bearer Response(DEDICATED BEARER) to SGW/SMF
     */
    if (rsp->bearer_contexts.presence == 0) {
        ogs_error("No Bearer");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (rsp->bearer_contexts.eps_bearer_id.presence == 0) {
        ogs_error("No EPS Bearer ID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (rsp->cause.presence) {
        ogs_gtp2_cause_t *cause = rsp->cause.data;
        ogs_assert(cause);

        cause_value = cause->value;
        if (cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
            if (rsp->bearer_contexts.cause.presence) {
                cause = rsp->bearer_contexts.cause.data;
                ogs_assert(cause);

                if (cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
                } else {
                    ogs_error("GTP Cause [Value:%d]", cause_value);
                }
            } else {
                ogs_error("No Cause");
            }
        } else {
            ogs_error("GTP Cause [Value:%d]", cause_value);
        }
    } else {
        ogs_error("No Cause");
    }

    ogs_debug("    SGW_S5C_TEID[0x%x] SMF_N4_TEID[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    ogs_debug("Delete Bearer Response : SGW[0x%x] --> SMF[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    ogs_assert(OGS_OK ==
        smf_epc_pfcp_send_one_bearer_modification_request(
            bearer, OGS_INVALID_POOL_ID, OGS_PFCP_MODIFY_REMOVE,
            OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED,
            OGS_GTP2_CAUSE_UNDEFINED_VALUE));
    return false;
}

static int reconfigure_packet_filter(smf_pf_t *pf, ogs_gtp2_tft_t *tft, int i)
{
    int j;

    ogs_assert(pf);
    ogs_assert(tft);

    memset(&pf->ipfw_rule, 0, sizeof(ogs_ipfw_rule_t));
    pf->direction = tft->pf[i].direction;
    for (j = 0; j < tft->pf[i].content.num_of_component; j++) {
        switch(tft->pf[i].content.component[j].type) {
        case OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE:
            pf->ipfw_rule.proto = tft->pf[i].content.component[j].proto;
            break;
        case OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE:
            pf->ipfw_rule.ipv4_dst = 1;
            pf->ipfw_rule.ip.dst.addr[0] =
                tft->pf[i].content.component[j].ipv4.addr;
            pf->ipfw_rule.ip.dst.mask[0] =
                tft->pf[i].content.component[j].ipv4.mask;
            break;
        case OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE:
            pf->ipfw_rule.ipv4_src = 1;
            pf->ipfw_rule.ip.src.addr[0] =
                tft->pf[i].content.component[j].ipv4.addr;
            pf->ipfw_rule.ip.src.mask[0] =
                tft->pf[i].content.component[j].ipv4.mask;
            break;
        case OGS_PACKET_FILTER_IPV6_REMOTE_ADDRESS_TYPE:
            pf->ipfw_rule.ipv6_dst = 1;
            memcpy(pf->ipfw_rule.ip.dst.addr,
                tft->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.dst.addr));
            memcpy(pf->ipfw_rule.ip.dst.mask,
                tft->pf[i].content.component[j].ipv6_mask.mask,
                sizeof(pf->ipfw_rule.ip.dst.mask));
            break;
        case OGS_PACKET_FILTER_IPV6_REMOTE_ADDRESS_PREFIX_LENGTH_TYPE:
            pf->ipfw_rule.ipv6_dst = 1;
            memcpy(pf->ipfw_rule.ip.dst.addr,
                tft->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.dst.addr));
            n2mask((struct in6_addr *)pf->ipfw_rule.ip.dst.mask,
                tft->pf[i].content.component[j].ipv6.prefixlen);
            break;
        case OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_TYPE:
            pf->ipfw_rule.ipv6_src = 1;
            memcpy(pf->ipfw_rule.ip.src.addr,
                tft->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.src.addr));
            memcpy(pf->ipfw_rule.ip.src.mask,
                tft->pf[i].content.component[j].ipv6_mask.mask,
                sizeof(pf->ipfw_rule.ip.src.mask));
            break;
        case OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_PREFIX_LENGTH_TYPE:
            pf->ipfw_rule.ipv6_src = 1;
            memcpy(pf->ipfw_rule.ip.src.addr,
                tft->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.src.addr));
            n2mask((struct in6_addr *)pf->ipfw_rule.ip.src.mask,
                tft->pf[i].content.component[j].ipv6.prefixlen);
            break;
        case OGS_PACKET_FILTER_SINGLE_LOCAL_PORT_TYPE:
            pf->ipfw_rule.port.src.low = pf->ipfw_rule.port.src.high =
                    tft->pf[i].content.component[j].port.low;
            break;
        case OGS_PACKET_FILTER_SINGLE_REMOTE_PORT_TYPE:
            pf->ipfw_rule.port.dst.low = pf->ipfw_rule.port.dst.high =
                    tft->pf[i].content.component[j].port.low;
            break;
        case OGS_PACKET_FILTER_LOCAL_PORT_RANGE_TYPE:
            pf->ipfw_rule.port.src.low =
                tft->pf[i].content.component[j].port.low;
            pf->ipfw_rule.port.src.high =
                tft->pf[i].content.component[j].port.high;
            break;
        case OGS_PACKET_FILTER_REMOTE_PORT_RANGE_TYPE:
            pf->ipfw_rule.port.dst.low =
                tft->pf[i].content.component[j].port.low;
            pf->ipfw_rule.port.dst.high =
                tft->pf[i].content.component[j].port.high;
            break;
        default:
            ogs_error("Unknown Packet Filter Type(%d)",
                    tft->pf[i].content.component[j].type);
            return OGS_ERROR;
        }
    }

    return j;
}

/*
 * Build the i-th packet filter of the TFT into 'new_pf': its direction,
 * its IPFW rule and the flow description that is sent to the UPF.
 *
 * 'new_pf' is a temporary packet filter that does not belong to any
 * bearer, so a failure here never changes the bearer. See
 * smf_s5c_handle_bearer_resource_command() for why every packet filter is
 * built before the bearer is changed (Issue #5339).
 *
 * On success, the caller owns new_pf->flow_description. It is either moved
 * to a bearer packet filter by apply_packet_filter() or released by
 * discard_new_packet_filters().
 */
static int build_packet_filter(smf_pf_t *new_pf, ogs_gtp2_tft_t *tft, int i)
{
    ogs_assert(new_pf);
    ogs_assert(tft);

    if (reconfigure_packet_filter(new_pf, tft, i) < 0) {
        ogs_error("Invalid packet filter component [identifier=%d]",
                tft->pf[i].identifier);
        return OGS_ERROR;
    }

/*
 * Refer to lib/ipfw/ogs-ipfw.h
 * Issue #338
 *
 * <DOWNLINK/BI-DIRECTIONAL>
 * TFT : Local <UE_IP> <UE_PORT> REMOTE <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
 *
 * <UPLINK>
 * TFT : Local <UE_IP> <UE_PORT> REMOTE <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 */
    if (new_pf->direction == OGS_FLOW_DOWNLINK_ONLY)
        ogs_ipfw_rule_swap(&new_pf->ipfw_rule);

/*
 * Issue #338
 *
 * <DOWNLINK/BI-DIRECTIONAL>
 * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
 * -->
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * PFCP : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 *
 * <UPLINK>
 * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * PFCP : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 */
    if (new_pf->direction == OGS_FLOW_UPLINK_ONLY) {
        ogs_ipfw_rule_t tmp;
        ogs_ipfw_copy_and_swap(&tmp, &new_pf->ipfw_rule);
        new_pf->flow_description = ogs_ipfw_encode_flow_description(&tmp);
    } else {
        new_pf->flow_description =
            ogs_ipfw_encode_flow_description(&new_pf->ipfw_rule);
    }

    /*
     * ogs_ipfw_encode_flow_description() returns NULL for a rule that
     * cannot be written as a flow description, e.g. a non-contiguous
     * IPv4 mask such as 255.0.255.0, or when memory allocation fails.
     */
    if (!new_pf->flow_description) {
        ogs_error("Invalid packet filter [identifier=%d, pf-direction=%d]",
                tft->pf[i].identifier, new_pf->direction);
        return OGS_ERROR;
    }

    return OGS_OK;
}

/*
 * Copy a packet filter built by build_packet_filter() into a packet filter
 * of the bearer. This step cannot fail, so the bearer is never left with
 * a half-updated packet filter.
 *
 * The flow description is moved, not copied. 'pf' takes ownership of the
 * string, and new_pf->flow_description is cleared so that
 * discard_new_packet_filters() does not free it a second time.
 *
 * The old flow description of 'pf' is freed here, but dl_pdr/ul_pdr->flow[]
 * may still point to it. The caller must rebuild those references with
 * smf_bearer_tft_update() before the PDRs are used again.
 */
static void apply_packet_filter(smf_pf_t *pf, smf_pf_t *new_pf)
{
    ogs_assert(pf);
    ogs_assert(new_pf);
    ogs_assert(new_pf->flow_description);

    pf->direction = new_pf->direction;
    memcpy(&pf->ipfw_rule, &new_pf->ipfw_rule, sizeof(pf->ipfw_rule));

    if (pf->flow_description)
        ogs_free(pf->flow_description);
    pf->flow_description = new_pf->flow_description;
    new_pf->flow_description = NULL;
}

/*
 * Free the flow descriptions that were built but not moved to the bearer
 * because the request is rejected.
 */
static void discard_new_packet_filters(smf_pf_t *new_pf, int num_of_new_pf)
{
    int i;

    ogs_assert(new_pf);

    for (i = 0; i < num_of_new_pf; i++) {
        if (new_pf[i].flow_description) {
            ogs_free(new_pf[i].flow_description);
            new_pf[i].flow_description = NULL;
        }
    }
}

void smf_s5c_handle_bearer_resource_command(
        smf_sess_t *sess, ogs_gtp_xact_t *xact,
        ogs_gtp2_bearer_resource_command_t *cmd,
        ogs_gtp2_sender_f_teid_t *sender_f_teid)
{
    int rv;
    uint8_t cause_value = 0;
    int i;

    ogs_gtp2_header_t h;
    ogs_pkbuf_t *pkbuf = NULL;

    smf_bearer_t *bearer = NULL;
    smf_pf_t *pf = NULL;

    int16_t decoded;
    ogs_gtp2_tft_t tft;

    /* Packet filters built from the TFT before the bearer is changed */
    smf_pf_t new_pf[OGS_MAX_NUM_OF_FLOW_IN_GTP];
    int num_of_new_pf = 0;
    int num_of_pf_to_add = 0;

    int tft_update = 0;
    int qos_update = 0;
    int tft_delete = 0;

    ogs_assert(xact);
    ogs_assert(cmd);
    ogs_assert(sender_f_teid);

    ogs_debug("Bearer Resource Command");

    xact->linked_eps_bearer_id = cmd->linked_eps_bearer_id;
    xact->procedure_transaction_id = cmd->procedure_transaction_id;

    /************************
     * Check Session Context
     ************************/
    cause_value = OGS_GTP2_CAUSE_REQUEST_ACCEPTED;

    if (!sess) {
        ogs_error("No Context");
        cause_value = OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND;
    } else {
        if (cmd->linked_eps_bearer_id.presence == 0) {
            ogs_error("No EPS Bearer ID");
            cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
        }

        if (cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
            uint8_t ebi = cmd->linked_eps_bearer_id.u8;

            if (cmd->eps_bearer_id.presence)
                ebi = cmd->eps_bearer_id.u8;

            bearer = smf_bearer_find_by_ebi(sess, ebi);
            if (!bearer) {
                ogs_error("No Context for Linked EPS Bearer ID[%d:%d]",
                        cmd->linked_eps_bearer_id.u8, ebi);
                cause_value = OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND;
            }
        }
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_gtp2_send_error_message(
                xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE, cause_value);
        return;
    }

    /*****************************************
     * Check Mandatory/Conditional IE Missing
     *****************************************/
    ogs_assert(cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED);

    if (cmd->procedure_transaction_id.presence == 0) {
        ogs_error("No PTI");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }
    if (cmd->traffic_aggregate_description.presence == 0) {
        ogs_error("No Traffic aggregate description(TAD)");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (cmd->linked_eps_bearer_id.presence == 0) {
        ogs_error("No Linked EPS Bearer ID");
        cause_value = OGS_GTP2_CAUSE_MANDATORY_IE_MISSING;
    }

    if (cause_value != OGS_GTP2_CAUSE_REQUEST_ACCEPTED) {
        ogs_gtp2_send_error_message(
                xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE, cause_value);
        return;
    }

    /********************
     * Check ALL Context
     ********************/
    ogs_assert(bearer);
    ogs_assert(sess);

    ogs_debug("    SGW_S5C_TEID[0x%x] PGW_S5C_TEID[0x%x]",
            sess->sgw_s5c_teid, sess->smf_n4_teid);

    decoded = ogs_gtp2_parse_tft(&tft, &cmd->traffic_aggregate_description);
    if (cmd->traffic_aggregate_description.len != decoded) {
        ogs_error("ogs_gtp2_parse_tft() failed");
        ogs_log_hexdump(OGS_LOG_ERROR,
            cmd->traffic_aggregate_description.data,
            cmd->traffic_aggregate_description.len);
        ogs_gtp2_send_error_message(
                xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                OGS_GTP2_CAUSE_INVALID_MESSAGE_FORMAT);
        return;
    }

    ogs_assert(cmd->traffic_aggregate_description.len == decoded);

    /*
     * TS 24.008 10.5.6.12: packet filter direction 00 is a pre Rel-7 TFT
     * filter and names no traffic direction.  smf_bearer_tft_update() can
     * only place downlink, uplink or bi-directional filters and aborts the
     * SMF on anything else, so reject the request before any packet filter
     * of the bearer is created or changed.
     */
    if (tft.code == OGS_GTP2_TFT_CODE_CREATE_NEW_TFT ||
        tft.code == OGS_GTP2_TFT_CODE_ADD_PACKET_FILTERS_TO_EXISTING_TFT ||
        tft.code == OGS_GTP2_TFT_CODE_REPLACE_PACKET_FILTERS_IN_EXISTING) {
        for (i = 0; i < tft.num_of_packet_filter &&
                    i < OGS_MAX_NUM_OF_FLOW_IN_GTP; i++) {
            if (tft.pf[i].direction != OGS_FLOW_DOWNLINK_ONLY &&
                tft.pf[i].direction != OGS_FLOW_UPLINK_ONLY &&
                tft.pf[i].direction != OGS_FLOW_BIDIRECTIONAL) {
                ogs_error("Unsupported packet filter direction [%d]",
                        tft.pf[i].direction);
                ogs_gtp2_send_error_message(
                    xact, get_sender_f_teid(sess, sender_f_teid),
                    OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                    OGS_GTP2_CAUSE_SEMANTIC_ERRORS_IN_PACKET_FILTER);
                return;
            }
        }
    }

    /*
     * Build every packet filter of the TFT before the bearer is changed.
     *
     * Building a packet filter can fail on UE input, e.g. an unknown
     * component type or a non-contiguous IPv4 mask. Previously each packet
     * filter of the bearer was changed while it was being built, so a
     * rejected request could leave the bearer changed (Issue #5339):
     *
     * - A packet filter with a NULL flow description stayed in the bearer.
     *   The next valid TFT update copied it into the PDR, and
     *   ogs_pfcp_build_update_pdr() crashed in strlen().
     * - Packet filters that came before the invalid one were already
     *   changed, and CREATE_NEW_TFT had already removed the whole TFT.
     *   Since the next TFT update sends all SDF filters of the PDR, these
     *   changes would reach the UPF although the request was rejected.
     *
     * So the request is checked as a whole first. If any packet filter is
     * invalid, the request is rejected and the bearer is left as it was.
     */
    memset(new_pf, 0, sizeof(new_pf));

    if (tft.code == OGS_GTP2_TFT_CODE_CREATE_NEW_TFT ||
        tft.code == OGS_GTP2_TFT_CODE_ADD_PACKET_FILTERS_TO_EXISTING_TFT ||
        tft.code == OGS_GTP2_TFT_CODE_REPLACE_PACKET_FILTERS_IN_EXISTING) {
        num_of_new_pf = ogs_min(
                tft.num_of_packet_filter, OGS_MAX_NUM_OF_FLOW_IN_GTP);

        for (i = 0; i < num_of_new_pf; i++) {
            /*
             * REPLACE ignores a packet filter whose identifier is not in
             * the bearer (see below), so it is not checked here either.
             */
            if (tft.code ==
                    OGS_GTP2_TFT_CODE_REPLACE_PACKET_FILTERS_IN_EXISTING &&
                !smf_pf_find_by_identifier(bearer, tft.pf[i].identifier+1))
                continue;

            if (build_packet_filter(&new_pf[i], &tft, i) != OGS_OK) {
                ogs_error("Reject TFT: invalid packet filter [index=%d]", i);
                discard_new_packet_filters(new_pf, num_of_new_pf);
                ogs_gtp2_send_error_message(
                    xact, get_sender_f_teid(sess, sender_f_teid),
                    OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                    OGS_GTP2_CAUSE_SEMANTIC_ERRORS_IN_PACKET_FILTER);
                return;
            }
        }
    }

    /*
     * ADD creates a new packet filter for each identifier that is not in
     * the bearer yet. Check that the bearer has room for all of them now.
     * Running out of room in the middle of the loop below would leave
     * the earlier packet filters added although the request is rejected.
     *
     * CREATE_NEW_TFT does not need this check. It removes every packet
     * filter of the bearer first, and a TFT never carries more packet
     * filters (OGS_MAX_NUM_OF_FLOW_IN_GTP) than a bearer can hold
     * (OGS_MAX_NUM_OF_FLOW_IN_BEARER).
     */
    if (tft.code == OGS_GTP2_TFT_CODE_ADD_PACKET_FILTERS_TO_EXISTING_TFT) {
        for (i = 0; i < num_of_new_pf; i++) {
            if (!smf_pf_find_by_identifier(bearer, tft.pf[i].identifier+1))
                num_of_pf_to_add++;
        }

        if (num_of_pf_to_add > ogs_pool_avail(&bearer->pf_identifier_pool)) {
            ogs_error("Overflow: PacketFilter in Bearer [add:%d, avail:%d]",
                    num_of_pf_to_add,
                    ogs_pool_avail(&bearer->pf_identifier_pool));
            discard_new_packet_filters(new_pf, num_of_new_pf);
            ogs_gtp2_send_error_message(
                xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE);
            return;
        }
    }

    /*
     * From here on, every packet filter has been built successfully.
     * Changing the bearer only moves the built packet filters into it.
     */
    if (tft.code == OGS_GTP2_TFT_CODE_NO_TFT_OPERATION) {
        /* No operation */
    } else if (tft.code == OGS_GTP2_TFT_CODE_DELETE_EXISTING_TFT) {
        smf_pf_remove_all(bearer);
        tft_delete = 1;
    } else if (tft.code ==
            OGS_GTP2_TFT_CODE_REPLACE_PACKET_FILTERS_IN_EXISTING) {
        for (i = 0; i < num_of_new_pf; i++) {
            pf = smf_pf_find_by_identifier(bearer, tft.pf[i].identifier+1);
            if (pf) {
                apply_packet_filter(pf, &new_pf[i]);
                tft_update = 1;
            }
        }
    } else if (tft.code ==
                OGS_GTP2_TFT_CODE_ADD_PACKET_FILTERS_TO_EXISTING_TFT ||
                tft.code == OGS_GTP2_TFT_CODE_CREATE_NEW_TFT) {
        if (tft.code == OGS_GTP2_TFT_CODE_CREATE_NEW_TFT)
            smf_pf_remove_all(bearer);

        for (i = 0; i < num_of_new_pf; i++) {
            pf = smf_pf_find_by_identifier(bearer, tft.pf[i].identifier+1);
            if (!pf)
                pf = smf_pf_add(bearer);
            /*
             * The per-bearer packet filter pool is limited to
             * OGS_MAX_NUM_OF_FLOW_IN_BEARER. The UE can exceed it by adding
             * packet filters that do not match an existing identifier,
             * so this is UE input, not an internal error.
             *
             * The room check above rejects such a request before the bearer
             * is changed. This branch remains because smf_pf_add() can also
             * fail on the per-session precedence pool.
             */
            if (!pf) {
                ogs_error("Overflow: PacketFilter in Bearer");
                /*
                 * The packet filters before this one have already been
                 * applied, and their old flow descriptions were freed.
                 * Rebuild the PDR flow references so that they do not
                 * point to the freed strings.
                 */
                smf_bearer_tft_update(bearer);
                discard_new_packet_filters(new_pf, num_of_new_pf);
                ogs_gtp2_send_error_message(
                    xact, get_sender_f_teid(sess, sender_f_teid),
                    OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                    OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE);
                return;
            }

            apply_packet_filter(pf, &new_pf[i]);
            tft_update = 1;
        }
    } else if (tft.code ==
            OGS_GTP2_TFT_CODE_DELETE_PACKET_FILTERS_FROM_EXISTING) {
        for (i = 0; i < tft.num_of_packet_filter &&
                    i <= OGS_MAX_NUM_OF_FLOW_IN_GTP; i++) {
            pf = smf_pf_find_by_identifier(bearer, tft.pf[i].identifier+1);
            if (pf)
                smf_pf_remove(pf);
        }

        if (ogs_list_count(&bearer->pf_list))
            tft_update = 1;
        else
            tft_delete = 1;
    }

    if (cmd->flow_quality_of_service.presence) {
        ogs_gtp2_flow_qos_t flow_qos;

        decoded = ogs_gtp2_parse_flow_qos(
                &flow_qos, &cmd->flow_quality_of_service);
        if (GTP2_FLOW_QOS_LEN != decoded) {
            ogs_error("Invalid Flow QoS IE length (decoded=%d, ie_len=%u)",
                      decoded, GTP2_FLOW_QOS_LEN);
            ogs_gtp2_send_error_message(
                    xact, get_sender_f_teid(sess, sender_f_teid),
                    OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                    OGS_GTP2_CAUSE_INVALID_MESSAGE_FORMAT);
            return;
        }

        /*
         * TS 24.301 6.5.4.2: the UE can change the GBR of a GBR bearer
         * only, and TS 29.274 8.15: a non-GBR bearer has no bit rates.
         * So ignore the Flow QoS for a non-GBR bearer. This includes
         * the default bearer, whose QoS is in sess->session.qos and
         * not in bearer->qos.
         */
        if (bearer->qos.mbr.downlink || bearer->qos.mbr.uplink ||
            bearer->qos.gbr.downlink || bearer->qos.gbr.uplink) {
            bearer->qos.mbr.uplink = flow_qos.ul_mbr;
            bearer->qos.mbr.downlink = flow_qos.dl_mbr;
            bearer->qos.gbr.uplink = flow_qos.ul_gbr;
            bearer->qos.gbr.downlink = flow_qos.dl_gbr;

            qos_update = 1;
        } else {
            ogs_warn("Ignore Flow QoS for non-GBR bearer [EBI:%d]",
                    bearer->ebi);
        }
    }

    if (tft_update == 0 && tft_delete == 0 && qos_update == 0) {
        /* No modification */
        ogs_gtp2_send_error_message(
                xact, get_sender_f_teid(sess, sender_f_teid),
                OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE,
                OGS_GTP2_CAUSE_SERVICE_NOT_SUPPORTED);
        return;
    }

    if (tft_delete) {
        /*
         * TS23.214
         * 6.3.1.7 Procedures with modification of bearer
         * p50
         * 2.  ...
         * For "PGW/MME initiated bearer deactivation procedure",
         * PGW-C shall indicate PGW-U to stop counting and stop
         * forwarding downlink packets for the affected bearer(s).
         */
        ogs_assert(OGS_OK ==
            smf_epc_pfcp_send_one_bearer_modification_request(
                bearer, xact->id,
                OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_DEACTIVATE,
                cmd->procedure_transaction_id.u8,
                OGS_GTP2_CAUSE_UNDEFINED_VALUE));

    } else {
        memset(&h, 0, sizeof(ogs_gtp2_header_t));
        h.teid = sess->sgw_s5c_teid;
        h.type = OGS_GTP2_UPDATE_BEARER_REQUEST_TYPE;

        pkbuf = smf_s5c_build_update_bearer_request(
                h.type, bearer, cmd->procedure_transaction_id.u8,
                tft_update ? &tft : NULL, qos_update);
        if (!pkbuf) {
            ogs_error("smf_s5c_build_update_bearer_request() failed");
            return;
        }

        rv = ogs_gtp_xact_update_tx(xact, &h, pkbuf);
        if (rv != OGS_OK) {
            ogs_error("ogs_gtp_xact_update_tx() failed");
            return;
        }

        if (tft_update)
            xact->update_flags |= OGS_GTP_MODIFY_TFT_UPDATE;
        if (qos_update)
            xact->update_flags |= OGS_GTP_MODIFY_QOS_UPDATE;

        /* IMPORTANT:
         *
         * When initiaited by Bearer Resource Command, there must be bearer context
         * in the Transaction. Otherwise, the bearer context cannot be found
         * in GTP response message.
         *
         * For example,
         * 1. MME sends Bearer Resource Command to SGW-C, SMF.
         * 2. SMF sends Update/Delete Bearer Request to the SGW-C, MME.
         * 3. MME sends Update/Delete Bearer Response to thw SGW-C, SMF.
         *
         * On number 3 step, if MME sends Response without Bearer Context,
         * we need a way to find Bearer context.
         *
         * To do this, I saved Bearer Context in Transaction Context.
         */
        xact->data = OGS_UINT_TO_POINTER(bearer->id);

        rv = ogs_gtp_xact_commit(xact);
        ogs_expect(rv == OGS_OK);
    }
}
