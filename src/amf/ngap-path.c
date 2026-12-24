/*
 * Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>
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

#include "ogs-sctp.h"

#include "context.h"

#include "ngap-build.h"
#include "ngap-path.h"
#include "nas-security.h"
#include "nas-path.h"
#include "sbi-path.h"

int ngap_open(void)
{
    ogs_socknode_t *node = NULL;

    ogs_list_for_each(&amf_self()->ngap_list, node)
        if (ngap_server(node) == NULL) return OGS_ERROR;

    ogs_list_for_each(&amf_self()->ngap_list6, node)
        if (ngap_server(node) == NULL) return OGS_ERROR;

    return OGS_OK;
}

void ngap_close(void)
{
    /* Remove per-gNB poll registrations as well as the listening sockets. */
    amf_gnb_remove_all();
    ogs_socknode_remove_all(&amf_self()->ngap_list);
    ogs_socknode_remove_all(&amf_self()->ngap_list6);
}

int ngap_send_to_gnb(amf_gnb_t *gnb, ogs_pkbuf_t *pkbuf, uint16_t stream_no)
{
    char buf[OGS_ADDRSTRLEN];

    ogs_assert(pkbuf);
    ogs_assert(gnb);

    ogs_assert(gnb->sctp.sock);
    if (gnb->sctp.sock->fd == INVALID_SOCKET) {
        ogs_error("gNB SCTP socket has already been destroyed");
        ogs_log_hexdump(OGS_LOG_FATAL, pkbuf->data, pkbuf->len);
        ogs_pkbuf_free(pkbuf);
        return OGS_ERROR;
    }

    ogs_debug("    IP[%s] RAN_ID[%d]",
            OGS_ADDR(gnb->sctp.addr, buf), gnb->gnb_id);

    ogs_sctp_ppid_in_pkbuf(pkbuf) = OGS_SCTP_NGAP_PPID;
    ogs_sctp_stream_no_in_pkbuf(pkbuf) = stream_no;

    if (gnb->sctp.type == SOCK_STREAM) {
        ogs_sctp_write_to_buffer(&gnb->sctp, pkbuf);
        return OGS_OK;
    } else {
        return ogs_sctp_senddata(gnb->sctp.sock, pkbuf, gnb->sctp.addr);
    }
}

