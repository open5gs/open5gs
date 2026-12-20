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

#include "nsmf-handler.h"
#include "nas-path.h"
#include "ngap-path.h"
#include "sbi-path.h"

#include "gmm-build.h"

int amf_nsmf_pdusession_handle_create_sm_context(
        amf_ue_t *amf_ue, ran_ue_t *ran_ue, amf_sess_t *sess,
        ogs_sbi_message_t *recvmsg)
{
    int rv, r;

    ogs_assert(recvmsg);

    if (!sess) {
        ogs_error("Session has already been removed");
        return OGS_ERROR;
    }

    if (!amf_ue) {
        ogs_error("UE(amf_ue) Context has already been removed");
        return OGS_ERROR;
    }

    if (!ran_ue) {
        ogs_error("[%s] RAN-NG Context has already been removed", amf_ue->supi);
        return OGS_ERROR;
    }

    if (recvmsg->res_status == OGS_SBI_HTTP_STATUS_CREATED) {
        ogs_sbi_message_t message;
        ogs_sbi_header_t header;

        bool rc;
        ogs_sbi_client_t *client = NULL;
        OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
        char *fqdn = NULL;
        uint16_t fqdn_port = 0;
        ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

        if (!recvmsg->http.location) {
            ogs_error("[%d:%d] No http.location", sess->psi, sess->pti);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }

        memset(&header, 0, sizeof(header));
        header.uri = recvmsg->http.location;

        rv = ogs_sbi_parse_header(&message, &header);
        if (rv != OGS_OK) {
            ogs_error("[%d:%d] Cannot parse http.location [%s]",
                    sess->psi, sess->pti, recvmsg->http.location);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }

        if (!message.h.resource.component[1]) {
            ogs_error("[%d:%d] No SmContextRef [%s]",
                    sess->psi, sess->pti, recvmsg->http.location);

            ogs_sbi_header_free(&header);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }

        rc = ogs_sbi_getaddr_from_uri(
                &scheme, &fqdn, &fqdn_port, &addr, &addr6, header.uri);
        if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
            ogs_error("[%s:%d] Invalid URI [%s]",
                    amf_ue->supi, sess->psi, header.uri);

            ogs_sbi_header_free(&header);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }

        client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) {
            ogs_debug("[%s:%d] ogs_sbi_client_add()", amf_ue->supi, sess->psi);
            client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
            if (!client) {
                ogs_error("[%s:%d] ogs_sbi_client_add() failed",
                        amf_ue->supi, sess->psi);

                ogs_sbi_header_free(&header);
                r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                        OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                        AMF_NAS_BACKOFF_TIME);
                if (r != OGS_OK)
                    ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

                ogs_free(fqdn);
                ogs_freeaddrinfo(addr);
                ogs_freeaddrinfo(addr6);

                return OGS_ERROR;
            }
        }
        OGS_SBI_SETUP_CLIENT(&sess->sm_context, client);

        ogs_free(fqdn);
        ogs_freeaddrinfo(addr);
        ogs_freeaddrinfo(addr6);

        STORE_SESSION_CONTEXT(
                sess, header.uri, message.h.resource.component[1]);

        ogs_sbi_header_free(&header);

        if (sess->pdu_session_establishment_accept) {
            /*
             * [1-SERVER] /namf-comm/v1/ue-contexts/{supi}/n1-n2-messages
             * [2-CLIENT] /nsmf-pdusession/v1/sm-contexts
             *
             * If [1-SERVER] arrives before [2-CLIENT],
             * there is no sm-context-ref. The PDU session establishment accept
             * stored in [1-SERVER] is now transmitted to the gNB.
             *
             * Keep the SM context reference if the gNB is gone. The SMF
             * has created the session, and the AMF needs the reference to
             * release it if the UE requests the same PDU session ID again.
             */
            r = ngap_send_to_ran_ue(ran_ue,
                    sess->pdu_session_establishment_accept);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            sess->pdu_session_establishment_accept = NULL;
        }

    } else {
        OpenAPI_sm_context_create_error_t *SmContextCreateError = NULL;
        OpenAPI_ref_to_binary_data_t *n1SmMsg = NULL;
        ogs_pkbuf_t *n1smbuf = NULL;

        SmContextCreateError = recvmsg->SmContextCreateError;
        if (!SmContextCreateError) {
            ogs_error("[%d:%d] No SmContextCreateError", sess->psi, sess->pti);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }
        if (!SmContextCreateError->error) {
            ogs_error("[%d:%d] No Error", sess->psi, sess->pti);
            r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                    AMF_NAS_BACKOFF_TIME);
            if (r != OGS_OK)
                ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

            return OGS_ERROR;
        }

        n1SmMsg = SmContextCreateError->n1_sm_msg;
        if (n1SmMsg && n1SmMsg->content_id) {
            n1smbuf = ogs_sbi_find_part_by_content_id(
                    recvmsg, n1SmMsg->content_id);
            if (n1smbuf) {
                /*
                 * NOTE : The pkbuf created in the SBI message will be removed
                 *        from ogs_sbi_message_free(), so it must be copied.
                 */
                ogs_error("[%d:%d] PDU session establishment reject",
                        sess->psi, sess->pti);

                n1smbuf = ogs_pkbuf_copy(n1smbuf);
                ogs_assert(n1smbuf);
                r = nas_5gs_send_gsm_reject(ran_ue, sess,
                        OGS_NAS_PAYLOAD_CONTAINER_N1_SM_INFORMATION, n1smbuf);
                if (r != OGS_OK)
                    ogs_error("nas_5gs_send_gsm_reject() failed [%d]", r);

                return OGS_ERROR;
            }
        }

        ogs_error("[%d:%d] 5GMM was not forwarded", sess->psi, sess->pti);
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        return OGS_ERROR;
    }

    return OGS_OK;
}

/*
 * [Issue #4741]
 *
 * Does a successful Update SM Context of this kind decide where the user
 * plane is? Only the procedures that carry it do: an activation
 * (amf_sbi_send_activating_session() and the states that report its N2
 * outcome), a deactivation, and a handover actually completing. MODIFIED
 * and the N1-only exchanges say nothing about the DL endpoint.
 */
static bool update_sm_context_supersedes_stale_user_plane(int state)
{
    switch (state) {
    case AMF_UPDATE_SM_CONTEXT_ACTIVATED:
    case AMF_UPDATE_SM_CONTEXT_SETUP_FAIL:
    case AMF_UPDATE_SM_CONTEXT_DEACTIVATED:
    case AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST:
    case AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST:
    case AMF_UPDATE_SM_CONTEXT_PATH_SWITCH_REQUEST:
    case AMF_UPDATE_SM_CONTEXT_HANDOVER_NOTIFY:
    case AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE:
        return true;
    default:
        return false;
    }
}

/*
 * [Issue #5337] Release the RAN UE context listed by a partial NG Reset
 * once every session deactivation requested for it has finished.
 *
 * The SMF answer, an SMF error and an SBI timeout all end here, so that
 * a failed deactivation cannot keep the RAN UE (and therefore every later
 * NG RESET ACKNOWLEDGE of this gNB) waiting forever. The gNB has already
 * reset the NG connection, so it is released locally in every case.
 *
 * The caller must remove the SBI transaction before calling this,
 * otherwise AMF_SESSION_SYNC_DONE() still counts it.
 */
