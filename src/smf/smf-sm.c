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

#include "context.h"
#include "gtp-path.h"
#include "fd-path.h"
#include "pfcp-path.h"
#include "sbi-path.h"
#include "s5c-handler.h"
#include "gn-handler.h"
#include "gx-handler.h"
#include "gy-handler.h"
#include "nnrf-handler.h"
#include "namf-handler.h"
#include "nsmf-handler.h"
#include "npcf-handler.h"
#include "nsmf-handler.h"
#include "binding.h"

void smf_state_initial(ogs_fsm_t *s, smf_event_t *e)
{
    smf_sm_debug(e);

    ogs_assert(s);

    OGS_FSM_TRAN(s, &smf_state_operational);
}

void smf_state_final(ogs_fsm_t *s, smf_event_t *e)
{
    smf_sm_debug(e);

    ogs_assert(s);
}

/* TS 29.502 5.2.2.2.1 and 5.2.2.7.1: release an established
 * session's N4 resources before processing the colliding initial Create. */
static bool defer_session_create(ogs_sbi_message_t *message,
        ogs_sbi_stream_t *stream, bool resumed)
{
    OpenAPI_sm_context_create_data_t *sm = message->SmContextCreateData;
    OpenAPI_pdu_session_create_data_t *pdu = message->PduSessionCreateData;
    OpenAPI_request_type_e type;
    bool ma_request;
    char *supi;
    int psi;
    ogs_event_t *create;
    smf_ue_t *ue;
    smf_sess_t *sess;
    smf_event_t release = { 0 };

    if (message->h.resource.component[1])
        return false;

    if (sm && sm->is_pdu_session_id) {
        supi = sm->supi;
        psi = sm->pdu_session_id;
        type = sm->request_type;
        ma_request = sm->is_ma_request_ind && sm->ma_request_ind;
    } else if (pdu && pdu->is_pdu_session_id) {
        supi = pdu->supi;
        psi = pdu->pdu_session_id;
        type = pdu->request_type;
        ma_request = pdu->is_ma_request_ind && pdu->ma_request_ind;
    } else
        return false;

    if (!supi || !*supi || !ogs_pdu_session_id_is_valid(psi))
        return false;

    ue = smf_ue_find_by_supi(supi);
    sess = ue ? smf_sess_find_by_psi(ue, psi) : NULL;
    if (!sess)
        return false;

    if (sess->replacement_create || resumed) {
        /* Another Create arrived for this SUPI/PSI while we were waiting. */
        if (sm)
            smf_sbi_send_sm_context_create_error(stream,
                    OGS_SBI_HTTP_STATUS_CONFLICT, OGS_SBI_APP_ERRNO_NULL,
                    "Overlapping PDU session creation", NULL, NULL);
        else
            smf_sbi_send_pdu_session_create_error(stream,
                    OGS_SBI_HTTP_STATUS_CONFLICT, OGS_SBI_APP_ERRNO_NULL,
                    OGS_5GSM_CAUSE_NETWORK_FAILURE,
                    "Overlapping PDU session creation", NULL, NULL);
        return true;
    }

    if (type != OpenAPI_request_type_INITIAL_REQUEST ||
        (ma_request && (sm ? sm->an_type : pdu->an_type) != sess->an_type) ||
        !OGS_FSM_CHECK(&sess->sm, smf_gsm_state_operational) ||
        !sess->pfcp_node || !sess->upf_n4_seid ||
        !OGS_FSM_CHECK(&sess->pfcp_node->sm, smf_pfcp_state_associated))
        return false;

    create = ogs_event_new(OGS_EVENT_SBI_SERVER);
    /* Move the parsed body. Its headers are valid while the stream lives. */
    create->sbi.message = ogs_memdup(message, sizeof(*message));
    if (!create->sbi.message) {
        ogs_event_free(create);
        ogs_expect(ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_SERVICE_UNAVAILABLE, NULL,
                    "Cannot save PDU session creation", NULL, NULL));
        return true;
    }
    create->sbi.data = OGS_UINT_TO_POINTER(ogs_sbi_id_from_stream(stream));
    sess->replacement_create = create;
    memset(message, 0, sizeof(*message));

    /*
     * Let the session FSM release the old session, as for any other
     * PFCP delete trigger. The operational state moves it to
     * smf_gsm_state_wait_pfcp_deletion(), whose entry sends the Delete.
     *
     * Dispatch synchronously instead of smf_trigger_session_release().
     * A queued event could find the session in another state, which
     * would ignore it and leave the held Create waiting forever.
     */
    release.h.id = SMF_EVT_SESSION_RELEASE;
    release.sess_id = sess->id;
    release.h.sbi.state = OGS_PFCP_DELETE_TRIGGER_SESSION_REPLACEMENT;
    ogs_fsm_dispatch(&sess->sm, &release);

    return true;
}

/*
 * [Issue #5358]
 *
 * Build the 5GSM reject for a UE request that cannot be decoded.
 *
 * Establishment Request: cause #96 "invalid mandatory information"
 * (TS 24.501 7.5.3). The Integrity protection maximum data rate is
 * mandatory. For example, a request of only the 4-octet header has no room
 * for it.
 *
 * Modification Request and Release Request: cause #111 "protocol error,
 * unspecified" (TS 24.501 B.2). They have no mandatory IE after the header,
 * so cause #96 would be wrong.
 *
 * TS 24.501 7.7.1 treats an optional IE with a syntax error as not present.
 * The NAS decoder fails for the whole message instead, and does not tell
 * which IE was wrong. Such a request is therefore rejected here, and an
 * Establishment Request gets cause #96 for an optional IE as well.
 *
 * Returns NULL for other message types, such as PDU Session Release
 * Complete, because TS 24.501 7.5.3 defines no reject for them. Only the
 * AMF is answered in that case.
 */