int ngap_send_to_ran_ue(ran_ue_t *ran_ue, ogs_pkbuf_t *pkbuf)
{
    int rv;
    amf_gnb_t *gnb = NULL;

    ogs_assert(pkbuf);

    if (!ran_ue) {
        ogs_error("NG context has already been removed");
        ogs_pkbuf_free(pkbuf);
        return OGS_NOTFOUND;
    }

    gnb = amf_gnb_find_by_id(ran_ue->gnb_id);
    if (!gnb) {
        ogs_error("[%d] gNB has already been removed", ran_ue->gnb_id);
        ogs_pkbuf_free(pkbuf);
        return OGS_NOTFOUND;
    }

    rv = ngap_send_to_gnb(gnb, pkbuf, ran_ue->gnb_ostream_id);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_delayed_send_to_ran_ue(
        ran_ue_t *ran_ue, ogs_pkbuf_t *pkbuf, ogs_time_t duration)
{
    ogs_assert(ran_ue);
    ogs_assert(pkbuf);
        
    if (duration) {
        amf_event_t *e = NULL;

        e = amf_event_new(AMF_EVENT_NGAP_TIMER);
        ogs_assert(e);
        e->timer = ogs_timer_add(
                ogs_runtime()->timer_mgr, amf_timer_ng_delayed_send, e);
        ogs_assert(e->timer);
        e->pkbuf = pkbuf;
        e->ran_ue_id = ran_ue->id;

        ogs_timer_start(e->timer, duration);

        return OGS_OK;
    } else {
        int rv = ngap_send_to_ran_ue(ran_ue, pkbuf);
        ogs_expect(rv == OGS_OK);

        return rv;
    }
}

int ngap_send_to_nas(ran_ue_t *ran_ue,
        NGAP_ProcedureCode_t procedureCode, NGAP_NAS_PDU_t *nasPdu)
{
    int rv;

    amf_ue_t *amf_ue = NULL;
    int mac_failed = 0;

    ogs_nas_5gs_security_header_t *sh = NULL;
    ogs_nas_security_header_type_t security_header_type;

    ogs_nas_5gmm_header_t *h = NULL;
    ogs_pkbuf_t *nasbuf = NULL;
    amf_event_t *e = NULL;

    ogs_assert(ran_ue);
    ogs_assert(nasPdu);

    /* TS24.501 4.4.4.3, 7.2.1: discard the message, keep the NG context */
    if (nasPdu->size < sizeof(ogs_nas_5gmm_header_t)) {
        ogs_error("NAS PDU too short [%d]", (int)nasPdu->size);
        return OGS_ERROR;
    }

    amf_ue = amf_ue_find_by_id(ran_ue->amf_ue_id);

    /* The Packet Buffer(pkbuf_t) for NAS message MUST make a HEADROOM.
     * When calculating AES_CMAC, we need to use the headroom of the packet. */
    nasbuf = ogs_pkbuf_alloc(NULL, OGS_NAS_HEADROOM+nasPdu->size);
    ogs_assert(nasbuf);
    ogs_pkbuf_reserve(nasbuf, OGS_NAS_HEADROOM);
    ogs_pkbuf_put_data(nasbuf, nasPdu->buf, nasPdu->size);

    sh = (ogs_nas_5gs_security_header_t *)nasbuf->data;
    ogs_assert(sh);

    memset(&security_header_type, 0, sizeof(ogs_nas_security_header_type_t));
    switch(sh->security_header_type) {
    case OGS_NAS_SECURITY_HEADER_PLAIN_NAS_MESSAGE:
        break;
    case OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED:
        security_header_type.integrity_protected = 1;
        break;
    case OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED:
        security_header_type.integrity_protected = 1;
        security_header_type.ciphered = 1;
        break;
    case OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_NEW_SECURITY_CONTEXT:
        security_header_type.integrity_protected = 1;
        security_header_type.new_security_context = 1;
        break;
    case OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHTERD_WITH_NEW_INTEGRITY_CONTEXT:
        security_header_type.integrity_protected = 1;
        security_header_type.ciphered = 1;
        security_header_type.new_security_context = 1;
        break;
    default:
        ogs_error("Not implemented(security header type:0x%x)",
                sh->security_header_type);
        ogs_pkbuf_free(nasbuf);
        return OGS_ERROR;
    }

    /*
     * Skip the 7-octet NAS security header for integrity-protected messages.
     * ogs_pkbuf_pull() returns NULL when the buffer is shorter than the
     * requested length, so a protected NAS-PDU that is too short to even
     * contain its own security header is rejected here instead of being
     * parsed from a buffer that was never advanced.
     */
    if (security_header_type.integrity_protected) {
        if (!ogs_pkbuf_pull(nasbuf, sizeof(ogs_nas_5gs_security_header_t))) {
            ogs_error("NAS PDU too short for security header [%d]",
                    (int)nasPdu->size);
            ogs_pkbuf_free(nasbuf);
            return OGS_ERROR;
        }
    }

    /*
     * Make sure the (post-security-header) NAS message is large enough to
     * hold the 5GMM header that is dereferenced through 'h' below. This
     * also covers ciphered messages: the length is unchanged by decoding.
     */
    if (nasbuf->len < sizeof(ogs_nas_5gmm_header_t)) {
        ogs_error("NAS PDU too short for 5GMM header [%d]", (int)nasbuf->len);
        ogs_pkbuf_free(nasbuf);
        return OGS_ERROR;
    }

    if (amf_ue) {
        rv = nas_5gs_security_decode(amf_ue, security_header_type, nasbuf);

        /* The verdict goes with the message, and not with the UE */
        mac_failed = amf_ue->mac_failed;
        amf_ue->mac_failed = 0;

        if (rv != OGS_OK) {
            ogs_error("nas_5gs_security_decode failed()");
            ogs_pkbuf_free(nasbuf);
            return OGS_ERROR;
        }
    }

    h = (ogs_nas_5gmm_header_t *)nasbuf->data;
    ogs_assert(h);
    if (procedureCode == NGAP_ProcedureCode_id_InitialUEMessage) {
        if (h->extended_protocol_discriminator !=
                OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GMM) {

            ogs_error("Invalid extended_protocol_discriminator [%d]",
                    h->extended_protocol_discriminator);

            /*
             * 3GPP TS 38.413 clause 10.4:
             * Logical error in the NAS PDU carried in INITIAL UE MESSAGE.
             * Reply with ERROR INDICATION; the caller cleans up the
             * (newly-created) ran_ue context.
             */
            ogs_expect(OGS_OK == ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol,
                    NGAP_CauseProtocol_semantic_error));

            ogs_pkbuf_free(nasbuf);

            return OGS_ERROR;
        }

        if (h->message_type != OGS_NAS_5GS_REGISTRATION_REQUEST &&
            h->message_type != OGS_NAS_5GS_SERVICE_REQUEST &&
            h->message_type != OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {

            ogs_error("Invalid 5GMM message type [%d] in InitialUEMessage",
                    h->message_type);

            /*
             * 3GPP TS 38.413 clause 10.4 / TS 24.501:
             * INITIAL UE MESSAGE may carry only REGISTRATION REQUEST,
             * SERVICE REQUEST, or DEREGISTRATION REQUEST (from UE).
             * Any other 5GMM message (e.g. IDENTITY RESPONSE) carried
             * in INITIAL UE MESSAGE is a logical error - the NG-RAN
             * node must use UPLINK NAS TRANSPORT instead. Reply with
             * ERROR INDICATION.
             */
            ogs_expect(OGS_OK == ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol,
                    NGAP_CauseProtocol_message_not_compatible_with_receiver_state));

            ogs_pkbuf_free(nasbuf);

            return OGS_ERROR;
        }
    }

    if (h->extended_protocol_discriminator ==
            OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GMM) {
        e = amf_event_new(AMF_EVENT_5GMM_MESSAGE);
        if (!e) {
            ogs_error("ngap_send_to_nas() failed");
            ogs_pkbuf_free(nasbuf);
            return OGS_ERROR;
        }
        e->ran_ue_id = ran_ue->id;
        e->ngap.code = procedureCode;
        e->nas.type = security_header_type.type;
        e->nas.mac_failed = mac_failed;
        e->pkbuf = nasbuf;
        rv = ogs_queue_push(ogs_runtime()->queue, e);
        if (rv != OGS_OK) {
            ogs_error("ngap_send_to_nas() failed:%d", (int)rv);
            ogs_pkbuf_free(e->pkbuf);
            ogs_event_free(e);
        }
        return rv;
    } else if (h->extended_protocol_discriminator ==
            OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GSM) {
        /*
         * TS 24.501 4.4.4.3, 8.2.10: a 5GSM message travels in an
         * UL NAS TRANSPORT. No state machine takes one on its own, so
         * discard it here instead of queueing a buffer nobody frees.
         */
        ogs_error("5GSM message outside UL NAS TRANSPORT");
        ogs_pkbuf_free(nasbuf);
        return OGS_ERROR;
    } else {
        ogs_error("Unknown NAS Protocol discriminator 0x%02x",
                  h->extended_protocol_discriminator);

        ogs_pkbuf_free(nasbuf);

        return OGS_ERROR;
    }
}