void amf_nsmf_complete_partial_ng_reset(amf_ue_t *amf_ue, ran_ue_t *ran_ue)
{
    int r;
    amf_gnb_t *gnb = NULL;

    ogs_assert(amf_ue);

    /* Other sessions of this UE are still being deactivated */
    if (!AMF_SESSION_SYNC_DONE(amf_ue, AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL))
        return;

    if (ran_ue) {
        gnb = amf_gnb_find_by_id(ran_ue->gnb_id);

        ogs_debug("    SUPI[%s]", amf_ue->supi);
        amf_ue_deassociate_ran_ue(amf_ue, ran_ue);
        ran_ue_remove(ran_ue);

        /*
         * Acknowledge the partial NG Resets whose listed RAN UE contexts
         * are now all removed.
         *
         * ngap_send_completed_ng_reset_ack() alone decides which
         * acknowledgements can be sent. Do not return here while other
         * listed RAN UE contexts remain: the code below must still start
         * the mobile reachable timer for the UE released here.
         */
        if (gnb) {
            r = ngap_send_completed_ng_reset_ack(gnb);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
    } else {
        ogs_warn("[%s] RAN-NG Context has already been removed",
                amf_ue->supi);
    }

    /*
     * [Issue #5337] The SMF answer or the SBI timeout can arrive after
     * the UE has already established a new NG connection. That
     * connection stopped the mobile reachable timer, and it must not be
     * started again while the UE is connected. If the released RAN UE was
     * the current one, amf_ue_deassociate_ran_ue() above has cleared
     * amf_ue->ran_ue_id, so the timer still starts in the normal case.
     */
    if (amf_ue->ran_ue_id != OGS_INVALID_POOL_ID)
        return;

    /*
     * When AMF release the NAS signalling connection,
     * ran_ue context is removed by ran_ue_remove() and
     * amf_ue/ran_ue is de-associated by amf_ue_deassociate().
     *
     * In this case, implicit deregistration is attempted
     * by the mobile reachable timer according to the standard document,
     * and amf_ue will be removed by amf_ue_remove().
     *
     * TS 24.501
     * 5.3.7 Handling of the periodic registration update timer and
     *
     * Start AMF_TIMER_MOBILE_REACHABLE
     * mobile reachable timer
     * The network supervises the periodic registration update procedure
     * of the UE by means of the mobile reachable timer.
     * If the UE is not registered for emergency services,
     * the mobile reachable timer shall be longer than the value of timer
     * T3512. In this case, by default, the mobile reachable timer is
     * 4 minutes greater than the value of timer T3512.
     * The mobile reachable timer shall be reset and started with the
     * value as indicated above, when the AMF releases the NAS signalling
     * connection for the UE.
     *
     * TODO: If the UE is registered for emergency services, the AMF shall
     * set the mobile reachable timer with a value equal to timer T3512.
     */
    ogs_timer_start(amf_ue->mobile_reachable.timer,
            ogs_time_from_sec(amf_self()->time.t3512.value + 240));
}

int amf_nsmf_pdusession_handle_update_sm_context(
        amf_ue_t *amf_ue, ran_ue_t *ran_ue, amf_sess_t *sess,
        int state, ogs_pool_id_t target_ue_id, ogs_sbi_message_t *recvmsg)
{
    int r, rv = OGS_OK;

    ogs_assert(recvmsg);

    if (!sess) {
        ogs_error("Session has already been removed");
        return OGS_ERROR;
    }

    if (!amf_ue) {
        ogs_error("UE(amf_ue) Context has already been removed");
        return OGS_ERROR;
    }

    if (state == AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE) {
        /*
         * Cleanup for an NG context that is already gone. No NAS procedure
         * is waiting on it, and the generic handling below would answer an
         * unexpected or malformed response with an Error Indication
         * towards ran_ue, which here is the NG context the UE is using
         * now, so it must not run.
         */
        if (recvmsg->res_status == OGS_SBI_HTTP_STATUS_NO_CONTENT ||
            recvmsg->res_status == OGS_SBI_HTTP_STATUS_OK) {
            ogs_info("[%s:%d] Stale user plane deactivated",
                    amf_ue->supi, sess->psi);
            return OGS_OK;
        }

        ogs_error("[%s:%d] Stale user plane deactivation failed [%d]",
                amf_ue->supi, sess->psi, recvmsg->res_status);
        return OGS_ERROR;
    }

    if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_FAILURE) {
        /*
         * [Issue #5333]
         *
         * Handover cancel after NGAP HANDOVER FAILURE. The source NG-RAN
         * already has HANDOVER PREPARATION FAILURE and the target is being
         * released, so nothing waits on this answer. The generic handling
         * below would answer an error with an Error Indication towards
         * ran_ue, which is the source NG context the UE is still using.
         *
         * Discovery failure and timeout of this request are handled the
         * same way in nnrf-handler.c.
         */
        if (recvmsg->res_status == OGS_SBI_HTTP_STATUS_NO_CONTENT ||
            recvmsg->res_status == OGS_SBI_HTTP_STATUS_OK) {
            ogs_info("[%s:%d] Handover cancelled after handover failure",
                    amf_ue->supi, sess->psi);
            return OGS_OK;
        }

        ogs_error("[%s:%d] SMF rejected handover cancel after "
                "HANDOVER FAILURE [%d]; SMF may keep resources prepared "
                "for the target", amf_ue->supi, sess->psi,
                recvmsg->res_status);
        return OGS_ERROR;
    }

    if (recvmsg->res_status == OGS_SBI_HTTP_STATUS_NO_CONTENT ||
        recvmsg->res_status == OGS_SBI_HTTP_STATUS_OK) {

        OpenAPI_sm_context_updated_data_t *SmContextUpdatedData = NULL;
        OpenAPI_ref_to_binary_data_t *n1SmMsg = NULL;
        OpenAPI_ref_to_binary_data_t *n2SmInfo = NULL;
        ogs_pkbuf_t *n1smbuf = NULL;
        ogs_pkbuf_t *n2smbuf = NULL;

        SmContextUpdatedData = recvmsg->SmContextUpdatedData;
        if (SmContextUpdatedData) {
            n1SmMsg = SmContextUpdatedData->n1_sm_msg;
            if (n1SmMsg && n1SmMsg->content_id)
                n1smbuf = ogs_sbi_find_part_by_content_id(
                        recvmsg, n1SmMsg->content_id);
            n2SmInfo = SmContextUpdatedData->n2_sm_info;
        }

        if (n2SmInfo) {
            if (n2SmInfo->content_id) {
                n2smbuf = ogs_sbi_find_part_by_content_id(
                        recvmsg, n2SmInfo->content_id);
            }

            switch (SmContextUpdatedData->n2_sm_info_type) {
            case OpenAPI_n2_sm_info_type_PDU_RES_SETUP_REQ:
                if (!n2smbuf) {
                    ogs_error("[%s:%d] No N2 SM Content",
                            amf_ue->supi, sess->psi);
                    nas_5gs_send_gmm_reject(ran_ue, amf_ue,
                            OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED);

                    AMF_SESS_CLEAR(sess);

                    return OGS_ERROR;
                }

                if (state == AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST) {
                    AMF_SESS_STORE_N2_TRANSFER(
                            sess, pdu_session_resource_setup_request,
                            ogs_pkbuf_copy(n2smbuf));

                    if (AMF_SESSION_SYNC_DONE(amf_ue,
                            AMF_RELEASE_SM_CONTEXT_REGISTRATION_ACCEPT) &&
                        AMF_SESSION_SYNC_DONE(amf_ue,
                            AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST)) {
                        if (ran_ue) {
                            if (!PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                rv = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_npcf_am_policy_control,
                                        NULL,
                                        amf_npcf_am_policy_control_build_create,
                                        amf_ue, 0, NULL);
                                if (rv != OGS_OK)
                                    ogs_error("[%s] Cannot create PCF AM policy association [%d]",
                                            amf_ue->supi, rv);
                            } else {
                                CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                                r = nas_5gs_send_registration_accept(amf_ue);
                                if (r != OGS_OK) {
                                    ogs_error("[%s:%d] Cannot send "
                                            "Registration Accept after "
                                            "SM context update",
                                            amf_ue->supi, sess->psi);
                                } else {
                                    AMF_UE_CLEAR_N2_TRANSFER(amf_ue,
                                            pdu_session_resource_setup_request);
                                }
                            }
                        } else {
                            ogs_warn("[%s] RAN-NG Context has already "
                                    "been removed", amf_ue->supi);
                        }
                    }
                } else if (state == AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST) {
                    AMF_SESS_STORE_N2_TRANSFER(
                            sess, pdu_session_resource_setup_request,
                            ogs_pkbuf_copy(n2smbuf));

                    if (AMF_SESSION_SYNC_DONE(amf_ue,
                                AMF_RELEASE_SM_CONTEXT_SERVICE_ACCEPT) &&
                        AMF_SESSION_SYNC_DONE(amf_ue,
                                AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST)) {
                        r = nas_5gs_send_service_accept(amf_ue);
                        if (r != OGS_OK)
                            ogs_error("[%s:%d] Cannot send Service Accept "
                                    "after SM context update",
                                    amf_ue->supi, sess->psi);

                        AMF_UE_CLEAR_N2_TRANSFER(
                                amf_ue, pdu_session_resource_setup_request);
                    }
                } else if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_REQUIRED) {
                    AMF_SESS_STORE_N2_TRANSFER(
                            sess, handover_request, ogs_pkbuf_copy(n2smbuf));

                    if (AMF_SESSION_SYNC_DONE(amf_ue,
                                AMF_UPDATE_SM_CONTEXT_HANDOVER_REQUIRED)) {
                        r = ngap_send_handover_request(amf_ue);
                        ogs_expect(r == OGS_OK);

                        AMF_UE_CLEAR_N2_TRANSFER(amf_ue, handover_request);
                    }
                } else {
    /*
     * [Issue #4408]
     * avoid abort on SMF /modify success response with
     * n2SmInfoType=PDU_RES_SETUP_REQ in an unexpected AMF state.
     *
     * Replace ogs_assert_if_reached() with ogs_error to log the invalid state
     * and keep AMF running; logs error for debugging and improves availability.
     */
                    ogs_error("[%s:%d] Unexpected N2 SM info type [%s] "
                            "for state [%d]",
                            amf_ue->supi, sess->psi,
                            OpenAPI_n2_sm_info_type_ToString(
                                SmContextUpdatedData->n2_sm_info_type),
                            state);
                    return OGS_ERROR;
                }
                break;

            case OpenAPI_n2_sm_info_type_PDU_RES_MOD_REQ:
                if (!n1smbuf) {
                    /* Clang scan-build SA: NULL pointer deference: n1SmMsg=NULL, remove logging of n1SmMsg->content_id. */
                    ogs_error("[%s:%d] No N1 SM Content",
                            amf_ue->supi, sess->psi);
                    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                            AMF_NAS_BACKOFF_TIME);
                    if (r != OGS_OK)
                        ogs_error("nas_5gs_send_back_gsm_message()"
                                " failed [%d]", r);

                    return OGS_ERROR;
                }

                if (!n2smbuf) {
                    ogs_error("[%s:%d] No N2 SM Content",
                            amf_ue->supi, sess->psi);
                    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                            AMF_NAS_BACKOFF_TIME);
                    if (r != OGS_OK)
                        ogs_error("nas_5gs_send_back_gsm_message()"
                                " failed [%d]", r);

                    return OGS_ERROR;
                }

                /*
                 * NOTE : The pkbuf created in the SBI message will be removed
                 *        from ogs_sbi_message_free(), so it must be copied.
                 */
                n1smbuf = ogs_pkbuf_copy(n1smbuf);
                ogs_assert(n1smbuf);

                n2smbuf = ogs_pkbuf_copy(n2smbuf);
                ogs_assert(n2smbuf);

                r = nas_send_pdu_session_modification_command(
                        sess, n1smbuf, n2smbuf);
                if (r != OGS_OK)
                    ogs_error("nas_send_pdu_session_modification_command()"
                            " failed [%d]", r);
                break;


            case OpenAPI_n2_sm_info_type_PDU_RES_REL_CMD:
                if (!n1smbuf) {
                    /* Clang scan-build SA: NULL pointer deference: n1SmMsg=NULL, remove logging of n1SmMsg->content_id. */
                    ogs_error("[%s:%d] No N1 SM Content",
                            amf_ue->supi, sess->psi);
                    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                            AMF_NAS_BACKOFF_TIME);
                    if (r != OGS_OK)
                        ogs_error("nas_5gs_send_back_gsm_message()"
                                " failed [%d]", r);

                    return OGS_ERROR;
                }

                if (!n2smbuf) {
                    ogs_error("[%s:%d] No N2 SM Content",
                            amf_ue->supi, sess->psi);
                    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                            AMF_NAS_BACKOFF_TIME);
                    if (r != OGS_OK)
                        ogs_error("nas_5gs_send_back_gsm_message()"
                                " failed [%d]", r);

                    return OGS_ERROR;
                }

                /*
                 * NOTE : The pkbuf created in the SBI message will be removed
                 *        from ogs_sbi_message_free(), so it must be copied.
                 */
                n1smbuf = ogs_pkbuf_copy(n1smbuf);
                ogs_assert(n1smbuf);

                n2smbuf = ogs_pkbuf_copy(n2smbuf);
                ogs_assert(n2smbuf);

                r = nas_send_pdu_session_release_command(
                        sess, n1smbuf, n2smbuf);
                if (r != OGS_OK)
                    ogs_error("nas_send_pdu_session_release_command()"
                            " failed [%d]", r);
                break;

            case OpenAPI_n2_sm_info_type_PATH_SWITCH_REQ_ACK:
                if (!n2smbuf) {
                    ogs_error("[%s:%d] No N2 SM Content",
                            amf_ue->supi, sess->psi);
                    r = ngap_send_error_indication2(ran_ue,
                            NGAP_Cause_PR_protocol,
                            NGAP_CauseProtocol_semantic_error);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    return OGS_ERROR;
                }

                AMF_SESS_STORE_N2_TRANSFER(
                        sess, path_switch_request_ack,
                        ogs_pkbuf_copy(n2smbuf));

                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {
                    r = ngap_send_path_switch_result(amf_ue);
                    ogs_expect(r == OGS_OK);
                }
                break;

            case OpenAPI_n2_sm_info_type_HANDOVER_CMD:
                if (!n2smbuf) {
                    ogs_error("[%s:%d] No N2 SM Content",
                            amf_ue->supi, sess->psi);
                    r = ngap_send_error_indication2(ran_ue,
                            NGAP_Cause_PR_protocol,
                            NGAP_CauseProtocol_semantic_error);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    return OGS_ERROR;
                }

                AMF_SESS_STORE_N2_TRANSFER(
                        sess, handover_command, ogs_pkbuf_copy(n2smbuf));

                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {
                    r = ngap_send_handover_command(amf_ue);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    AMF_UE_CLEAR_N2_TRANSFER(amf_ue, handover_command);
                }
                break;

            default:
                ogs_error("Not implemented [%d]",
                        SmContextUpdatedData->n2_sm_info_type);
                r = ngap_send_error_indication2(ran_ue,
                        NGAP_Cause_PR_protocol,
                        NGAP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }

        } else {
            if (state == AMF_UPDATE_SM_CONTEXT_ACTIVATED) {
                /*
                 * 1. PDUSessionResourceSetupResponse
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 * 3. PFCP Session Modifcation Request (OuterHeaderCreation)
                 * 4. PFCP Session Modifcation Response
                 */

                /*
                 * 1. InitialContextSetupResponse
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 * 3. PFCP Session Modifcation Request (Apply: FORWARD)
                 * 4. PFCP Session Modifcation Response
                 */
            } else if (state == AMF_UPDATE_SM_CONTEXT_SETUP_FAIL) {
                /*
                 * TS23.502
                 * 4.2.3 Service Request procedures
                 * 4.2.3.2 UE Triggered Service Request
                 *
                 * 15. ...
                 * If a PDU Session is rejected by the serving NG-RAN
                 * with an indication that the PDU Session was rejected
                 * because User Plane Security Enforcement is not supported
                 * in the serving NG-RAN and the User Plane Enforcement Policy
                 * indicates "Required" as described in clause 5.10.3
                 * of TS 23.501 [2], the SMF shall trigger the release
                 * of this PDU Session.
                 *
                 * In all other cases of PDU Session rejection,
                 * the SMF can decide whether to release the PDU Session
                 * or to deactivate the UP connection of this PDU Session.
                 *
                 *
                 * TS29.502
                 *
                 * 5.2.2.3.2
                 * Activation and Deactivation of the User Plane connection
                 * of a PDU session
                 * 5.2.2.3.2.2
                 * Activation of User Plane connectivity of a PDU session
                 *
                 * 3. ...
                 * N2 SM information received from the 5G-AN
                 * (see PDU Session Resource Setup Unsuccessful Transfer IE
                 * in clause 9.3.4.16 of 3GPP TS 38.413 [9]),
                 * including the Cause of the failure, if resources failed
                 * to be established for the PDU session.
                 *
                 * Upon receipt of this request, the SMF shall:
                 * - consider that the activation of the User Plane connection
                 *   has failed and set the upCnxState attribute to DEACTIVATED"
                 *   otherwise.
                 *
                 * 1. PDUSessionResourceSetupResponse(Unsuccessful)
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 * 3. PFCP Session Modifcation Request (Apply:Buff & NOCP)
                 * 4. PFCP Session Modifcation Response
                 * 5. UEContextReleaseCommand
                 * 6. UEContextReleaseComplete
                 */
                ogs_warn("PDUSessionResourceSetupResponse(Unsuccessful)");
                if (ran_ue) {
                    ogs_assert(ran_ue->deactivation.group);

                    r = ngap_send_ran_ue_context_release_command(ran_ue,
                            ran_ue->deactivation.group,
                            ran_ue->deactivation.cause,
                            NGAP_UE_CTX_REL_NG_REMOVE_AND_UNLINK, 0);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                } else {
                    ogs_warn("[%s] RAN-NG Context has already been removed",
                            amf_ue->supi);
                }

            } else if (state == AMF_UPDATE_SM_CONTEXT_MODIFIED) {
                /* A UE-requested release can carry the N1 command alone. */
                if (n1SmMsg) {
                    uint8_t type = nas_5gsm_message_type(n1smbuf, sess->psi);

                    if (!type || SmContextUpdatedData->n2_sm_info_type) {
                        ogs_error("[%s:%d] Invalid N1-only SM context update",
                                amf_ue->supi, sess->psi);
                        return OGS_ERROR;
                    }

                    if (type == OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND) {
                        n1smbuf = ogs_pkbuf_copy(n1smbuf);
                        ogs_assert(n1smbuf);
                        r = nas_send_pdu_session_release_command(
                                sess, n1smbuf, NULL);
                        if (r != OGS_OK)
                            return r;
                    }
                }

            } else if (state == AMF_UPDATE_SM_CONTEXT_DEACTIVATED) {
                /*
                 * 1. UEContextReleaseRequest
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 * 3. PFCP Session Modifcation Request (Apply:Buff & NOCP)
                 * 4. PFCP Session Modifcation Response
                 * 5. UEContextReleaseCommand
                 * 6. UEContextReleaseComplete
                 */

                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {
                    if (ran_ue && ran_ue->ue_ctx_rel_command_sent) {
                        /*
                         * The UE came back on a new NG connection while
                         * the SMF was deactivating, and the release of
                         * this NG context is already under way. Sending
                         * a second UEContextReleaseCommand would also
                         * replace its release action.
                         */
                        ogs_warn("[%s] NG context is already being released "
                                "[RAN_UE_NGAP_ID:%lld AMF_UE_NGAP_ID:%lld]",
                                amf_ue->supi,
                                (long long)ran_ue->ran_ue_ngap_id,
                                (long long)ran_ue->amf_ue_ngap_id);
                    } else if (ran_ue) {
                        ogs_assert(ran_ue->deactivation.group);

                        r = ngap_send_ran_ue_context_release_command(ran_ue,
                                ran_ue->deactivation.group,
                                ran_ue->deactivation.cause,
                                NGAP_UE_CTX_REL_NG_REMOVE_AND_UNLINK, 0);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                    } else {
                        ogs_warn("[%s] RAN-NG Context has already been removed",
                                amf_ue->supi);
                    }
                }

            } else if (state == AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST) {
    /*
     * [Issue #4409]
     * avoid abort on SMF /modify success response missing n2SmInfo
     * during Registration Request activation.
     *
     * Replace ogs_assert_if_reached() with ogs_error to log the invalid state
     * and keep AMF running; logs error for debugging and improves availability.
     */
                ogs_error("[%s:%d] No N2 SM information in registration "
                        "request update", amf_ue->supi, sess->psi);
                return OGS_ERROR;

            } else if (state == AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST) {
    /*
     * [Issue #4409]
     * avoid abort on SMF /modify success response missing n2SmInfo
     * during Service Request activation.
     *
     * Replace ogs_assert_if_reached() with ogs_error to log the invalid state
     * and keep AMF running; logs error for debugging and improves availability.
     */
                ogs_error("[%s:%d] No N2 SM information in service "
                        "request update", amf_ue->supi, sess->psi);
                return OGS_ERROR;

            } else if (state == AMF_UPDATE_SM_CONTEXT_N2_RELEASED) {

                /*
                 * 1. PDUSessionResourceReleaseResponse
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 */
                ogs_info("[%s:%d] Receive Update SM context(N2-RELEASED)",
                        amf_ue->supi, sess->psi);

                sess->n2_released = true;

            } else if (state == AMF_UPDATE_SM_CONTEXT_N1_RELEASED) {
                /*
                 * 1. PDU session release complete
                 *    CLEAR_SM_CONTEXT_REF(sess) in gmm-handler.c
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 */

                ogs_info("[%s:%d] Receive Update SM context(N1-RELEASED)",
                        amf_ue->supi, sess->psi);

                sess->n1_released = true;

            } else if (state ==
                    AMF_UPDATE_SM_CONTEXT_DUPLICATED_PDU_SESSION_ID) {
                /*
                 * 1. PDU session establishment request
                 *    (Duplicated PDU Session ID)
                 * 2. /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
                 * 3. POST /nsmf-pdusession/v1/sm-contexts
                 */

                ogs_warn("[%s:%d] Receive Update SM context"
                        "(DUPLICATED_PDU_SESSION_ID)", amf_ue->supi, sess->psi);

            /*
             * Issue #3710
             *
             * A duplicate PDU Session Establishment is received.
             * The system intends to update the SM context via the SBI.
             *
             * The process is as follows:
             * 1. Log a warning including the SUPI (subscriber ID) and psi.
             * 2. Call amf_sess_sbi_discover_and_send() with a pointer
             *    to amf_nsmf_pdusession_build_create_sm_context().
             * 3. This function (amf_nsmf_pdusession_build_create_sm_context)
             *    will eventually build the SBI request header and call
             *    ogs_sbi_server_uri(), which internally calls ogs_uridup().
             * 4. If the SUPI (used as header.resource.component[0]) is NULL,
             *    ogs_uridup asserts on the NULL value and causes a crash.
             *
             * To prevent this, we check for a NULL SUPI before calling the
             * update function.
             */
                if (!amf_ue->supi) {
                    ogs_warn("SUPI is NULL. Skipping update SM context for "
                            "duplicated PDU Session (psi: %d)", sess->psi);
                } else if (ran_ue) {
                    rv = amf_sess_sbi_discover_and_send(
                            OpenAPI_service_name_nsmf_pdusession, NULL,
                            amf_nsmf_pdusession_build_create_sm_context,
                            ran_ue, sess, AMF_CREATE_SM_CONTEXT_NO_STATE, NULL);
                    if (rv != OGS_OK) {
                        ogs_error("[%s:%d] Cannot send Create SM Context "
                                "after duplicate PSI release [%d]",
                                amf_ue->supi, sess->psi, rv);
                        /* Return the pending N1 SM, then finish processing
                         * the previous SM context's release below. */
                        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                                OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                                AMF_NAS_BACKOFF_TIME);
                        if (r != OGS_OK)
                            ogs_error("[%s:%d] Cannot return N1 SM after "
                                    "duplicate PSI release [%d]",
                                    amf_ue->supi, sess->psi, r);
                    }
                } else {
                    ogs_warn("[%s] RAN-NG Context has already been removed",
                            amf_ue->supi);
                }

            } else if (state == AMF_UPDATE_SM_CONTEXT_PATH_SWITCH_REQUEST) {

                /* Not reached here */
                ogs_assert_if_reached();

            } else if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_REQUIRED) {

                /* Not reached here */
                ogs_assert_if_reached();

            } else if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_REQ_ACK) {

                /* Not reached here */
                ogs_assert_if_reached();

            } else if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_CANCEL) {

                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {
                    ran_ue_t *target_ue = NULL;

                    if (target_ue_id >= OGS_MIN_POOL_ID &&
                            target_ue_id <= OGS_MAX_POOL_ID)
                        target_ue = ran_ue_find_by_id(target_ue_id);

                    if (target_ue) {
                        r = ngap_send_ran_ue_context_release_command(
                                target_ue,
                                NGAP_Cause_PR_radioNetwork,
                                NGAP_CauseRadioNetwork_handover_cancelled,
                                NGAP_UE_CTX_REL_NG_HANDOVER_CANCEL, 0);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                    } else {
                        ogs_warn("[%s] Target RAN-NG Context has already "
                                "been removed", amf_ue->supi);
                    }
                }

            } else if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_NOTIFY) {

                /* Nothing to do */

            } else if (state == AMF_REMOVE_S1_CONTEXT_BY_LO_CONNREFUSED) {
                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {

                    if (ran_ue) {
                        ogs_debug("    SUPI[%s]", amf_ue->supi);
                        amf_ue_deassociate_ran_ue(amf_ue, ran_ue);
                        ran_ue_remove(ran_ue);
                    } else {
                        ogs_warn("[%s] RAN-NG Context has already been removed",
                                amf_ue->supi);
                    }

        /*
         * When AMF release the NAS signalling connection,
         * ran_ue context is removed by ran_ue_remove() and
         * amf_ue/ran_ue is de-associated by amf_ue_deassociate().
         *
         * In this case, implicit deregistration is attempted
         * by the mobile reachable timer according to the standard document,
         * and amf_ue will be removed by amf_ue_remove().
         *
         * TS 24.501
         * 5.3.7 Handling of the periodic registration update timer and
         *
         * Start AMF_TIMER_MOBILE_REACHABLE
         * mobile reachable timer
         * The network supervises the periodic registration update procedure
         * of the UE by means of the mobile reachable timer.
         * If the UE is not registered for emergency services,
         * the mobile reachable timer shall be longer than the value of timer
         * T3512. In this case, by default, the mobile reachable timer is
         * 4 minutes greater than the value of timer T3512.
         * The mobile reachable timer shall be reset and started with the
         * value as indicated above, when the AMF releases the NAS signalling
         * connection for the UE.
         *
         * TODO: If the UE is registered for emergency services, the AMF shall
         * set the mobile reachable timer with a value equal to timer T3512.
         */
                    ogs_timer_start(amf_ue->mobile_reachable.timer,
                            ogs_time_from_sec(
                                amf_self()->time.t3512.value + 240));
                }

            } else if (state == AMF_REMOVE_N2_CONTEXT_BY_ERROR_INDICATION) {
                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {

                    if (ran_ue) {
                        ogs_debug("    SUPI[%s]", amf_ue->supi);
                        amf_ue_deassociate_ran_ue(amf_ue, ran_ue);
                        ran_ue_remove(ran_ue);
                    } else {
                        ogs_warn("[%s] RAN-NG Context has already been removed",
                                amf_ue->supi);
                    }

                    ogs_timer_start(amf_ue->mobile_reachable.timer,
                            ogs_time_from_sec(
                                amf_self()->time.t3512.value + 240));
                }
                
            } else if (state == AMF_REMOVE_S1_CONTEXT_BY_RESET_ALL) {
                if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {

                    if (ran_ue) {
                        amf_gnb_t *gnb = NULL;

                        gnb = amf_gnb_find_by_id(ran_ue->gnb_id);

                        ogs_debug("    SUPI[%s]", amf_ue->supi);
                        amf_ue_deassociate_ran_ue(amf_ue, ran_ue);
                        ran_ue_remove(ran_ue);

                        if (gnb && ogs_list_count(&gnb->ran_ue_list) == 0) {
                            r = ngap_send_ng_reset_ack(gnb, NULL);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                        }

                    } else {
                        ogs_warn("[%s] RAN-NG Context has already been removed",
                                amf_ue->supi);
                    }

        /*
         * When AMF release the NAS signalling connection,
         * ran_ue context is removed by ran_ue_remove() and
         * amf_ue/ran_ue is de-associated by amf_ue_deassociate().
         *
         * In this case, implicit deregistration is attempted
         * by the mobile reachable timer according to the standard document,
         * and amf_ue will be removed by amf_ue_remove().
         *
         * TS 24.501
         * 5.3.7 Handling of the periodic registration update timer and
         *
         * Start AMF_TIMER_MOBILE_REACHABLE
         * mobile reachable timer
         * The network supervises the periodic registration update procedure
         * of the UE by means of the mobile reachable timer.
         * If the UE is not registered for emergency services,
         * the mobile reachable timer shall be longer than the value of timer
         * T3512. In this case, by default, the mobile reachable timer is
         * 4 minutes greater than the value of timer T3512.
         * The mobile reachable timer shall be reset and started with the
         * value as indicated above, when the AMF releases the NAS signalling
         * connection for the UE.
         *
         * TODO: If the UE is registered for emergency services, the AMF shall
         * set the mobile reachable timer with a value equal to timer T3512.
         */
                    ogs_timer_start(amf_ue->mobile_reachable.timer,
                            ogs_time_from_sec(
                                amf_self()->time.t3512.value + 240));
                }

            } else if (state == AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL) {
                amf_nsmf_complete_partial_ng_reset(amf_ue, ran_ue);

                /*
                 * [Issue #5337] The completion above may have removed
                 * 'ran_ue', and the code after this state branch still
                 * reads it (e.g. the Issue #4741 stale user plane check).
                 * Clear it so that those checks see "no RAN UE".
                 */
                ran_ue = NULL;
            } else {
                ogs_error("Invalid STATE[%d]", state);
                ogs_assert_if_reached();
            }

            /*
             * If resource-status has already been updated by
             *   notify(/namf-callback/v1/{supi}/sm-context-status/{psi})
             * Remove 'amf_sess_t' context to call
             *   amf_nsmf_pdusession_handle_release_sm_context().
             */
            ogs_info("[%s:%d:%d][%d:%d:%s] "
                    "/nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify",
                    amf_ue->supi, sess->psi, state,
                    sess->n1_released, sess->n2_released,
                    OpenAPI_resource_status_ToString(sess->resource_status));

            if (sess->n1_released == true &&
                sess->n2_released == true &&
                sess->resource_status == OpenAPI_resource_status_RELEASED) {
                return amf_nsmf_pdusession_handle_release_sm_context(
                        amf_ue, ran_ue, sess, AMF_RELEASE_SM_CONTEXT_NO_STATE);
            }
        }

        /*
         * [Issue #4741]
         *
         * The SMF has accepted a procedure that itself moves the user
         * plane, issued on a DIFFERENT NG context, so its view has moved
         * past the one a held context left behind and the note is spent.
         *
         * Every condition carries weight, including where this sits. It
         * comes after all of the processing above so that the returns on
         * missing or malformed N1/N2 content keep the note: an HTTP
         * success alone is not the procedure succeeding. An answer for
         * the noted context itself proves nothing - it is the user plane
         * that is going stale, and a late ACTIVATED for it must not
         * silently cancel the cleanup. An answer to a procedure that
         * does not carry the user plane - MODIFIED, an N1-only exchange -
         * proves nothing either way. And dispatching is deliberately not
         * enough: OGS_OK from amf_sess_sbi_discover_and_send() means the
         * transaction started, not that the SMF took it, so a request
         * that never arrives leaves the note for the removal of the held
         * context to act on.
         */
        if (sess->stale_ran_ue_id != OGS_INVALID_POOL_ID &&
            (!ran_ue || sess->stale_ran_ue_id != ran_ue->id) &&
            update_sm_context_supersedes_stale_user_plane(state)) {
            ogs_debug("[%s:%d] Stale user plane superseded by the SMF "
                    "[state:%d]", amf_ue->supi, sess->psi, state);
            sess->stale_ran_ue_id = OGS_INVALID_POOL_ID;
        }
    } else {
        OpenAPI_sm_context_update_error_t *SmContextUpdateError = NULL;
        OpenAPI_ext_problem_details_t *ProblemDetails = NULL;
        OpenAPI_ref_to_binary_data_t *n1SmMsg = NULL;
        ogs_pkbuf_t *n1smbuf = NULL;

#if 0 /* Is it needed? */
        OpenAPI_ref_to_binary_data_t *n2SmInfo = NULL;
        ogs_pkbuf_t *n2smbuf = NULL;
#endif

        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        if (!amf_ue) {
            ogs_error("[%d:%d] UE context has already been removed [%d]",
                    sess->psi, sess->pti, recvmsg->res_status);
            r = ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return OGS_ERROR;
        }

        if (state == AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL) {
            /*
             * [Issue #5337] The SMF rejected the deactivation for a partial
             * NG Reset. The gNB has already reset this NG connection, so
             * release it locally anyway. The SMF state is unconfirmed.
             */
            ogs_error("[%s:%d] Partial NG Reset deactivation failed [%d]",
                    amf_ue->supi, sess->psi, recvmsg->res_status);
            amf_nsmf_complete_partial_ng_reset(amf_ue, ran_ue);
            return OGS_ERROR;
        }

        SmContextUpdateError = recvmsg->SmContextUpdateError;
        ProblemDetails = SmContextUpdateError ? SmContextUpdateError->error : NULL;
        if (state == AMF_UPDATE_SM_CONTEXT_PATH_SWITCH_REQUEST) {
            /*
             * TS 29.502 5.2.2.3.3: preserve the failure cause from the SMF.
             * An error without N2 SM information (e.g. an unknown SM context)
             * still needs an Unsuccessful Transfer for the released list.
             */
            OpenAPI_ref_to_binary_data_t *n2SmInfo =
                SmContextUpdateError ? SmContextUpdateError->n2_sm_info : NULL;
            ogs_pkbuf_t *n2smbuf = NULL;

            ogs_error("[%s:%d] Path switch failed [%d:%s]",
                    amf_ue->supi, sess->psi, recvmsg->res_status,
                    ProblemDetails && ProblemDetails->cause ?
                        ProblemDetails->cause : "Unknown");

            if (SmContextUpdateError && SmContextUpdateError->n2_sm_info_type ==
                    OpenAPI_n2_sm_info_type_PATH_SWITCH_REQ_FAIL &&
                n2SmInfo && n2SmInfo->content_id)
                n2smbuf = ogs_sbi_find_part_by_content_id(
                        recvmsg, n2SmInfo->content_id);
            if (n2smbuf) {
                /* The SBI message may be freed before the last SMF reply. */
                n2smbuf = ogs_pkbuf_copy(n2smbuf);
            } else {
                ogs_warn("[%s:%d] No Path Switch Request Unsuccessful "
                        "Transfer", amf_ue->supi, sess->psi);
                n2smbuf =
                    ngap_build_path_switch_request_unsuccessful_transfer(
                        NGAP_Cause_PR_misc, NGAP_CauseMisc_unspecified);
            }
            if (n2smbuf) {
                AMF_SESS_STORE_N2_TRANSFER(
                        sess, path_switch_request_unsuccessful, n2smbuf);
            } else {
                ogs_error("[%s:%d] No Path Switch Request Unsuccessful "
                        "Transfer built - left out of the answer",
                        amf_ue->supi, sess->psi);
            }

            if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {
                r = ngap_send_path_switch_result(amf_ue);
                ogs_expect(r == OGS_OK);
            }

            return OGS_ERROR;
        }

        if (!SmContextUpdateError) {
            ogs_error("[%d:%d] No SmContextUpdateError [%d]",
                    sess->psi, sess->pti, recvmsg->res_status);
            r = ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            return OGS_ERROR;
        }

        if (!ProblemDetails) {
            ogs_error("[%d:%d] No ProblemDetails [%d]",
                    sess->psi, sess->pti, recvmsg->res_status);
            r = ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            return OGS_ERROR;
        }

        if (state == AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST) {
            /*
             * In a situation where the UPF is changed through High Availability
             * it is implemented to send the Service-Accept to the UE
             * even if reactivation for user-resource fails.
             *
             * This is because it cannot be predicted whether a UE will
             * retransmit or leave it as it is, depending on the manufacturer,
             * in case of including reactivation error IE
             * such as Insufficient Resource.
             *
             * TS24.501
             * 5.6 5GMM connection management procedures
             * 5.6.1 Service request procedure
             * 5.6.1.4 Service request procedure accepted by the network
             * 5.6.1.4.1 UE is not using 5GS services
             *           with control plane CIoT 5GS optimization
             *
             * NOTE 1: It is up to UE implementation when to re-send a request
             * for user-plane re-establishment for the associated PDU session
             * after receiving a PDU session reactivation result error cause IE
             * with a 5GMM cause set to #92 "insufficient user-plane resources
             * for the PDU session".
             */
            ogs_error("Service-Request: ACTIVATING FAILED [%d:%s:%s]",
                    recvmsg->res_status,
                    OpenAPI_up_cnx_state_ToString(
                        SmContextUpdateError->up_cnx_state),
                    ProblemDetails->cause ?  ProblemDetails->cause : "Unknown");

            if (AMF_SESSION_SYNC_DONE(amf_ue,
                        AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST)) {
                r = nas_5gs_send_service_accept(amf_ue);
                if (r != OGS_OK)
                    ogs_error("[%s:%d] Cannot send Service Accept "
                            "after SM context update failure",
                            amf_ue->supi, sess->psi);

                /* Reactivation may have succeeded for other sessions. */
                AMF_UE_CLEAR_N2_TRANSFER(
                        amf_ue, pdu_session_resource_setup_request);
            }

            return OGS_OK;
        }

        n1SmMsg = SmContextUpdateError->n1_sm_msg;
        if (n1SmMsg && n1SmMsg->content_id) {
            n1smbuf = ogs_sbi_find_part_by_content_id(
                    recvmsg, n1SmMsg->content_id);
            if (n1smbuf) {
                /*
                 * NOTE : The pkbuf created in the SBI message will be removed
                 *        from ogs_sbi_message_free(), so it must be copied.
                 */
                ogs_error("[%d:%d] PDU session establishment reject [state:%d]",
                        sess->psi, sess->pti, state);

                n1smbuf = ogs_pkbuf_copy(n1smbuf);
                ogs_assert(n1smbuf);
                r = nas_5gs_send_gsm_reject(ran_ue, sess,
                        OGS_NAS_PAYLOAD_CONTAINER_N1_SM_INFORMATION, n1smbuf);
                if (r != OGS_OK)
                    ogs_error("nas_5gs_send_gsm_reject() failed [%d]", r);

                return OGS_ERROR;
            }
        }

#if 0 /* Is it needed? */
        n2SmInfo = SmContextUpdateError->n2_sm_info;
        if (!n2SmInfo || !n2SmInfo->content_id) {
            ogs_error("[%d:%d] No N2 SM Message", sess->psi, sess->pti);
            r = ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            return OGS_ERROR;
        }

        n2smbuf = ogs_sbi_find_part_by_content_id(
                recvmsg, n2SmInfo->content_id);
        if (!n2smbuf) {
            ogs_error("[%d:%d] No N2 SM Content [%s]",
                    sess->psi, sess->pti, n2SmInfo->content_id);
            r = ngap_send_error_indication2(ran_ue,
                    NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            return OGS_ERROR;
        }
#endif

        ogs_error("[%d:%d] Error Indication [state:%d]",
                sess->psi, sess->pti, state);

        r = ngap_send_error_indication2(ran_ue,
                NGAP_Cause_PR_protocol, NGAP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);

        return OGS_ERROR;
    }

    return rv;
}