static ogs_pkbuf_t *build_5gsm_decode_reject(
        smf_sess_t *sess, uint8_t message_type)
{
    ogs_assert(sess);

    switch (message_type) {
    case OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST:
        return gsm_build_pdu_session_establishment_reject(sess,
                OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION);
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST:
        return gsm_build_pdu_session_modification_reject(sess,
                OGS_5GSM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
    case OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST:
        return gsm_build_pdu_session_release_reject(sess,
                OGS_5GSM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
    default:
        ogs_error("[PSI:%d] No 5GSM reject for message type [%d]",
                sess->psi, message_type);
        return NULL;
    }
}

void smf_state_operational(ogs_fsm_t *s, smf_event_t *e)
{
    int rv;
    const char *api_version = NULL;
    int service_name_id = OpenAPI_service_name_NULL;

    ogs_pkbuf_t *recvbuf = NULL;
    smf_sess_t *sess = NULL;
    smf_ue_t *smf_ue = NULL;
    ogs_gtp_node_t *gnode = NULL;

    ogs_gtp_xact_t *gtp_xact = NULL;
    ogs_gtp2_message_t gtp2_message;
    ogs_gtp2_sender_f_teid_t gtp2_sender_f_teid;
    ogs_gtp1_message_t gtp1_message;

    ogs_diam_gx_message_t *gx_message = NULL;
    ogs_diam_gy_message_t *gy_message = NULL;
    ogs_diam_s6b_message_t *s6b_message = NULL;

    ogs_pfcp_node_t *pfcp_node = NULL;
    ogs_pfcp_xact_t *pfcp_xact = NULL;
    ogs_pfcp_message_t *pfcp_message = NULL;

    ogs_sbi_stream_t *stream = NULL;
    ogs_pool_id_t stream_id = OGS_INVALID_POOL_ID;
    ogs_sbi_request_t *sbi_request = NULL;
    int state = 0;
    bool unknown_res_status = false;

    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;
    ogs_sbi_response_t *sbi_response = NULL;
    ogs_sbi_message_t sbi_message;
    ogs_sbi_xact_t *sbi_xact = NULL;
    ogs_pool_id_t sbi_xact_id = OGS_INVALID_POOL_ID;
    ogs_pool_id_t sbi_object_id = OGS_INVALID_POOL_ID;

    ogs_nas_5gs_message_t nas_message;
    ogs_pkbuf_t *pkbuf = NULL;
    ogs_pkbuf_t *n1smbuf = NULL;

    smf_sm_debug(e);

    ogs_assert(s);

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    case SMF_EVT_S5C_MESSAGE:
        ogs_assert(e);
        recvbuf = e->pkbuf;
        ogs_assert(recvbuf);

        gnode = e->gnode;
        ogs_assert(gnode);

        if (ogs_gtp2_parse_msg(&gtp2_message, recvbuf) != OGS_OK) {
            ogs_error("ogs_gtp2_parse_msg() failed");
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_S5C_RX_PARSE_FAILED);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_PARSE_FAILED);
            ogs_pkbuf_free(recvbuf);
            break;
        }
        e->gtp2_message = &gtp2_message;

        ogs_gtp2_sender_f_teid(&gtp2_sender_f_teid, &gtp2_message);

        rv = ogs_gtp_xact_receive(gnode, &gtp2_message.h, &gtp_xact);
        if (rv != OGS_OK) {
            ogs_pkbuf_free(recvbuf);
            break;
        }
        e->gtp_xact_id = gtp_xact ? gtp_xact->id : OGS_INVALID_POOL_ID;

        if (gtp2_message.h.teid_presence && gtp2_message.h.teid != 0)
            sess = smf_sess_find_by_teid(gtp2_message.h.teid);

        if (!sess && gtp_xact->local_teid) /* rx no TEID or TEID=0 */
            /* 3GPP TS 29.274 5.5.2: we receive TEID=0 under some
             * conditions, such as cause "Session context not found". In those
             * cases, we still want to identify the local session which
             * originated the message, so try harder by using the TEID we
             * locally stored in xact when sending the original request: */
            sess = smf_sess_find_by_teid(gtp_xact->local_teid);

        switch(gtp2_message.h.type) {
        case OGS_GTP2_ECHO_REQUEST_TYPE:
            smf_s5c_handle_echo_request(gtp_xact, &gtp2_message.echo_request);
            break;
        case OGS_GTP2_ECHO_RESPONSE_TYPE:
            smf_s5c_handle_echo_response(gtp_xact, &gtp2_message.echo_response);
            break;
        case OGS_GTP2_CREATE_SESSION_REQUEST_TYPE:
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_S5C_RX_CREATESESSIONREQ);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_CREATESESSIONREQ);
            if (gtp2_message.h.teid == 0) {
                ogs_expect(!sess);

                /* Without a node for our Requests, do not add a session. */
                gnode = ogs_gtp2_node_for_request(
                        &smf_self()->sgw_s5c_list, gnode);
                if (!gnode) {
                    ogs_error("ogs_gtp2_node_for_request() failed");
                    ogs_gtp2_send_error_message(
                            gtp_xact, gtp2_sender_f_teid.teid,
                            OGS_GTP2_CREATE_SESSION_RESPONSE_TYPE,
                            OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE);
                    break;
                }

                sess = smf_sess_add_by_gtp2_message(&gtp2_message);
                if (sess)
                    OGS_SETUP_GTP_NODE(sess, gnode);
            }
            if (!sess) {
                ogs_error("No Session");
                ogs_gtp2_send_error_message(gtp_xact,
                        gtp2_sender_f_teid.teid_presence == true ?
                            gtp2_sender_f_teid.teid : 0,
                        OGS_GTP2_CREATE_SESSION_RESPONSE_TYPE,
                        OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND);
                break;
            }

            if (gtp2_sender_f_teid.teid_presence == true)
                sess->sgw_s5c_teid = gtp2_sender_f_teid.teid;

            ogs_debug("    SGW_S5C_TEID[0x%x], Sender F-TEID(%d)[0x%x]",
                    sess->sgw_s5c_teid,
                    gtp2_sender_f_teid.teid_presence, gtp2_sender_f_teid.teid);

            e->sess_id = sess->id;
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_GTP2_DELETE_SESSION_REQUEST_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_S5C_RX_DELETESESSIONREQ);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_DELETESESSIONREQ);
            if (!sess) {
                ogs_error("No Session");
                ogs_gtp2_send_error_message(gtp_xact,
                        gtp2_sender_f_teid.teid_presence == true ?
                            gtp2_sender_f_teid.teid : 0,
                        OGS_GTP2_DELETE_SESSION_RESPONSE_TYPE,
                        OGS_GTP2_CAUSE_CONTEXT_NOT_FOUND);
                break;
            }
            if (gtp2_sender_f_teid.teid_presence == true) {
                if (sess->sgw_s5c_teid != gtp2_sender_f_teid.teid) {
                    ogs_error("Invalid Sender F-TEID [0x%x != 0x%x]",
                        sess->sgw_s5c_teid, gtp2_sender_f_teid.teid);
                    ogs_gtp2_send_error_message(gtp_xact,
                            gtp2_sender_f_teid.teid_presence == true ?
                                gtp2_sender_f_teid.teid : 0,
                            OGS_GTP2_DELETE_SESSION_RESPONSE_TYPE,
                            OGS_GTP2_CAUSE_INVALID_MESSAGE_FORMAT);
                    break;
                }
            }
            e->sess_id = sess->id;
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_GTP2_MODIFY_BEARER_REQUEST_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            smf_s5c_handle_modify_bearer_request(
                sess, gtp_xact, recvbuf,
                &gtp2_message.modify_bearer_request, &gtp2_sender_f_teid);
            break;
        case OGS_GTP2_CREATE_BEARER_RESPONSE_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            if (!sess) {
                ogs_error("No Session");
                rv = ogs_gtp_xact_commit(gtp_xact);
                ogs_expect(rv == OGS_OK);
                break;
            }
            smf_s5c_handle_create_bearer_response(
                sess, gtp_xact, &gtp2_message.create_bearer_response);
            break;
        case OGS_GTP2_UPDATE_BEARER_RESPONSE_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            if (!sess) {
                ogs_error("No Session");
                rv = ogs_gtp_xact_commit(gtp_xact);
                ogs_expect(rv == OGS_OK);
                break;
            }
            smf_s5c_handle_update_bearer_response(
                sess, gtp_xact, &gtp2_message.update_bearer_response);
            break;
        case OGS_GTP2_DELETE_BEARER_RESPONSE_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            if (!sess) {
                ogs_error("No Session");
                rv = ogs_gtp_xact_commit(gtp_xact);
                ogs_expect(rv == OGS_OK);
                break;
            }
            e->sess_id = sess->id;
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_GTP2_BEARER_RESOURCE_COMMAND_TYPE:
            if (!gtp2_message.h.teid_presence) ogs_error("No TEID");
            smf_s5c_handle_bearer_resource_command(
                sess, gtp_xact,
                &gtp2_message.bearer_resource_command, &gtp2_sender_f_teid);
            break;
        default:
            ogs_warn("Not implemented(type:%d)", gtp2_message.h.type);
            break;
        }
        ogs_pkbuf_free(recvbuf);
        break;

    case SMF_EVT_GN_MESSAGE:
        ogs_assert(e);
        recvbuf = e->pkbuf;
        ogs_assert(recvbuf);

        gnode = e->gnode;
        ogs_assert(gnode);

        if (ogs_gtp1_parse_msg(&gtp1_message, recvbuf) != OGS_OK) {
            ogs_error("ogs_gtp2_parse_msg() failed");
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_GN_RX_PARSE_FAILED);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_GN_RX_PARSE_FAILED);
            ogs_pkbuf_free(recvbuf);
            break;
        }
        e->gtp1_message = &gtp1_message;

        if (gtp1_message.h.teid != 0) {
            sess = smf_sess_find_by_teid(gtp1_message.h.teid);
        }

        rv = ogs_gtp1_xact_receive(gnode, &gtp1_message.h, &gtp_xact);
        if (rv != OGS_OK) {
            ogs_pkbuf_free(recvbuf);
            break;
        }
        e->gtp_xact_id = gtp_xact ? gtp_xact->id : OGS_INVALID_POOL_ID;

        switch(gtp1_message.h.type) {
        case OGS_GTP1_ECHO_REQUEST_TYPE:
            smf_gn_handle_echo_request(gtp_xact, &gtp1_message.echo_request);
            break;
        case OGS_GTP1_ECHO_RESPONSE_TYPE:
            smf_gn_handle_echo_response(gtp_xact, &gtp1_message.echo_response);
            break;
        case OGS_GTP1_CREATE_PDP_CONTEXT_REQUEST_TYPE:
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_GN_RX_CREATEPDPCTXREQ);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_GN_RX_CREATEPDPCTXREQ);
            if (gtp1_message.h.teid == 0) {
                ogs_expect(!sess);
                sess = smf_sess_add_by_gtp1_message(&gtp1_message);
                if (sess)
                    OGS_SETUP_GTP_NODE(sess, gnode);
            }
            if (!sess) {
                ogs_gtp1_send_error_message(gtp_xact, 0,
                        OGS_GTP1_CREATE_PDP_CONTEXT_RESPONSE_TYPE,
                        OGS_GTP1_CAUSE_CONTEXT_NOT_FOUND);
                break;
            }
            e->sess_id = sess->id;
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_GTP1_DELETE_PDP_CONTEXT_REQUEST_TYPE:
            smf_metrics_inst_global_inc(SMF_METR_GLOB_CTR_GN_RX_DELETEPDPCTXREQ);
            smf_metrics_inst_gtp_node_inc(gnode, SMF_METR_GTP_NODE_CTR_GN_RX_DELETEPDPCTXREQ);
            if (!sess) {
                ogs_gtp1_send_error_message(gtp_xact, 0,
                        OGS_GTP1_DELETE_PDP_CONTEXT_RESPONSE_TYPE,
                        OGS_GTP1_CAUSE_NON_EXISTENT);
                break;
            }
            e->sess_id = sess->id;
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_GTP1_UPDATE_PDP_CONTEXT_REQUEST_TYPE:
            smf_gn_handle_update_pdp_context_request(
                sess, gtp_xact, &gtp1_message.update_pdp_context_request);
            break;
        case OGS_GTP1_ERROR_INDICATION_TYPE:
            /* TS 29.060 10.1.1.4 dst port shall be the userplane port (2152) */
            ogs_error("Rx unexpected Error Indication in GTPC port");
            break;
        default:
            ogs_warn("Not implemented(type:%d)", gtp1_message.h.type);
            break;
        }
        ogs_pkbuf_free(recvbuf);
        break;

    case SMF_EVT_GX_MESSAGE:
        ogs_assert(e);
        gx_message = e->gx_message;
        ogs_assert(gx_message);

        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("Gx message for removed session [%d]", e->sess_id);
            OGS_SESSION_DATA_FREE(&gx_message->session_data);
            ogs_free(gx_message);
            break;
        }

        switch(gx_message->cmd_code) {
        case OGS_DIAM_GX_CMD_CODE_CREDIT_CONTROL:
            switch(gx_message->cc_request_type) {
            case OGS_DIAM_GX_CC_REQUEST_TYPE_INITIAL_REQUEST:
                ogs_fsm_dispatch(&sess->sm, e);
                break;
            case OGS_DIAM_GX_CC_REQUEST_TYPE_TERMINATION_REQUEST:
                ogs_fsm_dispatch(&sess->sm, e);
                break;
            default:
                ogs_error("Not implemented(%d)", gx_message->cc_request_type);
                break;
            }

            break;
        case OGS_DIAM_GX_CMD_RE_AUTH:
            smf_gx_handle_re_auth_request(sess, gx_message);
            break;
        default:
            ogs_error("Invalid type(%d)", gx_message->cmd_code);
            break;
        }

        OGS_SESSION_DATA_FREE(&gx_message->session_data);
        ogs_free(gx_message);
        break;

    case SMF_EVT_GY_MESSAGE:
        ogs_assert(e);
        gy_message = e->gy_message;
        ogs_assert(gy_message);

        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("Gy message for removed session [%d]", e->sess_id);
            ogs_free(gy_message);
            break;
        }

        switch(gy_message->cmd_code) {
        case OGS_DIAM_GY_CMD_CODE_CREDIT_CONTROL:
             ogs_fsm_dispatch(&sess->sm, e);
            break;
        case OGS_DIAM_GY_CMD_RE_AUTH:
            smf_gy_handle_re_auth_request(sess, gy_message);
            break;
        default:
            ogs_error("Invalid type(%d)", gy_message->cmd_code);
            break;
        }

        ogs_free(gy_message);
        break;

    case SMF_EVT_S6B_MESSAGE:
        ogs_assert(e);
        s6b_message = e->s6b_message;
        ogs_assert(s6b_message);
        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("S6b message for removed session [%d]", e->sess_id);
            ogs_free(s6b_message);
            break;
        }

        switch(s6b_message->cmd_code) {
        case OGS_DIAM_S6B_CMD_AUTHENTICATION_AUTHORIZATION:
        case OGS_DIAM_S6B_CMD_SESSION_TERMINATION:
            ogs_fsm_dispatch(&sess->sm, e);
            break;
        default:
            ogs_error("Invalid type(%d)", s6b_message->cmd_code);
            break;
        }

        ogs_free(s6b_message);
        break;

    case SMF_EVT_N4_MESSAGE:
        ogs_assert(e);
        recvbuf = e->pkbuf;
        ogs_assert(recvbuf);
        pfcp_message = e->pfcp_message;
        ogs_assert(pfcp_message);
        pfcp_node = e->pfcp_node;
        ogs_assert(pfcp_node);
        ogs_assert(OGS_FSM_STATE(&pfcp_node->sm));

        rv = ogs_pfcp_xact_receive(pfcp_node,
                &pfcp_message->h, &pfcp_message->from, &pfcp_xact);
        if (rv != OGS_OK)
            goto n4_message_done;

        /* Complete the outstanding replacement even if the node has since
         * lost its association, or the UPF no longer knows the SEID. */
        if (pfcp_xact->delete_trigger ==
                OGS_PFCP_DELETE_TRIGGER_SESSION_REPLACEMENT) {
            uint8_t cause = 0;
            if (pfcp_message->h.type ==
                    OGS_PFCP_SESSION_DELETION_RESPONSE_TYPE &&
                pfcp_message->pfcp_session_deletion_response.cause.presence)
                cause = pfcp_message->pfcp_session_deletion_response.cause.u8;
            if (cause != OGS_PFCP_CAUSE_REQUEST_ACCEPTED &&
                cause != OGS_PFCP_CAUSE_SESSION_CONTEXT_NOT_FOUND)
                ogs_warn("Unconfirmed PFCP deletion for SMF-SEID[0x%lx] "
                        "type[%d] Cause[%d]", (long)pfcp_xact->local_seid,
                        pfcp_message->h.type, cause);

            sess = smf_sess_find_by_id(OGS_POINTER_TO_UINT(pfcp_xact->data));
            ogs_pfcp_xact_commit(pfcp_xact);
            if (sess)
                smf_sess_finish_replacement(sess);
            goto n4_message_done;
        }

        e->pfcp_xact_id = pfcp_xact ? pfcp_xact->id : OGS_INVALID_POOL_ID;

        e->gtp2_message = NULL;
        if (pfcp_xact->gtpbuf) {
            rv = ogs_gtp2_parse_msg(&gtp2_message, pfcp_xact->gtpbuf);
            e->gtp2_message = &gtp2_message;
        }

        ogs_fsm_dispatch(&pfcp_node->sm, e);
        if (OGS_FSM_CHECK(&pfcp_node->sm, smf_pfcp_state_exception)) {
            ogs_error("PFCP state machine exception");
        }

    n4_message_done:
        ogs_pkbuf_free(recvbuf);
        ogs_pfcp_message_free(pfcp_message);
        break;
    case SMF_EVT_N4_TIMER:
    case SMF_EVT_N4_NO_HEARTBEAT:
        ogs_assert(e);
        if (e->h.timer_id == SMF_TIMER_PFCP_NO_DELETION_RESPONSE &&
            e->release.trigger ==
                OGS_PFCP_DELETE_TRIGGER_SESSION_REPLACEMENT) {
            sess = smf_sess_find_by_id(e->sess_id);
            if (sess)
                smf_sess_finish_replacement(sess);
            break;
        }
        pfcp_node = e->pfcp_node;
        ogs_assert(pfcp_node);
        ogs_assert(OGS_FSM_STATE(&pfcp_node->sm));

        ogs_fsm_dispatch(&pfcp_node->sm, e);
        break;

    case OGS_EVENT_SBI_SERVER:
        stream_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
        ogs_assert(stream_id >= OGS_MIN_POOL_ID &&
                stream_id <= OGS_MAX_POOL_ID);

        stream = ogs_sbi_stream_find_by_id(stream_id);
        if (e->h.sbi.message) {
            sbi_message = *e->h.sbi.message;
            ogs_free(e->h.sbi.message);
            e->h.sbi.message = NULL;
            if (!stream) {
                ogs_sbi_message_free(&sbi_message);
                break;
            }
            rv = OGS_OK;
        } else {
            if (!stream) {
                ogs_error("STREAM has already been removed [%d]", stream_id);
                break;
            }
            sbi_request = e->h.sbi.request;
            ogs_assert(sbi_request);
            rv = ogs_sbi_parse_request(&sbi_message, sbi_request);
        }
        if (rv != OGS_OK) {
            /* 'sbi_message' buffer is released in ogs_sbi_parse_request() */
            ogs_error("cannot parse HTTP sbi_message");
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    NULL, "cannot parse HTTP sbi_message", NULL,
                    NULL));
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message.h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nudm_sdm:
            api_version = OGS_SBI_API_V2;
            break;
        default:
            api_version = OGS_SBI_API_V1;
        }

        ogs_assert(api_version);
        if (strcmp(sbi_message.h.api.version, api_version) != 0) {
            ogs_error("Not supported version [%s]", sbi_message.h.api.version);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    &sbi_message, "Not supported version", NULL, NULL));
            ogs_sbi_message_free(&sbi_message);
            break;
        }

        switch (service_name_id) {
        case OpenAPI_service_name_nnrf_nfm:

            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_STATUS_NOTIFY)
                SWITCH(sbi_message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_nnrf_nfm_handle_nf_status_notify(stream, &sbi_message);
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", sbi_message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_FORBIDDEN, &sbi_message,
                            "Invalid HTTP method", sbi_message.h.method, NULL));
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[0]);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                        "Invalid resource name",
                        sbi_message.h.resource.component[0], NULL));
            END
            break;

        case OpenAPI_service_name_nsmf_pdusession:
            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_SM_CONTEXTS)
                SWITCH(sbi_message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    SWITCH(sbi_message.h.resource.component[2])
                    CASE(OGS_SBI_RESOURCE_NAME_MODIFY)
                    CASE(OGS_SBI_RESOURCE_NAME_RELEASE)
                        if (!sbi_message.h.resource.component[1]) {
                            ogs_error("No smContextRef [%s]",
                                    sbi_message.h.resource.component[1]);
                            smf_sbi_send_sm_context_update_error_log(
                                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                    "No smContextRef",
                                    sbi_message.h.resource.component[1]);
                            break;
                        }

                        sess = smf_sess_find_by_sm_context_ref(
                                sbi_message.h.resource.component[1]);

                        if (!sess) {
                            ogs_warn("Not found [%s]", sbi_message.h.uri);
                            smf_sbi_send_sm_context_update_error_log(
                                    stream, OGS_SBI_HTTP_STATUS_NOT_FOUND,
                                    "Not found", sbi_message.h.uri);
                        } else if (OGS_FSM_CHECK(&sess->sm,
                                smf_gsm_state_wait_5gc_sm_policy_association) ||
                            OGS_FSM_CHECK(&sess->sm,
                                smf_gsm_state_wait_pfcp_establishment)) {
                            /*
                             * Issue #5419
                             *
                             * The AMF gets smContextRef before the PCF and
                             * the UPF answer, so it can send a modify or
                             * release while the session is still being set up.
                             * These states cannot handle the request. Answer
                             * it here, or the AMF waits until it times out.
                             *
                             * Do not add a PDU Session Release Reject. The UE
                             * would release the session locally
                             * (TS 24.501 6.4.3.4) while its setup continues.
                             * Without an answer, the UE sends its release
                             * request again (TS 24.501 6.4.3.5).
                             */
                            ogs_error("[PSI:%d] Session setup in progress [%s]",
                                    sess->psi, sbi_message.h.uri);
                            SWITCH(sbi_message.h.resource.component[2])
                            CASE(OGS_SBI_RESOURCE_NAME_RELEASE)
                                /*
                                 * TS 29.502: the 503 of a release has only
                                 * ProblemDetails. SmContextUpdateError is
                                 * for a modify.
                                 */
                                ogs_assert(true ==
                                    ogs_sbi_server_send_error(stream,
                                        OGS_SBI_HTTP_STATUS_SERVICE_UNAVAILABLE,
                                        &sbi_message,
                                        "Session setup in progress",
                                        sbi_message.h.uri, NULL));
                                break;
                            DEFAULT
                                smf_sbi_send_sm_context_update_error_log(
                                        stream,
                                        OGS_SBI_HTTP_STATUS_SERVICE_UNAVAILABLE,
                                        "Session setup in progress",
                                        sbi_message.h.uri);
                            END

                            /* Already answered. Do not dispatch it below. */
                            sess = NULL;
                        }
                        break;

                    DEFAULT
                        if (defer_session_create(&sbi_message, stream,
                                    e->h.sbi.request == NULL))
                            break;
                        sess = smf_sess_add_by_sm_context(&sbi_message);
                        if (!sess) {
                            ogs_error("smf_sess_add_by_sbi_message() failed");
                            smf_sbi_send_sm_context_create_error(stream,
                                    OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                    OGS_SBI_APP_ERRNO_NULL,
                                    "smf_sess_add_by_sbi_message() failed",
                                    NULL, NULL);
                            break;
                        }

                        smf_metrics_inst_by_slice_add(NULL, NULL,
                                SMF_METR_CTR_SM_PDUSESSIONCREATIONREQ, 1);
                    END
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", sbi_message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "Invalid HTTP method", sbi_message.h.method,
                            NULL));
                    break;
                END

                if (sess) {
                    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
                    ogs_assert(smf_ue);
                    ogs_assert(OGS_FSM_STATE(&sess->sm));

                    e->sess_id = sess->id;
                    e->h.sbi.message = &sbi_message;
                    ogs_fsm_dispatch(&sess->sm, e);
                }
                break;

            CASE(OGS_SBI_RESOURCE_NAME_PDU_SESSIONS)
                SWITCH(sbi_message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    SWITCH(sbi_message.h.resource.component[2])
                    CASE(OGS_SBI_RESOURCE_NAME_MODIFY)
                    CASE(OGS_SBI_RESOURCE_NAME_RELEASE)
                        if (!sbi_message.h.resource.component[1]) {
                            ogs_error("No pduSessionRef [%s]",
                                    sbi_message.h.resource.component[1]);
                            smf_sbi_send_hsmf_update_error(stream,
                                    OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                    OGS_SBI_APP_ERRNO_NULL,
                                    OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION,
                                    "No pduSessionRef",
                                    sbi_message.h.resource.component[1], NULL);
                            break;
                        }

                        sess = smf_sess_find_by_pdu_session_ref(
                                sbi_message.h.resource.component[1]);

                        if (!sess) {
                            ogs_warn("Not found [%s]", sbi_message.h.uri);
                            smf_sbi_send_hsmf_update_error(stream,
                                    OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                    OGS_SBI_APP_ERRNO_NULL,
                                    OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION,
                                    "Not found", sbi_message.h.uri, NULL);
                        }
                        break;

                    DEFAULT
                        if (defer_session_create(&sbi_message, stream,
                                    e->h.sbi.request == NULL))
                            break;
                        sess = smf_sess_add_by_pdu_session(&sbi_message);
                        if (!sess) {
                            ogs_error("smf_sess_add_by_sbi_message() failed");
                            smf_sbi_send_pdu_session_create_error(stream,
                                OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                OGS_SBI_APP_ERRNO_NULL,
                                OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION,
                                "smf_sess_add_by_sbi_message() failed",
                                NULL, NULL);
                            break;
                        }

                        smf_metrics_inst_by_slice_add(NULL, NULL,
                                SMF_METR_CTR_SM_PDUSESSIONCREATIONREQ, 1);
                    END
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", sbi_message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "Invalid HTTP method", sbi_message.h.method,
                            NULL));
                END

                if (sess) {
                    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
                    ogs_assert(smf_ue);
                    ogs_assert(OGS_FSM_STATE(&sess->sm));

                    e->sess_id = sess->id;
                    e->h.sbi.message = &sbi_message;
                    ogs_fsm_dispatch(&sess->sm, e);
                }
                break;

            CASE(OGS_SBI_RESOURCE_NAME_VSMF_PDU_SESSIONS)
                SWITCH(sbi_message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    if (!sbi_message.h.resource.component[1]) {
                        ogs_error("No smContextRef [%s]",
                                sbi_message.h.resource.component[1]);
                        smf_sbi_send_vsmf_update_error(stream,
                                OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                OGS_SBI_APP_ERRNO_NULL,
                                OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION,
                                "No smContextRef",
                                sbi_message.h.resource.component[1], NULL);
                        break;
                    }

                    sess = smf_sess_find_by_sm_context_ref(
                            sbi_message.h.resource.component[1]);

                    if (!sess) {
                        ogs_warn("Not found [%s]", sbi_message.h.uri);
                        smf_sbi_send_vsmf_update_error(stream,
                                OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                OGS_SBI_APP_ERRNO_NULL,
                                OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION,
                                "Not found", sbi_message.h.uri, NULL);
                    }
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", sbi_message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "Invalid HTTP method", sbi_message.h.method,
                            NULL));
                    break;
                END

                if (sess) {
                    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
                    ogs_assert(smf_ue);
                    ogs_assert(OGS_FSM_STATE(&sess->sm));

                    e->sess_id = sess->id;
                    e->h.sbi.message = &sbi_message;
                    ogs_fsm_dispatch(&sess->sm, e);
                }
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[0]);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                        "Invalid resource name",
                        sbi_message.h.resource.component[0], NULL));
            END
            break;

        case OGS_SBI_SERVICE_NAME_ID_NSMF_CALLBACK:
            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_N1_N2_FAILURE_NOTIFY)
                smf_namf_comm_handle_n1_n2_message_transfer_failure_notify(
                        stream, &sbi_message);
                break;
            CASE(OGS_SBI_RESOURCE_NAME_SM_POLICY_NOTIFY)
                if (!sbi_message.h.resource.component[1]) {
                    ogs_error("No smContextRef [%s]",
                            sbi_message.h.resource.component[1]);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "No smContextRef",
                            sbi_message.h.resource.component[1], NULL));
                    break;
                }

                sess = smf_sess_find_by_sm_context_ref(
                        sbi_message.h.resource.component[1]);

                if (!sess) {
                    ogs_warn("Not found [%s]", sbi_message.h.uri);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_NOT_FOUND, &sbi_message,
                            "Not found",
                            sbi_message.h.resource.component[1], NULL));
                    break;
                }

                SWITCH(sbi_message.h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_UPDATE)