int ngap_send_ng_setup_response(amf_gnb_t *gnb)
{
    int rv;
    ogs_pkbuf_t *ngap_buffer;

    ogs_assert(gnb);

    ogs_debug("NG-Setup response");

    ngap_buffer = ngap_build_ng_setup_response();
    if (!ngap_buffer) {
        ogs_error("ngap_build_ng_setup_response() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngap_buffer, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_amf_configuration_update(amf_gnb_t *gnb)
{
    int rv;
    ogs_pkbuf_t *ngap_buffer;

    ogs_assert(gnb);

    /* TS 38.413 8.7.3.3: honour the Time To Wait received in an
     * AMF CONFIGURATION UPDATE FAILURE from this gNB before
     * reinitiating the procedure towards it. */
    if (gnb->amf_config_update_wait_until &&
            ogs_get_monotonic_time() < gnb->amf_config_update_wait_until) {
        ogs_warn("AMFConfigurationUpdate deferred : "
                "Time To Wait has not expired [GNB_ID:0x%x]", gnb->gnb_id);
        return OGS_ERROR;
    }

    ogs_debug("AMF-Configuration update");

    ngap_buffer = ngap_build_amf_configuration_update();
    ogs_assert(ngap_buffer);

    rv = ngap_send_to_gnb(gnb, ngap_buffer, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

void ngap_send_amf_configuration_update_all(void)
{
    amf_gnb_t *gnb = NULL;
    int count = 0, not_sent = 0;

    ogs_list_for_each(&amf_self()->gnb_list, gnb) {
        if (gnb->setup_complete) {
            if (ngap_send_amf_configuration_update(gnb) == OGS_OK)
                count++;
            else
                not_sent++;
        }
    }

    ogs_info("AMFConfigurationUpdate sent to %d connected gNB(s)", count);
    if (not_sent)
        ogs_info("AMFConfigurationUpdate not sent to %d gNB(s) "
                "(skipped sends are not retried automatically)",
                not_sent);
}

int ngap_send_ng_setup_failure(
        amf_gnb_t *gnb, NGAP_Cause_PR group, long cause,
        NGAP_CriticalityDiagnostics_t *CriticalityDiagnostics)
{
    int rv;
    ogs_pkbuf_t *ngap_buffer;

    ogs_assert(gnb);

    ogs_debug("NG-Setup failure");

    ngap_buffer = ngap_build_ng_setup_failure(
            group, cause, NGAP_TimeToWait_v10s, CriticalityDiagnostics);
    if (!ngap_buffer) {
        ogs_error("ngap_build_ng_setup_failure() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngap_buffer, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_ran_configuration_update_ack(amf_gnb_t *gnb)
{
    int rv;
    ogs_pkbuf_t *ngap_buffer;

    ogs_assert(gnb);

    ogs_debug("RANConfigurationUpdateAcknowledge");

    ngap_buffer = ngap_build_ran_configuration_update_ack();
    if (!ngap_buffer) {
        ogs_error("ngap_build_ran_configuration_update_ack() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngap_buffer, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_ran_configuration_update_failure(
        amf_gnb_t *gnb, NGAP_Cause_PR group, long cause)
{
    int rv;
    ogs_pkbuf_t *ngap_buffer;

    ogs_assert(gnb);

    ogs_debug("RANConfigurationUpdateFailure");

    ngap_buffer = ngap_build_ran_configuration_update_failure(
            group, cause, NGAP_TimeToWait_v10s);
    if (!ngap_buffer) {
        ogs_error("ngap_build_ran_configuration_update_failure() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngap_buffer, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_ran_ue_context_release_command(
    ran_ue_t *ran_ue, NGAP_Cause_PR group, long cause,
    uint8_t action, ogs_time_t duration)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!ran_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    ogs_debug("UEContextReleaseCommand");
    ogs_debug("    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]",
            (long long)ran_ue->ran_ue_ngap_id,
            (long long)ran_ue->amf_ue_ngap_id);

    ogs_assert(action != NGAP_UE_CTX_REL_INVALID_ACTION);
    ran_ue->ue_ctx_rel_action = action;

    ogs_debug("    Group[%d] Cause[%d] Action[%d] Duration[%d]",
            group, (int)cause, action, (int)duration);

    ngapbuf = ngap_build_ue_context_release_command(ran_ue, group, cause);
    if (!ngapbuf) {
        ogs_error("ngap_build_ue_context_release_command() failed");
        return OGS_ERROR;
    }

    rv = ngap_delayed_send_to_ran_ue(ran_ue, ngapbuf, duration);
    ogs_expect(rv == OGS_OK);
    if (rv == OGS_OK)
        ran_ue->ue_ctx_rel_command_sent = true;

    ogs_timer_start(ran_ue->t_ng_holding,
            amf_timer_cfg(AMF_TIMER_NG_HOLDING)->duration);

    return rv;
}

int ngap_send_paging(amf_ue_t *amf_ue)
{
    ogs_pkbuf_t *ngapbuf = NULL;
    amf_gnb_t *gnb = NULL;
    int i, j;
    int rv;

    ogs_debug("NG-Paging");

    if (!amf_ue) {
        ogs_error("UE(amf-ue) context has already been removed");
        return OGS_NOTFOUND;
    }

    ogs_list_for_each(&amf_self()->gnb_list, gnb) {
        for (i = 0; i < gnb->num_of_supported_ta_list; i++) {
            for (j = 0; j < gnb->supported_ta_list[i].num_of_bplmn_list; j++) {
                if (memcmp(&gnb->supported_ta_list[i].bplmn_list[j].plmn_id,
                            &amf_ue->nr_tai.plmn_id, OGS_PLMN_ID_LEN) == 0 &&
                    gnb->supported_ta_list[i].tac.v == amf_ue->nr_tai.tac.v) {

                    if (amf_ue->t3513.pkbuf) {
                        ngapbuf = amf_ue->t3513.pkbuf;
                    } else {
                        ngapbuf = ngap_build_paging(amf_ue);
                        if (!ngapbuf) {
                            ogs_error("ngap_build_paging() failed");
                            return OGS_ERROR;
                        }
                    }

                    amf_ue->t3513.pkbuf = ogs_pkbuf_copy(ngapbuf);
                    if (!amf_ue->t3513.pkbuf) {
                        ogs_error("ogs_pkbuf_copy() failed");
                        ogs_pkbuf_free(ngapbuf);
                        return OGS_ERROR;
                    }

                    amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_MM_PAGING_5G_REQ);

                    rv = ngap_send_to_gnb(gnb, ngapbuf, NGAP_NON_UE_SIGNALLING);
                    if (rv != OGS_OK) {
                        /*
                         * The Paging cannot reach this gNB, e.g. its NG
                         * association is going away.  Keep paging the UE
                         * through the other gNBs of the tracking area;
                         * T3513 still supervises the paging.
                         */
                        ogs_error("ngap_send_to_gnb() failed [GNB_ID:%d]",
                                gnb->gnb_id);
                        break;
                    }
                }
            }
        }
    }

    /* Start T3513 */
    ogs_timer_start(amf_ue->t3513.timer, 
            amf_timer_cfg(AMF_TIMER_T3513)->duration);

    return OGS_OK;
}

int ngap_send_downlink_ran_configuration_transfer(
        amf_gnb_t *target_gnb, NGAP_SONConfigurationTransfer_t *transfer)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(target_gnb);
    ogs_assert(transfer);

    ngapbuf = ngap_build_downlink_ran_configuration_transfer(transfer);
    if (!ngapbuf) {
        ogs_error("ngap_build_downlink_ran_configuration_transfer() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(target_gnb, ngapbuf, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_path_switch_ack(amf_sess_t *sess)
{
    int rv;

    amf_ue_t *amf_ue = NULL;
    ran_ue_t *ran_ue = NULL;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!sess) {
        ogs_error("Session has already been removed");
        return OGS_NOTFOUND;
    }

    amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
    if (!amf_ue) {
        ogs_error("UE(amf-ue) context has already been removed");
        return OGS_NOTFOUND;
    }

    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    if (!ran_ue) {
        ogs_error("[%s] NG context has already been removed", amf_ue->supi);
        return OGS_NOTFOUND;
    }

    ngapbuf = ngap_build_path_switch_ack(amf_ue);
    if (!ngapbuf) {
        ogs_error("ngap_build_path_switch_ack() failed");
        return OGS_ERROR;
    }

    rv = nas_5gs_send_to_gnb(amf_ue, ngapbuf);
    ogs_expect(rv == OGS_OK);

    return rv;
}

/*
 * TS 23.502 4.9.1.2.2 step 7: after the last SMF reply, acknowledge
 * the switch if any session succeeded. Otherwise send Failure.
 */
int ngap_send_path_switch_result(amf_ue_t *amf_ue)
{
    int rv;

    ran_ue_t *ran_ue = NULL;
    amf_sess_t *sess = NULL, *switched = NULL;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(amf_ue);

    ogs_list_for_each(&amf_ue->sess_list, sess) {
        if (sess->transfer.path_switch_request_ack) {
            switched = sess;
            break;
        }
    }

    if (switched) {
        rv = ngap_send_path_switch_ack(switched);
    } else {
        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("[%s] NG context has already been removed",
                    amf_ue->supi);
            rv = OGS_NOTFOUND;
        } else {
            ngapbuf = ngap_build_path_switch_failure_by_sess(amf_ue);
            if (!ngapbuf) {
                ogs_error("ngap_build_path_switch_failure_by_sess() failed");
                rv = OGS_ERROR;
            } else {
                rv = nas_5gs_send_to_gnb(amf_ue, ngapbuf);
                ogs_expect(rv == OGS_OK);
            }
        }
    }

    AMF_UE_CLEAR_N2_TRANSFER(amf_ue, path_switch_request_ack);
    AMF_UE_CLEAR_N2_TRANSFER(amf_ue, path_switch_request_unsuccessful);

    return rv;
}

int ngap_send_path_switch_failure(
        amf_gnb_t *gnb,
        uint64_t ran_ue_ngap_id, uint64_t amf_ue_ngap_id,
        NGAP_PDUSessionResourceToBeSwitchedDLList_t
            *PDUSessionResourceToBeSwitchedDLList,
        NGAP_Cause_PR group, long cause)
{
    int rv;
    uint16_t stream_no;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(gnb);

    if (gnb->max_num_of_ostreams < 2) {
        ogs_error("Cannot send PathSwitchRequestFailure: "
                "gNB has no UE-associated SCTP stream [MAX:%d]",
                gnb->max_num_of_ostreams);
        return OGS_NOTFOUND;
    }

    ngapbuf = ngap_build_path_switch_failure(
            ran_ue_ngap_id, amf_ue_ngap_id,
            PDUSessionResourceToBeSwitchedDLList, group, cause);
    if (!ngapbuf) {
        ogs_error("ngap_build_path_switch_failure() failed");
        return OGS_ERROR;
    }

    /* Select a UE-associated stream on the requesting gNB. */
    if (gnb->ostream_id >= gnb->max_num_of_ostreams)
        gnb->ostream_id = 0;
    stream_no = OGS_NEXT_ID(gnb->ostream_id, 1,
            gnb->max_num_of_ostreams - 1);
    rv = ngap_send_to_gnb(gnb, ngapbuf, stream_no);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_handover_request(amf_ue_t *amf_ue)
{
    int rv;

    ran_ue_t *source_ue = NULL, *target_ue = NULL;
    ogs_pkbuf_t *ngapbuf = NULL;
    NGAP_Cause_t cause;

    if (!amf_ue) {
        ogs_error("UE(amf-ue) context has already been removed");
        return OGS_NOTFOUND;
    }

    source_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    if (!source_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    target_ue = ran_ue_find_by_id(source_ue->target_ue_id);
    if (!target_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    ngapbuf = ngap_build_handover_request(target_ue);
    if (ngapbuf) {
        rv = ngap_send_to_ran_ue(target_ue, ngapbuf);
        if (rv == OGS_OK)
            return OGS_OK;
    } else {
        ogs_error("ngap_build_handover_request() failed");
    }

    /*
     * Preparation failed locally, for example when the transparent
     * container and N2 SM transfers exceed the NGAP encoder buffer.
     * Release the provisional target context and notify the source gNB.
     */
    source_ue_deassociate_target_ue(target_ue);
    ran_ue_remove(target_ue);
    OGS_ASN_CLEAR_DATA(&amf_ue->handover.container);
    amf_ue->ho_rejected++;

    memset(&cause, 0, sizeof(cause));
    cause.present = NGAP_Cause_PR_radioNetwork;
    cause.choice.radioNetwork =
        NGAP_CauseRadioNetwork_ho_failure_in_target_5GC_ngran_node_or_target_system;
    return ngap_send_handover_preparation_failure(source_ue, &cause);
}

int ngap_send_handover_preparation_failure(
        ran_ue_t *source_ue, NGAP_Cause_t *cause)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!source_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    ogs_assert(cause);

    ngapbuf = ngap_build_handover_preparation_failure(source_ue, cause);
    if (!ngapbuf) {
        ogs_error("ngap_build_handover_preparation_failure() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_ran_ue(source_ue, ngapbuf);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_handover_command(amf_ue_t *amf_ue)
{
    int rv;

    ran_ue_t *source_ue = NULL;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!amf_ue) {
        ogs_error("UE(amf-ue) context has already been removed");
        return OGS_NOTFOUND;
    }

    source_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    if (!source_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    ngapbuf = ngap_build_handover_command(source_ue);
    if (!ngapbuf) {
        ogs_error("ngap_build_handover_command() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_ran_ue(source_ue, ngapbuf);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_handover_cancel_ack(ran_ue_t *source_ue)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!source_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    ngapbuf = ngap_build_handover_cancel_ack(source_ue);
    if (!ngapbuf) {
        ogs_error("ngap_build_handover_cancel_ack() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_ran_ue(source_ue, ngapbuf);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_downlink_ran_status_transfer(
        ran_ue_t *target_ue,
        NGAP_RANStatusTransfer_TransparentContainer_t *transfer)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    if (!target_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }
    ogs_assert(transfer);

    ngapbuf = ngap_build_downlink_ran_status_transfer(target_ue, transfer);
    if (!ngapbuf) {
        ogs_error("ngap_build_uplink_ran_status_transfer() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_ran_ue(target_ue, ngapbuf);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_error_indication(
        amf_gnb_t *gnb,
        uint64_t *ran_ue_ngap_id,
        uint64_t *amf_ue_ngap_id,
        NGAP_Cause_PR group, long cause)
{
    return ngap_send_error_indication_with_diagnostics(
            gnb, ran_ue_ngap_id, amf_ue_ngap_id, group, cause, NULL);
}

int ngap_send_error_indication_with_diagnostics(
        amf_gnb_t *gnb,
        uint64_t *ran_ue_ngap_id,
        uint64_t *amf_ue_ngap_id,
        NGAP_Cause_PR group, long cause,
        NGAP_CriticalityDiagnostics_t *CriticalityDiagnostics)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(gnb);

    ngapbuf = ogs_ngap_build_error_indication(
            ran_ue_ngap_id, amf_ue_ngap_id, group, cause,
            CriticalityDiagnostics);
    if (!ngapbuf) {
        ogs_error("ogs_ngap_build_error_indication() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngapbuf, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_error_indication2(
        ran_ue_t *ran_ue, NGAP_Cause_PR group, long cause)
{
    int rv;
    amf_gnb_t *gnb = NULL;

    if (!ran_ue) {
        ogs_error("NG context has already been removed");
        return OGS_NOTFOUND;
    }

    gnb = amf_gnb_find_by_id(ran_ue->gnb_id);
    if (!gnb) {
        ogs_error("[%d] gNB has already been removed", ran_ue->gnb_id);
        return OGS_NOTFOUND;
    }

    rv = ngap_send_error_indication(
        gnb, &ran_ue->ran_ue_ngap_id, &ran_ue->amf_ue_ngap_id,
        group, cause);
    ogs_expect(rv == OGS_OK);

    return rv;
}

int ngap_send_ng_reset_ack(
        amf_gnb_t *gnb,
        NGAP_UE_associatedLogicalNG_connectionList_t *partOfNG_Interface)
{
    int rv;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(gnb);

    ngapbuf = ogs_ngap_build_ng_reset_ack(partOfNG_Interface);
    if (!ngapbuf) {
        ogs_error("ogs_ngap_build_ng_reset_ack() failed");
        return OGS_ERROR;
    }

    rv = ngap_send_to_gnb(gnb, ngapbuf, NGAP_NON_UE_SIGNALLING);
    ogs_expect(rv == OGS_OK);

    return rv;
}

/*
 * [Issue #5337] Check whether a RAN UE context listed by this partial
 * NG Reset still exists, i.e. its release has not finished yet.
 */
static bool ng_reset_has_pending_ran_ue(
        amf_gnb_t *gnb, amf_ng_reset_t *ng_reset)
{
    ran_ue_t *ran_ue = NULL;

    ogs_list_for_each(&gnb->ran_ue_list, ran_ue) {
        if (ran_ue->ng_reset_id == ng_reset->id)
            return true;
    }

    return false;
}

/*
 * [Issue #5337] Send the NG RESET ACKNOWLEDGE of each pending partial
 * NG Reset whose listed RAN UE contexts have all been removed.
 *
 * Call this after a RAN UE context listed by a partial NG Reset is removed
 * (ngap_handle_ng_reset() and the AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL
 * completion in nsmf-handler.c).
 *
 * Pending NG Resets are acknowledged strictly in arrival order, so the scan
 * stops at the first one that is still incomplete. This matters when a
 * later NG Reset lists a RAN UE that an earlier one already listed: the
 * RAN UE keeps the earlier ID, so without the ordering the later NG Reset
 * could be acknowledged while that RAN UE is still being released.
 */
int ngap_send_completed_ng_reset_ack(amf_gnb_t *gnb)
{
    int rv;
    amf_ng_reset_t *ng_reset = NULL, *next_ng_reset = NULL;
    ogs_pkbuf_t *ngapbuf = NULL;

    ogs_assert(gnb);

    ogs_list_for_each_safe(&gnb->ng_reset_list, next_ng_reset, ng_reset) {
        /* Keep arrival order: later NG Resets wait for this one */
        if (ng_reset_has_pending_ran_ue(gnb, ng_reset))
            break;

        /* Take the acknowledgement before removing the entry
         * so that amf_ng_reset_remove() does not free it. */
        ngapbuf = ng_reset->ack;
        ng_reset->ack = NULL;
        amf_ng_reset_remove(gnb, ng_reset);

        ogs_assert(ngapbuf);
        rv = ngap_send_to_gnb(gnb, ngapbuf, NGAP_NON_UE_SIGNALLING);
        if (rv != OGS_OK) {
            ogs_error("ngap_send_to_gnb() failed for NG RESET ACKNOWLEDGE "
                    "[gNB-ID:%llu]", (unsigned long long)gnb->id);
            return rv;
        }
    }

    return OGS_OK;
}