int amf_nsmf_pdusession_handle_release_sm_context(
        amf_ue_t *amf_ue, ran_ue_t *ran_ue, amf_sess_t *sess, int state)
{
    int r;

    if (!sess) {
        ogs_error("Session has already been removed");
        return OGS_ERROR;
    }

    if (!amf_ue) {
        ogs_error("UE(amf_ue) Context has already been removed");
        return OGS_ERROR;
    }

    if (state == AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION) {
        bool continue_registration =
            amf_ue->registration_session_release_pending &&
            amf_ue->nas.message_type == OGS_NAS_5GS_REGISTRATION_REQUEST &&
            OGS_FSM_CHECK(&amf_ue->sm, gmm_state_initial_context_setup);

        AMF_SESS_CLEAR(sess);
        if (!continue_registration) {
            ogs_error("[%s] Ignore stale registration session release result",
                    amf_ue->supi);
            return OGS_OK;
        }

        if (!ran_ue || !RAN_UE_IS_SERVING(amf_ue, ran_ue)) {
            amf_sbi_cancel_registration_session_release(amf_ue);
            ogs_error("[%s] No serving NG context after registration session "
                    "release", amf_ue->supi);
            return OGS_OK;
        }

        if (AMF_SESSION_SYNC_DONE(amf_ue,
                    AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION)) {
            amf_ue->registration_session_release_pending = false;
            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_nudm_uecm, NULL,
                    amf_nudm_uecm_build_registration, amf_ue, 0, NULL);
            if (r != OGS_OK)
                ogs_error("[%s] Cannot send UDM registration [%d]",
                        amf_ue->supi, r);
            return r;
        }
        return OGS_OK;
    }

    /*
     * To check if Reactivation Request has been used.
     *
     * During the PFCP recovery process,
     * when a Reactivation Request is sent to PDU session release command,
     * the UE simultaneously sends PDU session release complete and
     * PDU session establishment request.
     *
     * In this case, old_gsm_type is PDU session release command and
     * current_gsm_type is PDU session establishment request.
     */
    if (sess->old_gsm_type == OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE &&
        sess->current_gsm_type ==
            OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST) {
        ogs_warn("[%s:%d] Session retained: reactivation has been requested",
                amf_ue->supi, sess->psi);

        /*
         * Issue #2917
         *
         * These are variables that need to be initialized
         * when a PDU session release command with a Reactivation Request
         * and a PDU session release complete are sent at the same time.
         *
         * Reset the NAS message types here. The establishment request
         * already reset the UE and RAN release flags for the new session.
         */
        sess->old_gsm_type = 0;
        sess->current_gsm_type = 0;

        sess->n1_released = false;
        sess->n2_released = false;
        sess->resource_status = OpenAPI_resource_status_NULL;

    } else if (state == AMF_UE_INITIATED_DE_REGISTERED &&
            SESSION_CONTEXT_IN_SMF(sess)) {
        /*
         * amf_sbi_send_release_session() cleared the SM context reference
         * when it sent this request. A reference here means that the UE
         * registered again and established a new PDU session with the same
         * PSI, reusing this amf_sess_t. The response belongs to the old
         * SM context, so keep the new session.
         */
        ogs_warn("[%s:%d] Session retained: re-established after "
                "deregistration", amf_ue->supi, sess->psi);

    } else {
        ogs_info("[%s:%d] Release SM Context [state:%d]",
                amf_ue->supi, sess->psi, state);
        AMF_SESS_CLEAR(sess);
    }

    if (state == AMF_RELEASE_SM_CONTEXT_REGISTRATION_ACCEPT) {
        /*
         * 1. Registration request
         * 2. Release All SM contexts
         * 3. Registration accept
         */
        if (AMF_SESSION_SYNC_DONE(
                amf_ue, AMF_RELEASE_SM_CONTEXT_REGISTRATION_ACCEPT) &&
            AMF_SESSION_SYNC_DONE(
                amf_ue, AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST)) {
            if (ran_ue) {
                if (!PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                    r = amf_ue_sbi_discover_and_send(
                            OpenAPI_service_name_npcf_am_policy_control, NULL,
                            amf_npcf_am_policy_control_build_create,
                            amf_ue, 0, NULL);
                    if (r != OGS_OK)
                        ogs_error("[%s] Cannot create PCF AM policy association [%d]",
                                amf_ue->supi, r);
                    return r;
                } else {
                    CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                    r = nas_5gs_send_registration_accept(amf_ue);
                    if (r != OGS_OK) {
                        ogs_error("[%s] Cannot send Registration Accept "
                                "after SM context release",
                                amf_ue->supi);
                    } else {
                        AMF_UE_CLEAR_N2_TRANSFER(
                                amf_ue, pdu_session_resource_setup_request);
                    }
                }
            } else {
                ogs_warn("[%s] RAN-NG Context has already been removed",
                        amf_ue->supi);
            }
        }

    } else if (state == AMF_RELEASE_SM_CONTEXT_SERVICE_ACCEPT) {
        /*
         * 1. Service request
         * 2. Release All SM contexts
         * 3. Service accept
         */
        if (AMF_SESSION_SYNC_DONE(amf_ue,
                AMF_RELEASE_SM_CONTEXT_SERVICE_ACCEPT) &&
            AMF_SESSION_SYNC_DONE(amf_ue,
                AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST)) {
            r = nas_5gs_send_service_accept(amf_ue);
            if (r != OGS_OK)
                ogs_error("[%s] Cannot send Service Accept "
                        "after SM context release", amf_ue->supi);

            AMF_UE_CLEAR_N2_TRANSFER(
                    amf_ue, pdu_session_resource_setup_request);
        }

    } else {

        if (AMF_SESSION_SYNC_DONE(amf_ue, state)) {

            if (state == AMF_RELEASE_SM_CONTEXT_REGISTRATION_ACCEPT) {

                /* Not reached here */
                ogs_assert_if_reached();

            } else if (state == AMF_RELEASE_SM_CONTEXT_SERVICE_ACCEPT) {

                /* Not reached here */
                ogs_assert_if_reached();

            } else if (state == AMF_UE_INITIATED_DE_REGISTERED) {

                if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_de_registered)) {
                    /*
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Deregistration request
                     * 5. UEContextReleaseCommand
                     * 6. UEContextReleaseComplete
                     */
                    if (UDM_SDM_SUBSCRIBED(amf_ue)) {
                        ogs_info("[%s] UDM_SDM_SUCSCRIBED "
                                "in de_registered",
                                amf_ue->supi);
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_sdm, NULL,
                                amf_nudm_sdm_build_subscription_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot unsubscribe from UDM SDM updates [%d]",
                                    amf_ue->supi, r);
                        return r;
                    } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                        ogs_info("[%s] PCF_AM_POLICY_ASSOCIATED "
                                "in de_registered", amf_ue->supi);
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_npcf_am_policy_control,
                                NULL,
                                amf_npcf_am_policy_control_build_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot delete PCF AM policy association [%d]",
                                    amf_ue->supi, r);
                        return r;
                    } else {
                        ogs_info("[%s] Deregistration Accept in de_registered", amf_ue->supi);
                        r = nas_5gs_send_de_registration_accept(amf_ue);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                    }

                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                            gmm_state_authentication)) {
                    ogs_warn("[%s] Release SM Context in authentication",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(
                            &amf_ue->sm, gmm_state_security_mode)) {
                    ogs_warn("[%s] Release SM Context in security-mode",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                                gmm_state_initial_context_setup)) {
                    ogs_warn("[%s] Release SM Context in "
                            "initial-context-setup", amf_ue->supi);
                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered)) {
                    ogs_warn("[%s] Release SM Context in registered",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_exception)) {
                    ogs_warn("[%s] Release SM Context in exception",
                            amf_ue->supi);
                } else {
                    ogs_fatal("[%s] Release SM Context : INVALID STATE",
                            amf_ue->supi);
                    ogs_assert_if_reached();
                }

            } else if (state == AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                        state == AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {

                if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_de_registered)) {
                    ogs_fatal("Release SM Context in de-registered");
                    ogs_assert_if_reached();
                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                            gmm_state_authentication)) {
                    ogs_error("[%s] Ignore network-initiated de-registration"
                            ": Release SM Context in authentication",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(
                            &amf_ue->sm, gmm_state_security_mode)) {
                    ogs_error("[%s] Ignore network-initiated de-registration"
                            ": Release SM Context in security-mode",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                                gmm_state_initial_context_setup)) {
    /*
     * [Issue #5272]
     * The UE may send a new Registration Request while the release
     * started by network-initiated de-registration is still pending.
     * The new registration has already moved the GMM state, so the
     * late release result must not continue the de-registration.
     */
                    ogs_error("[%s] Ignore network-initiated de-registration"
                            ": Release SM Context in initial-context-setup",
                            amf_ue->supi);
                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered)) {
                    /*
                     * 1. Network-Initiated Implict-Explicit De-Registered
                     * 5. Deregistration request
                     * 5. Deregistration accept
                     * 6. UEContextReleaseCommand
                     * 7. UEContextReleaseComplete
                     */
                    if (UDM_SDM_SUBSCRIBED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_sdm, NULL,
                                amf_nudm_sdm_build_subscription_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot unsubscribe from UDM SDM updates [%d]",
                                    amf_ue->supi, r);
                        return r;
                    } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_npcf_am_policy_control,
                                NULL,
                                amf_npcf_am_policy_control_build_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot delete PCF AM policy association [%d]",
                                    amf_ue->supi, r);
                        return r;
                    }

                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_exception)) {
                    ogs_fatal("Release SM Context in exception");
                    ogs_assert_if_reached();
                } else {
                    ogs_fatal("Release SM Context : INVALID STATE");
                    ogs_assert_if_reached();
                }
            } else if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE) {
                /* NO_STATE */

                if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_de_registered)) {
                    /*
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Deregistration request
                     * 6. UEContextReleaseCommand
                     * 7. UEContextReleaseComplete
                     */
                    if (UDM_SDM_SUBSCRIBED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_sdm, NULL,
                                amf_nudm_sdm_build_subscription_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot unsubscribe from UDM SDM updates [%d]",
                                    amf_ue->supi, r);
                        return r;
                    } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_npcf_am_policy_control,
                                NULL,
                                amf_npcf_am_policy_control_build_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot delete PCF AM policy association [%d]",
                                    amf_ue->supi, r);
                        return r;
                    } else {
                        r = nas_5gs_send_de_registration_accept(amf_ue);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                    }
                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                            gmm_state_authentication)) {

                    /* A new registration may already have started AKA
                     * while this older session release was pending. */
                    if (!amf_ue->registration_session_release_after_authentication) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nausf_auth, NULL,
                                amf_nausf_auth_build_authenticate,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK)
                            ogs_error("[%s] Cannot request AUSF authentication [%d]",
                                    amf_ue->supi, r);
                        return r;
                    }

                } else if (OGS_FSM_CHECK(
                            &amf_ue->sm, gmm_state_security_mode)) {
    /*
     * [Issue #4012]
     * avoid abort on SM context release in security-mode state.
     *
     * Replace ogs_assert_if_reached() with ogs_error to log the invalid state
     * and keep AMF running; logs error for debugging and improves availability.
     */
                    ogs_error("Invalid state transition: cannot release "
                            "SM Context during security-mode state");
                } else if (OGS_FSM_CHECK(&amf_ue->sm,
                                gmm_state_initial_context_setup)) {
    /*
     * [Issue #3946]
     * avoid abort on SM context release in initial-setup state.
     *
     * Replace ogs_assert_if_reached() with ogs_error to log the invalid state
     * and keep AMF running; logs error for debugging and improves availability.
     */
                    ogs_error("Invalid state transition: cannot release "
                            "SM Context during initial-context-setup");
                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered)) {
                    /*
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     *
                     * So, Nothing to do!
                     */
                } else if (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_exception)) {
                    /*
                     * 1. GMM Exception
                     * 2. Release All SM contexts
                     * 3. UE Context release command
                     * 4. UE Context release complete
                     */
                    r = ngap_send_ran_ue_context_release_command(
                            ran_ue_find_by_id(amf_ue->ran_ue_id),
                            NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
                            NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                } else {
                    ogs_fatal("Release SM Context : INVALID STATE");
                    ogs_assert_if_reached();
                }
            } else {
                ogs_fatal("Release SM STATE undefined");
                ogs_assert_if_reached();
            }
        }
    }

    return OGS_OK;
}