#define ENABLE_PCF_INITIATED_SESSION_RELEASE 0
#if !ENABLE_PCF_INITIATED_SESSION_RELEASE
                    smf_npcf_smpolicycontrol_handle_update_notify(
                            sess, stream, &sbi_message);
                    break;
                CASE(OGS_SBI_RESOURCE_NAME_TERMINATE)
#endif
                    smf_npcf_smpolicycontrol_handle_terminate_notify(
                            sess, stream, &sbi_message);
                    break;
                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message.h.resource.component[0]);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "Invalid resource name",
                            sbi_message.h.resource.component[0], NULL));
                END
                break;
            CASE(OGS_SBI_RESOURCE_NAME_SDMSUBSCRIPTION_NOTIFY)
                smf_nsmf_callback_handle_sdm_data_change_notify(
                        stream, &sbi_message);
                break;
            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[0]);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                        "Invalid resource name",
                        sbi_message.h.resource.component[0], NULL));
            END
            break;

        default:
            ogs_error("Invalid API name [%s]", sbi_message.h.service.name);
            ogs_assert(true ==
                ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                    "Invalid API name", sbi_message.h.service.name, NULL));
        }

        /* In lib/sbi/server.c, notify_completed() releases 'request' buffer. */
        ogs_sbi_message_free(&sbi_message);
        break;

    case OGS_EVENT_SBI_CLIENT:
        ogs_assert(e);

        sbi_response = e->h.sbi.response;
        ogs_assert(sbi_response);
        rv = ogs_sbi_parse_response(&sbi_message, sbi_response);
        if (rv != OGS_OK) {
            ogs_error("cannot parse HTTP response");
            ogs_sbi_message_free(&sbi_message);
            ogs_sbi_response_free(sbi_response);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message.h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nudm_sdm:
            api_version = OGS_SBI_API_V2;
            break;
        default:
            api_version = OGS_SBI_API_V1;
        }

        ogs_assert(api_version);
        if (strcmp(sbi_message.h.api.version, api_version) != 0) {
            ogs_error("Not supported version [%s]", sbi_message.h.api.version);
            ogs_sbi_message_free(&sbi_message);
            ogs_sbi_response_free(sbi_response);
            break;
        }

        switch (service_name_id) {
        case OpenAPI_service_name_nnrf_nfm:

            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_INSTANCES)
                nf_instance = e->h.sbi.data;
                ogs_assert(nf_instance);

                /* Dispatch only while the NF instance FSM is active. */
                if (OGS_FSM_STATE(&nf_instance->sm)) {
                    e->h.sbi.message = &sbi_message;
                    ogs_fsm_dispatch(&nf_instance->sm, e);
                } else
                    ogs_warn("NF instance FSM has been finalized");

                break;

            CASE(OGS_SBI_RESOURCE_NAME_SUBSCRIPTIONS)
                ogs_nnrf_nfm_handle_nf_status_subscription_response(
                        &sbi_message, e->h.sbi.data);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nnrf_disc:
            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_INSTANCES)
                sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
                ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                        sbi_xact_id <= OGS_MAX_POOL_ID);

                sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                if (!sbi_xact) {
                    /* CLIENT_WAIT timer could remove SBI transaction
                     * before receiving SBI message */
                    ogs_error("SBI transaction has already been removed [%d]",
                            sbi_xact_id);
                    break;
                }

                SWITCH(sbi_message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_GET)
                    if (sbi_message.res_status == OGS_SBI_HTTP_STATUS_OK)
                        smf_nnrf_handle_nf_discover(sbi_xact, &sbi_message);
                    else
                        ogs_error("HTTP response error [%d]",
                                sbi_message.res_status);
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", sbi_message.h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
        case OpenAPI_service_name_npcf_smpolicycontrol:
        case OpenAPI_service_name_namf_comm:
        case OpenAPI_service_name_nsmf_pdusession:
            sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
            ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                    sbi_xact_id <= OGS_MAX_POOL_ID);

            sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
            if (!sbi_xact) {
                /* CLIENT_WAIT timer could remove SBI transaction
                 * before receiving SBI message */
                ogs_error("SBI transaction has already been removed [%d]",
                        sbi_xact_id);
                break;
            }

            sbi_object_id = sbi_xact->sbi_object_id;
            ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
                    sbi_object_id <= OGS_MAX_POOL_ID);

            /*
             * During UE-initiated PDU Session Release, SBI cleanup requests
             * may be sent without an associated HTTP stream.
             * In this case, e->h.sbi.data still contains the SBI transaction
             * ID, which the session FSM interprets as a stream ID.
             *
             * If the transaction ID coincides with an unrelated HTTP stream
             * ID (e.g., a concurrent SM Context Modification for another
             * PDU session), subsequent cleanup requests may be incorrectly
             * associated with that stream. When the unrelated stream closes,
             * the pending transaction is canceled, leaving the PDU session
             * stuck in smf_gsm_state_5gc_session_will_deregister.
             *
             * Explicitly clear the stream ID when no valid association exists
             * to prevent confusing the transaction ID with a stream ID.
             */
            if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                e->h.sbi.data = OGS_UINT_TO_POINTER(sbi_xact->assoc_stream_id);
            else
                e->h.sbi.data = OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

            e->h.sbi.state = sbi_xact->state;

            sess = smf_sess_find_by_id(sbi_object_id);
            if (!sess) {
                ogs_error("Session [%d] has already been removed", sbi_object_id);
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);
            if (sess->replacement_create) {
                ogs_error("Session is being replaced");
                break;
            }
            smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
            ogs_assert(smf_ue);
            ogs_assert(OGS_FSM_STATE(&sess->sm));

            e->sess_id = sess->id;
            e->h.sbi.message = &sbi_message;

            ogs_fsm_dispatch(&sess->sm, e);
            break;

        case OpenAPI_service_name_nudm_uecm:
            sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
            ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                    sbi_xact_id <= OGS_MAX_POOL_ID);

            sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
            if (!sbi_xact) {
                /* CLIENT_WAIT timer could remove SBI transaction
                 * before receiving SBI message */
                ogs_error("SBI transaction has already been removed [%d]",
                        sbi_xact_id);
                break;
            }

            sbi_object_id = sbi_xact->sbi_object_id;
            ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
                    sbi_object_id <= OGS_MAX_POOL_ID);

            if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                stream = ogs_sbi_stream_find_by_id(sbi_xact->assoc_stream_id);

            state = sbi_xact->state;
            ogs_assert(state);

            sess = smf_sess_find_by_id(sbi_object_id);
            if (!sess) {
                ogs_error("Session [%d] has already been removed", sbi_object_id);
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);
            if (sess->replacement_create) {
                ogs_error("Session is being replaced");
                break;
            }
            smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
            ogs_assert(smf_ue);

            if (state == SMF_UECM_STATE_REGISTERED ||
                state == SMF_UECM_STATE_REGISTERED_HR) {
                /* SMF Registration */
                if (sbi_message.res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message.res_status != OGS_SBI_HTTP_STATUS_CREATED)
                    unknown_res_status = true;
            } else if (state == SMF_UECM_STATE_DEREG_BY_AMF ||
                        state == SMF_UECM_STATE_DEREG_BY_AMF_HR ||
                        state == SMF_UECM_STATE_DEREG_BY_N1N2 ||
                        state == SMF_UECM_STATE_DEREG_BY_N1N2_HR) {
                /* SMF Deregistration */
                if (sbi_message.res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)
                    unknown_res_status = true;
            } else {
                ogs_fatal("Unknown state [%d]", state);
                ogs_assert_if_reached();
            }

            if (unknown_res_status == true) {
                char *strerror = ogs_msprintf(
                    "[%s:%d] HTTP response error [%d] state [%d]",
                    smf_ue->supi, sess->psi, sbi_message.res_status, state);
                ogs_assert(strerror);

                ogs_error("%s", strerror);
                if (stream &&
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                        NULL, strerror, NULL, NULL) == false)
                    ogs_error("[%s:%d] Cannot send 400 for UDM UECM "
                            "response [state:%d]",
                            smf_ue->supi, sess->psi, state);
                ogs_free(strerror);
                break;
            }

            if (state == SMF_UECM_STATE_REGISTERED) {
                if (stream)
                    ogs_assert(true ==
                            ogs_sbi_send_http_status_no_content(stream));
                else
                    ogs_error("Stream has already been removed");

                smf_metrics_inst_by_slice_add(
                        &sess->serving_plmn_id, &sess->s_nssai,
                        SMF_METR_CTR_SM_PDUSESSIONCREATIONSUCC, 1);
            } else if (state == SMF_UECM_STATE_REGISTERED_HR) {
                if (stream) {
                    if (smf_sbi_send_pdu_session_created_data(
                                sess, stream) == false)
                        break;
                } else
                    ogs_error("Stream has already been removed");

                smf_metrics_inst_by_slice_add(
                        &sess->serving_plmn_id, &sess->s_nssai,
                        SMF_METR_CTR_SM_PDUSESSIONCREATIONSUCC, 1);

/*
 * Non-roaming/LBO: start network-triggered PDU Session Modification at step 11
 * after N1N2 transfer (Establishment Accept) and N2/N4 context sync, ensuring
 * the session is active on UE, RAN, and SMF before applying QoS updates.
 *
 * Home-Routed Roaming: trigger PDU Session Modification at step 13
 * immediately after H-SMF’s CreateSMContext response and H-UPF N4 setup
 * to apply QoS updates without waiting for V-SMF or RAN setup.
 */
                smf_qos_flow_binding(sess);

            } else if (state == SMF_UECM_STATE_DEREG_BY_AMF) {
/*
 * Handle deregistration states SMF_UECM_STATE_DEREG_BY_AMF and
 * SMF_UECM_STATE_DEREG_BY_N1N2: context has been removed by AMF or
 * by NAS (N1/N2) procedures, respectively.
 *
 * In 3GPP TS 23.501, two related flows must be coordinated:
 *  - PDU Session Release: Figure 4.3.4.2-1, steps 11 to 15
 *  - PDU Session Establishment: Figure 4.3.2.2.1-1, steps 16a to 16c
 *
 * Normally, step 11 (SMContextStatusNotify) informs the AMF that the SM
 * Context has been released, and SMF would then delete the session state.
 * However, if the AMF triggers a release while a new establishment is still
 * underway (the PFCP Modification and NAS Registration in steps 16a–16c),
 * deleting the context too early causes those procedures to fail.
 *
 * To avoid this race, we defer step 11 until after steps 12–15 complete:
 * subscription termination, policy cleanup, and UDM deregistration. This
 * delay allows both the old (released) context and the new (establishing)
 * context to coexist in SMF, so that PFCP and NAS messages can still find
 * the correct context. Only once all cleanup is done do we invoke the
 * SMContextStatusNotify and remove the session state.
 *
 * This ensures:
 *  - PFCP Modification (step 16a) still locates its context
 *  - NAS Registration (steps 16b–16c) can finish successfully
 *  - The final cleanup (deferred step 11) does not interrupt any in-flight
 *    procedures
 *
 * If you attempt to address this:
 *
 * Legacy flow:
 *   sess = smf_sess_find_by_psi(...);
 *   if (sess) { smf_sess_remove(sess); }
 *   sess = smf_sess_add_by_psi(...);
 *
 *  - Do not use smf_sess_find_by_psi() to remove old contexts here.
 *  - Call only smf_sess_add_by_psi() to add the new session.
 *  - Since PSI duplicates may occur without an explicit release, you must
 *    design a separate cleanup mechanism (e.g., periodic purge, release
 *    tracking, or context deduplication) that safely detects and removes
 *    stale SM Context entries outside of this path.
 */
                /*
                 * SMF Deregistration
                 *
                 * The release is complete at this point. A failure to
                 * answer or notify the AMF is logged, and the session is
                 * still removed so that it does not stay forever.
                 */
                if (stream) {
                    if (ogs_sbi_send_http_status_no_content(stream) == false)
                        ogs_error("[%s:%d] Cannot send 204 for "
                                "the session release",
                                smf_ue->supi, sess->psi);
                } else
                    ogs_error("Stream has already been removed");

                SMF_SESS_CLEAR(sess);
            } else if (state == SMF_UECM_STATE_DEREG_BY_N1N2) {
                if (smf_sbi_send_sm_context_status_notify(sess) == false)
                    ogs_error("[%s:%d] Cannot send SM context status notify",
                            smf_ue->supi, sess->psi);
                SMF_SESS_CLEAR(sess);
            } else if (state == SMF_UECM_STATE_DEREG_BY_AMF_HR) {
    /*
     * Network-requested PDU Session Release(DUPLICATED)
     *
     * 1.  V: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_UL_ONLY|
     *        OGS_PFCP_MODIFY_DEACTIVATE
     * 2.  V: OGS_PFCP_DELETE_TRIGGER_AMF_UPDATE_SM_CONTEXT,
     * 3.  V: OpenAPI_request_indication_NW_REQ_PDU_SES_REL
     * 4.  V: smf_nsmf_pdusession_build_hsmf_update_data
     * 5.  H: smf_nsmf_handle_update_data_in_hsmf
     * 6.  H: OpenAPI_request_indication_NW_REQ_PDU_SES_REL
     * 6.  H: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_AMF_UPDATE_SM_CONTEXT
     * 7.  H: ogs_sbi_send_http_status_no_content
     * 8.  H: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 9.  H: start_session_release(SMF_UECM_STATE_DEREG_BY_AMF_HR);
     * 10. H: OGS_FSM_TRAN(s, smf_gsm_state_5gc_session_will_deregister);
     * 11. H*: SMF_SESS_CLEAR(sess)
     * 12. V: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_AMF_UPDATE_SM_CONTEXT
     * 13. V: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 14. V: ogs_sbi_send_http_status_no_content
     * 15. V: OGS_FSM_TRAN(s, smf_gsm_state_session_will_release);
     *
     * Network-requested PDU Session Release
     *
     * 1.  V: smf_nsmf_handle_release_sm_context
     * 2.  V: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_UL_ONLY|
     *        OGS_PFCP_MODIFY_DEACTIVATE
     * 3.  V: OGS_PFCP_DELETE_TRIGGER_AMF_RELEASE_SM_CONTEXT
     * 4.  V: smf_nsmf_pdusession_build_release_data
     * 5.  H: smf_nsmf_handle_release_data_in_hsmf
     * 6.  H: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_AMF_RELEASE_SM_CONTEXT
     * 7.  H: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 8.  H: ogs_sbi_send_http_status_no_content
     * 9.  H: start_session_release(SMF_UECM_STATE_DEREG_BY_AMF_HR);
     * 10. H: OGS_FSM_TRAN(s, smf_gsm_state_5gc_session_will_deregister);
     * 11. H*: SMF_SESS_CLEAR(sess)
     * 12. V: smf_nsmf_handle_release_data_in_hsmf
     * 13. V: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_AMF_RELEASE_SM_CONTEXT
     * 14. V: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 15. V: ogs_sbi_send_http_status_no_content
     * 16. V: OGS_FSM_TRAN(s, smf_gsm_state_session_will_release);
     */
                SMF_SESS_CLEAR(sess);
            } else if (state == SMF_UECM_STATE_DEREG_BY_N1N2_HR) {
    /*
     * UE-requested PDU Session Release
     *
     * 1.  V: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_UL_ONLY|
     *        OGS_PFCP_MODIFY_DEACTIVATE
     * 2.  V: OGS_PFCP_DELETE_TRIGGER_UE_REQUESTED
     * 3.  V: OpenAPI_request_indication_UE_REQ_PDU_SES_REL
     * 4.  V: smf_nsmf_pdusession_build_hsmf_update_data
     * 5.  H: smf_nsmf_handle_update_data_in_hsmf
     * 6.  H: OpenAPI_request_indication_UE_REQ_PDU_SES_REL
     * 6.  H: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_UE_REQUESTED
     * 7.  H: ogs_sbi_send_http_status_no_content
     * 8.  H: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 9.  H: smf_nsmf_pdusession_build_vsmf_update_data
     * 10. H: OGS_FSM_TRAN(s, smf_gsm_state_wait_5gc_n1_n2_release);
     * 11. V: smf_nsmf_handle_update_data_in_vsmf
     * 12. V: OpenAPI_request_indication_UE_REQ_PDU_SES_REL
     * 13. V: e->h.sbi.state = OGS_PFCP_DELETE_TRIGGER_UE_REQUESTED
     * 14. V: OGS_FSM_TRAN(s, smf_gsm_state_wait_pfcp_deletion)
     * 15. V: ngap_build_pdu_session_resource_release_command_transfer+
     *        gsm_build_pdu_session_release_command
     * 16  V: OGS_FSM_TRAN(&sess->sm, smf_gsm_state_wait_5gc_n1_n2_release)
     * 17. V: ogs_sbi_send_http_status_no_content(stream)
     * 18. V: case OpenAPI_n2_sm_info_type_PDU_RES_REL_RSP:
     *        case OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE:
     * 19. V: ogs_sbi_send_http_status_no_content(n1_n2_released_stream)
     * 20. V: OGS_FSM_TRAN(s, smf_gsm_state_5gc_session_will_deregister);
     * 21. H: case OGS_EVENT_SBI_CLIENT:
     * 22. H: CASE(OGS_SBI_RESOURCE_NAME_VSMF_PDU_SESSIONS)
     * 23. H: start_session_release(SMF_UECM_STATE_DEREG_BY_N1N2_HR);
     * 24. H*: smf_sbi_send_status_notify+SMF_SESS_CLEAR(sess)
     * 25. V: case OGS_EVENT_SBI_SERVER:
     * 26. V: CASE(OGS_SBI_RESOURCE_NAME_VSMF_PDU_SESSIONS)
     * 27. V: ogs_sbi_send_http_status_no_content+
     *        smf_sbi_send_sm_context_status_notify
     * 28. V: OGS_FSM_TRAN(s, smf_gsm_state_session_will_release);
     */
                if (smf_sbi_send_status_notify(sess) == false)
                    ogs_error("[%s:%d] Cannot send status notify to V-SMF",
                            smf_ue->supi, sess->psi);
                SMF_SESS_CLEAR(sess);
            }

            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message.h.service.name);
            ogs_assert_if_reached();
        }

        ogs_sbi_message_free(&sbi_message);
        ogs_sbi_response_free(sbi_response);
        break;

    case OGS_EVENT_SBI_TIMER:
        ogs_assert(e);

        switch(e->h.timer_id) {
        case OGS_TIMER_NF_INSTANCE_REGISTRATION_INTERVAL:
        case OGS_TIMER_NF_INSTANCE_HEARTBEAT_INTERVAL:
        case OGS_TIMER_NF_INSTANCE_NO_HEARTBEAT:
        case OGS_TIMER_NF_INSTANCE_VALIDITY:
            nf_instance = ogs_sbi_nf_instance_find_by_pool_id(
                    OGS_POINTER_TO_UINT(e->h.sbi.data));
            if (!nf_instance) {
                ogs_error("NF Instance has already been removed [%d]",
                        (int)OGS_POINTER_TO_UINT(e->h.sbi.data));
                break;
            }
            ogs_assert(OGS_FSM_STATE(&nf_instance->sm));
            e->h.sbi.data = nf_instance;

            ogs_sbi_self()->nf_instance->load = smf_instance_get_load();

            ogs_fsm_dispatch(&nf_instance->sm, e);
            if (OGS_FSM_CHECK(&nf_instance->sm, ogs_sbi_nf_state_exception))
                ogs_error("[%s:%s] State machine exception [%d]",
                        OpenAPI_nf_type_ToString(nf_instance->nf_type),
                        nf_instance->id, e->h.timer_id);
            break;

        case OGS_TIMER_SUBSCRIPTION_VALIDITY:
            subscription_data = ogs_sbi_subscription_data_find_by_pool_id(
                    OGS_POINTER_TO_UINT(e->h.sbi.data));
            if (!subscription_data) {
                ogs_error("Subscription has already been removed [%d]",
                        (int)OGS_POINTER_TO_UINT(e->h.sbi.data));
                break;
            }

            ogs_error("[%s] Subscription validity expired",
                    subscription_data->id ?
                        subscription_data->id : "Unknown");

            /*
             * Helper strdup-s the fields we need, removes the old
             * subscription so the pool slot is freed, then resubscribes.
             */
            (void)ogs_nnrf_nfm_send_nf_status_subscribe_renew(
                    subscription_data);
            break;

        case OGS_TIMER_SUBSCRIPTION_PATCH:
            subscription_data = ogs_sbi_subscription_data_find_by_pool_id(
                    OGS_POINTER_TO_UINT(e->h.sbi.data));
            if (!subscription_data) {
                ogs_error("Subscription has already been removed [%d]",
                        (int)OGS_POINTER_TO_UINT(e->h.sbi.data));
                break;
            }

            if (ogs_nnrf_nfm_send_nf_status_update(subscription_data) != true)
                ogs_error("[%s] NF status subscription update failed",
                        subscription_data->id ?
                            subscription_data->id : "Unknown");

            ogs_info("[%s] Need to update Subscription",
                    subscription_data->id);
            break;

        case OGS_TIMER_SBI_CLIENT_WAIT:
            /*
             * ogs_pollset_poll() receives the time of the expiration
             * of next timer as an argument. If this timeout is
             * in very near future (1 millisecond), and if there are
             * multiple events that need to be processed by ogs_pollset_poll(),
             * these could take more than 1 millisecond for processing,
             * resulting in the timer already passed the expiration.
             *
             * In case that another NF is under heavy load and responds
             * to an SBI request with some delay of a few seconds,
             * it can happen that ogs_pollset_poll() adds SBI responses
             * to the event list for further processing,
             * then ogs_timer_mgr_expire() is called which will add
             * an additional event for timer expiration. When all events are
             * processed one-by-one, the SBI xact would get deleted twice
             * in a row, resulting in a crash.
             *
             * 1. ogs_pollset_poll()
             *    message was received and put into an event list,
             * 2. ogs_timer_mgr_expire()
             *    add an additional event for timer expiration
             * 3. message event is processed. (free SBI xact)
             * 4. timer expiration event is processed. (double-free SBI xact)
             *
             * To avoid double-free SBI xact,
             * we need to check ogs_sbi_xact_find_by_id()
             */
            sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
            ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                    sbi_xact_id <= OGS_MAX_POOL_ID);

            sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
            if (!sbi_xact) {
                ogs_error("SBI transaction has already been removed [%d]",
                        sbi_xact_id);
                break;
            }

            if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                stream = ogs_sbi_stream_find_by_id(sbi_xact->assoc_stream_id);
            /* Here, we should not use ogs_assert(stream)
             * since 'namf-comm' service has no an associated stream. */

            sbi_object_id = sbi_xact->sbi_object_id;
            ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
                    sbi_object_id <= OGS_MAX_POOL_ID);

            service_name_id = sbi_xact->service_name;

            sess = smf_sess_find_by_id(sbi_object_id);
            if (!sess) {
                ogs_error("Session [%d] has already been removed", sbi_object_id);
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);
            if (sess->replacement_create) {
                ogs_error("Session is being replaced");
                break;
            }
            smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
            ogs_assert(smf_ue);

            ogs_error("[%s:%d] Cannot receive SBI message",
                    smf_ue->supi, sess->psi);
            if (stream) {
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT, NULL,
                        "Cannot receive SBI message", smf_ue->supi, NULL));
            }

            if (service_name_id == OpenAPI_service_name_npcf_smpolicycontrol &&
                !HOME_ROUTED_ROAMING_IN_HSMF(sess) &&
                OGS_FSM_CHECK(&sess->sm,
                    smf_gsm_state_wait_5gc_sm_policy_association)) {
                e->sess_id = sess->id;
                ogs_fsm_dispatch(&sess->sm, e);
                break;
            }

            /*
             * [Issue #4878]
             *
             * The AMF did not answer the N1N2 transfer of the PDU Session
             * Establishment Reject. Nothing is left to do for the reject,
             * so release the session as the answer would have done.
             * Otherwise the session is never released.
             */
            if (service_name_id == OpenAPI_service_name_namf_comm &&
                OGS_FSM_CHECK(&sess->sm, smf_gsm_state_5gc_n1_n2_reject))
                SMF_SESS_CLEAR(sess);
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    ogs_timer_get_name(e->h.timer_id), e->h.timer_id);
        }
        break;

    case SMF_EVT_5GSM_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        if (ogs_nas_5gsm_decode(&nas_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_nas_5gsm_decode() failed [sess_id:%d]", e->sess_id);
            ogs_pkbuf_free(pkbuf);

            stream_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
            if (stream_id >= OGS_MIN_POOL_ID && stream_id <= OGS_MAX_POOL_ID)
                stream = ogs_sbi_stream_find_by_id(stream_id);

            sess = smf_sess_find_by_id(e->sess_id);

            /*
             * [Issue #5358]
             *
             * The AMF is still waiting for the response to its Create or
             * Update SM Context. Answer it with 403 N1_SM_ERROR, which
             * TS 29.502 Table 6.1.7.3-1 defines for an N1 SM protocol
             * error. The AMF forwards the 5GSM reject in the response to
             * the UE.
             *
             * The message type is valid even though decoding failed. The
             * header length was checked before this event was queued, and
             * ogs_nas_5gsm_decode() stores the header before it decodes
             * any IE.
             */
            if (stream && sess)
                n1smbuf = build_5gsm_decode_reject(
                        sess, nas_message.gsm.h.message_type);

            if (e->nas.create_sm_context) {
                if (stream)
                    smf_sbi_send_sm_context_create_error(stream,
                            OGS_SBI_HTTP_STATUS_FORBIDDEN,
                            OGS_SBI_APP_ERRNO_N1_SM_ERRNO,
                            "Invalid N1 SM Content", NULL, n1smbuf);

                /*
                 * Remove the session allocated for this Create. The AMF
                 * received no SM context reference, so it can never
                 * release the session. This is also needed when the stream
                 * has been closed.
                 */
                if (sess && OGS_FSM_CHECK(&sess->sm, smf_gsm_state_initial))
                    SMF_SESS_CLEAR(sess);
            } else if (stream) {
                /*
                 * Keep the existing session in its current state, even when
                 * a Release Request is rejected. In TS 24.501 Figure
                 * 6.1.3.3.1.1, the network stays in PDU SESSION ACTIVE
                 * after PDU SESSION RELEASE REJECT, and after PDU SESSION
                 * MODIFICATION REJECT with a cause other than #43.
                 *
                 * After a Release Reject, the UE releases the session
                 * locally (TS 24.501 6.4.3.4), so only the network still
                 * has it. The AMF releases it with Release SM Context when
                 * the UE reports it as inactive in the PDU session status
                 * IE (TS 24.501 5.5.1.3.4). Do not remove it here. The UPF,
                 * PCF and AMF would keep their part of the session.
                 */
                smf_sbi_send_sm_context_update_error(stream,
                        OGS_SBI_HTTP_STATUS_FORBIDDEN,
                        OGS_SBI_APP_ERRNO_N1_SM_ERRNO,
                        "Invalid N1 SM Content", NULL, n1smbuf, NULL,
                        OpenAPI_n2_sm_info_type_NULL,
                        OpenAPI_up_cnx_state_NULL);
            }
            break;
        }

        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("Session has already been removed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        e->nas.message = &nas_message;
        ogs_fsm_dispatch(&sess->sm, e);

        ogs_pkbuf_free(pkbuf);
        break;

    case SMF_EVT_NGAP_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);
        ogs_assert(e->ngap.type);

        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("Session has already been removed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        ogs_fsm_dispatch(&sess->sm, e);

        ogs_pkbuf_free(pkbuf);
        break;

    case SMF_EVT_SESSION_RELEASE:
        sess = smf_sess_find_by_id(e->sess_id);
        if (!sess) {
            ogs_error("Session has already been removed");
            break;
        }

        ogs_fsm_dispatch(&sess->sm, e);
        break;

    default:
        ogs_error("No handler for event %s", smf_event_get_name(e));
        break;
    }
}
