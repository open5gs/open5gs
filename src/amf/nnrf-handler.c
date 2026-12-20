/*
 * Copyright (C) 2019-2025 by Sukchan Lee <acetcom@gmail.com>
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

#include "sbi-path.h"
#include "nas-path.h"
#include "ngap-path.h"
#include "nnrf-handler.h"
#include "nsmf-handler.h"
#include "n5geir-handler.h"


static bool amf_nnrf_try_old_amf_discovery_fallback(
        amf_ue_t *amf_ue, OpenAPI_nf_type_e requester_nf_type,
        bool guami_presence)
{
    int r;

    ogs_assert(amf_ue);

    /*
     * TS 23.502
     * 4.2.2.2.2 General Registration
     * If the SUCI is not provided by the UE nor retrieved from the old AMF,
     * the Identity Request procedure is initiated by AMF sending an Identity
     * Request message to the UE requesting the SUCI.
     */
    if (amf_ue->nas.message_type != OGS_NAS_5GS_REGISTRATION_REQUEST ||
            amf_ue->nas.registration.value !=
                OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL ||
            requester_nf_type != OpenAPI_nf_type_AMF ||
            !guami_presence)
        return false;

    /*
     * Returns true only when Identity Request is sent.
     * The context transfer state is reset even if SUCI/SUPI already exists,
     * matching the original old-AMF discovery fallback behavior.
     */
    amf_ue->amf_ue_context_transfer_state = UE_CONTEXT_INITIAL_STATE;

    if (AMF_UE_HAVE_SUCI(amf_ue) || AMF_UE_HAVE_SUPI(amf_ue))
        return false;

    CLEAR_AMF_UE_TIMER(amf_ue->t3570);
    r = nas_5gs_send_identity_request(amf_ue);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    return true;
}

static void amf_nnrf_send_session_failure_to_ran(
        amf_ue_t *amf_ue, amf_sess_t *sess, ogs_pool_id_t ran_ue_id)
{
    int r;
    ran_ue_t *ran_ue = NULL;

    ogs_assert(amf_ue);
    ogs_assert(sess);

    if (ran_ue_id < OGS_MIN_POOL_ID || ran_ue_id > OGS_MAX_POOL_ID) {
        ogs_error("[%s:%s:%d:%d] No assoc RAN-UE id [%d]",
                amf_ue->supi, amf_ue->suci, sess->psi, sess->pti,
                (int)ran_ue_id);
        return;
    }

    ran_ue = ran_ue_find_by_id(ran_ue_id);
    if (!ran_ue) {
        ogs_error("[%s:%s:%d:%d] NG Context has already been removed",
                amf_ue->supi, amf_ue->suci, sess->psi, sess->pti);
        return;
    }

    if (ran_ue->amf_ue_id == OGS_INVALID_POOL_ID) {
        ogs_error("[%s:%s:%d:%d] RAN-UE has already been deassociated",
                amf_ue->supi, amf_ue->suci, sess->psi, sess->pti);
        return;
    }

    if (amf_ue->id != ran_ue->amf_ue_id) {
        ogs_error("[%s:%s:%d:%d] AMF-UE mismatched [%d!=%d]",
                amf_ue->supi, amf_ue->suci, sess->psi, sess->pti,
                amf_ue->id, ran_ue->amf_ue_id);
        return;
    }

    if (sess->payload_container_type) {
        r = nas_5gs_send_back_gsm_message(
                ran_ue, sess,
                OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);
    } else {
        r = ngap_send_error_indication2(
                ran_ue,
                NGAP_Cause_PR_transport,
                NGAP_CauseTransport_transport_resource_unavailable);
        if (r != OGS_OK)
            ogs_error("ngap_send_error_indication2() failed [%d]", r);
    }
}

void amf_nnrf_handle_nf_discover(
        ogs_sbi_xact_t *xact, ogs_sbi_message_t *recvmsg)
{
    int r, state;

    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_object_t *sbi_object = NULL;
    ogs_pool_id_t sbi_object_id = OGS_INVALID_POOL_ID;
    OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;
    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;
    ogs_sbi_discovery_option_t *discovery_option = NULL;
    bool guami_presence = false;

    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_pool_id_t ran_ue_id = OGS_INVALID_POOL_ID;

    OpenAPI_search_result_t *SearchResult = NULL;

    ogs_assert(recvmsg);
    ogs_assert(xact);
    state = xact->state;
    service_name = xact->service_name;
    ogs_assert(service_name);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_name);
    ogs_assert(target_nf_type);
    requester_nf_type = xact->requester_nf_type;
    ogs_assert(requester_nf_type);

    sbi_object_id = xact->sbi_object_id;
    ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
            sbi_object_id <= OGS_MAX_POOL_ID);

    /*
     * The transaction owns discovery_option, and ogs_sbi_xact_remove()
     * frees it. Snapshot the only field that is still needed after the
     * transaction is released, exactly as ran_ue_id is copied out of
     * xact->user_data below.
     */
    discovery_option = xact->discovery_option;
    if (discovery_option)
        guami_presence = discovery_option->guami_presence;

    SearchResult = recvmsg->SearchResult;
    if (!SearchResult) {
        ogs_error("No SearchResult");
        amf_nnrf_handle_failed_amf_discovery(xact);
        return;
    }
    if (!SearchResult->validity_period) {
        ogs_error("No SearchResult->validity_period");
        amf_nnrf_handle_failed_amf_discovery(xact);
        return;
    }
    if (!SearchResult->nf_instances) {
        ogs_error("No SearchResult->nf_instances");
        amf_nnrf_handle_failed_amf_discovery(xact);
        return;
    }

    if (xact->sbi_object_type == OGS_SBI_OBJ_UE_TYPE) {
        amf_ue = amf_ue_find_by_id(sbi_object_id);
        if (!amf_ue) {
            /*
             * The UE can disappear during discovery. Its transaction list
             * went away with it, so only free the transaction itself.
             */
            ogs_error("UE context [%d] has already been removed", sbi_object_id);
            ogs_sbi_xact_free(xact);
            return;
        }
        sbi_object = &amf_ue->sbi;
        if (AMF_AUTH_XACT_STATE(service_name, state) &&
                (amf_ue->confirmation_for_5g_aka.xact_id != xact->id ||
                 !OGS_FSM_CHECK(&amf_ue->sm, gmm_state_authentication))) {
            /* Discovery completed after this authentication was superseded. */
            ogs_sbi_xact_remove(xact);
            return;
        }
    } else if (xact->sbi_object_type == OGS_SBI_OBJ_SESS_TYPE) {
        sess = amf_sess_find_by_id(sbi_object_id);
        if (!sess) {
            ogs_error("Session [%d] has already been removed", sbi_object_id);
            ogs_sbi_xact_free(xact);
            return;
        }
        sbi_object = &sess->sbi;
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);

        if (xact->user_data) {
            amf_sbi_xact_ctx_t *ctx = xact->user_data;

            if (ctx->ran_ue_id != OGS_INVALID_POOL_ID)
                ran_ue_id = ctx->ran_ue_id;
        }

        /*
         * ran_ue_id can remain OGS_INVALID_POOL_ID if this
         * transaction was created without an associated NG context.
         * Resolve ran_ue only where it is actually needed below.
         */
    } else {
        ogs_fatal("(NF discover) Not implemented [%s:%d]",
                OpenAPI_service_name_ToString(service_name),
                xact->sbi_object_type);
        ogs_assert_if_reached();
    }

    ogs_nnrf_disc_handle_nf_discover_search_result(SearchResult);

    nf_instance = ogs_sbi_nf_instance_find_by_discovery_param(
                    target_nf_type, requester_nf_type, discovery_option);
    if (!nf_instance) {
        if (AMF_AUTH_XACT_STATE(service_name, state)) {
            amf_nnrf_handle_failed_amf_discovery(xact);
            return;
        }
        ogs_sbi_xact_remove(xact);

        switch(sbi_object->type) {
        case OGS_SBI_OBJ_UE_TYPE:
            ogs_warn("[%s] (NF discover) No [%s]", amf_ue->suci,
                    OpenAPI_service_name_ToString(service_name));

            if (service_name == OpenAPI_service_name_n5g_eir_eic) {
                amf_n5geir_eic_handle_discovery_failure(amf_ue);
                break;
            }

            if (amf_nnrf_try_old_amf_discovery_fallback(
                    amf_ue, requester_nf_type, guami_presence))
                break;

            if (amf_ue->nas.message_type ==
                    OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {
                ogs_error("[%s:%s] Deregistration request failed",
                        amf_ue->supi, amf_ue->suci);
                break;
            }

            r = nas_5gs_send_gmm_reject_from_sbi(amf_ue,
                    OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            break;
        case OGS_SBI_OBJ_SESS_TYPE:
            if (state == AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION) {
                amf_sbi_fail_registration_session_release(amf_ue,
                        ran_ue_find_by_id(ran_ue_id),
                        OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT);
                break;
            }

            if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_FAILURE) {
                /*
                 * [Issue #5333]
                 *
                 * SMF discovery failed for the handover cancel sent after
                 * NGAP HANDOVER FAILURE. The source NG-RAN already has
                 * HANDOVER PREPARATION FAILURE and keeps serving the UE.
                 * amf_nnrf_send_session_failure_to_ran() below would send
                 * a NAS or NGAP error on that working connection, so only
                 * log it. The cancel is not retried.
                 */
                ogs_error("[%s:%d] No SMF found for handover cancel after "
                        "HANDOVER FAILURE [%s]; SMF may keep resources "
                        "prepared for the target", amf_ue->supi, sess->psi,
                        OpenAPI_service_name_ToString(service_name));
                break;
            }

            if (state == AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL) {
                /*
                 * [Issue #5337] No SMF to deactivate the session for a
                 * partial NG Reset. The gNB has already reset this NG
                 * connection, so release it locally instead of reporting
                 * a session failure on it.
                 */
                ogs_error("[%s:%d] No SMF found for partial NG Reset [%s]",
                        amf_ue->supi, sess->psi,
                        OpenAPI_service_name_ToString(service_name));
                amf_nsmf_complete_partial_ng_reset(
                        amf_ue, ran_ue_find_by_id(ran_ue_id));
                break;
            }

            ogs_warn("[%d:%d] (NF discover) No [%s]", sess->psi, sess->pti,
                        OpenAPI_service_name_ToString(service_name));

            amf_nnrf_send_session_failure_to_ran(amf_ue, sess, ran_ue_id);
            break;
        default:
            ogs_fatal("(NF discover) Not implemented [%s:%d]",
                    OpenAPI_service_name_ToString(service_name),
                    sbi_object->type);
            ogs_assert_if_reached();
        }

        return;
    }

    OGS_SBI_SETUP_NF_INSTANCE(
            sbi_object->service_name_array[service_name], nf_instance);

    ogs_expect(true == amf_sbi_send_request(nf_instance, xact));
}

void amf_nnrf_handle_failed_amf_discovery(
        ogs_sbi_xact_t *sbi_xact)
{
    int r;

    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;
    bool guami_presence = false;
    OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;
    ogs_pool_id_t sbi_object_id = OGS_INVALID_POOL_ID;
    ogs_pool_id_t ran_ue_id = OGS_INVALID_POOL_ID;
    ogs_pool_id_t xact_id;
    int state = 0;

    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_assert(sbi_xact);
    service_name = sbi_xact->service_name;
    ogs_assert(service_name);
    requester_nf_type = sbi_xact->requester_nf_type;
    ogs_assert(requester_nf_type);
    state = sbi_xact->state;
    xact_id = sbi_xact->id;

    sbi_object_id = sbi_xact->sbi_object_id;
    ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
            sbi_object_id <= OGS_MAX_POOL_ID);

    /*
     * The transaction owns discovery_option, and ogs_sbi_xact_remove()
     * frees it. Snapshot the only field that is still needed after the
     * transaction is released.
     */
    if (sbi_xact->discovery_option)
        guami_presence = sbi_xact->discovery_option->guami_presence;

    if (sbi_xact->user_data) {
        amf_sbi_xact_ctx_t *ctx = sbi_xact->user_data;

        if (ctx->ran_ue_id != OGS_INVALID_POOL_ID)
            ran_ue_id = ctx->ran_ue_id;
    }

    switch(sbi_xact->sbi_object_type) {
    case OGS_SBI_OBJ_UE_TYPE:
        amf_ue = amf_ue_find_by_id(sbi_object_id);
        if (!amf_ue) {
            ogs_error("UE context [%d] has already been removed", sbi_object_id);
            ogs_sbi_xact_free(sbi_xact);
            break;
        }
        ogs_sbi_xact_remove(sbi_xact);

        ogs_error("[%s:%s] Cannot receive SBI message "
                "[type:%d,value:%d]", amf_ue->supi, amf_ue->suci,
                amf_ue->nas.message_type,
                amf_ue->nas.registration.value);

        if (service_name == OpenAPI_service_name_nausf_auth &&
                state == AMF_UE_INITIATED_DE_REGISTERED) {
            /*
             * The AUSF DELETE belongs to a deregistration. A new
             * Registration may be in progress, so do not reject it with
             * the generic SBI failure below.
             */
            if (amf_ue->confirmation_for_5g_aka.delete_xact_id == xact_id)
                amf_ue->confirmation_for_5g_aka.delete_xact_id =
                    OGS_INVALID_POOL_ID;
            ogs_error("[%s:%s] AUSF DELETE for deregistration failed",
                    amf_ue->supi, amf_ue->suci);
            break;
        }

        if (AMF_AUTH_XACT_STATE(service_name, state)) {
            if (amf_ue->confirmation_for_5g_aka.xact_id != xact_id)
                break;
            amf_ue->confirmation_for_5g_aka.xact_id = OGS_INVALID_POOL_ID;
            if (!OGS_FSM_CHECK(&amf_ue->sm, gmm_state_authentication))
                break;
            CLEAR_5G_AKA_PENDING(amf_ue);
            if (AMF_AUTH_FAILURE_REPORT(state)) {
                amf_event_t e = { 0 };

                e.h.id = AMF_EVENT_5GMM_AUTH_FAILURE_REPORT_TIMEOUT;
                e.h.sbi.state = state;
                e.amf_ue_id = amf_ue->id;
                ogs_fsm_dispatch(&amf_ue->sm, &e);
                break;
            }
            /* Vector and normal confirmation timeouts use the SBI 504 path. */
        }

        if (service_name == OpenAPI_service_name_n5g_eir_eic) {
            amf_n5geir_eic_handle_discovery_failure(amf_ue);
            break;
        }

        if (amf_nnrf_try_old_amf_discovery_fallback(
                amf_ue, requester_nf_type, guami_presence))
            break;

        if (amf_ue->nas.message_type ==
                OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {
            ogs_error("[%s:%s] Deregistration request failed",
                    amf_ue->supi, amf_ue->suci);
            break;
        }

        r = nas_5gs_send_gmm_reject_from_sbi(amf_ue,
                OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        break;

    case OGS_SBI_OBJ_SESS_TYPE:
        sess = amf_sess_find_by_id(sbi_object_id);
        if (!sess) {
            ogs_error("Session [%d] has already been removed", sbi_object_id);
            ogs_sbi_xact_free(sbi_xact);
            break;
        }
        ogs_sbi_xact_remove(sbi_xact);

        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        if (!amf_ue) {
            ogs_error("UE(amf_ue) Context has already been removed");
            break;
        }

        if (state == AMF_UPDATE_SM_CONTEXT_HANDOVER_FAILURE) {
            /*
             * [Issue #5333]
             *
             * No answer (SBI timeout or failed discovery) to the handover
             * cancel sent after NGAP HANDOVER FAILURE. As in the discovery
             * case, the source NG-RAN already has HANDOVER PREPARATION
             * FAILURE, so amf_nnrf_send_session_failure_to_ran() must not
             * report an error on the connection the UE is still using.
             * The cancel is not retried.
             */
            ogs_error("[%s:%d] No SMF answer to handover cancel after "
                    "HANDOVER FAILURE (discovery failed or timed out); "
                    "SMF may keep resources prepared for the target",
                    amf_ue->supi, sess->psi);
            break;
        }

        if (state == AMF_REMOVE_S1_CONTEXT_BY_RESET_PARTIAL) {
            /*
             * [Issue #5337] No SMF answer to the deactivation for a partial
             * NG Reset. The gNB has already reset this NG connection, so
             * release it locally instead of reporting a session failure
             * on it. The SMF state is unconfirmed.
             */
            ogs_error("[%s:%d] No SMF answer to partial NG Reset "
                    "(discovery failed or timed out)",
                    amf_ue->supi, sess->psi);
            amf_nsmf_complete_partial_ng_reset(
                    amf_ue, ran_ue_find_by_id(ran_ue_id));
            break;
        }

        ogs_error("[%s:%s:%d:%d] Cannot receive SBI message",
                amf_ue->supi, amf_ue->suci, sess->psi, sess->pti);

        if (state == AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION) {
            amf_sbi_fail_registration_session_release(amf_ue,
                    ran_ue_find_by_id(ran_ue_id),
                    OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT);
            break;
        }

        if (state == AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE) {
            /*
             * [Issue #4741]
             *
             * The UE is not waiting on this one. ran_ue_id names the NG
             * context it is using now, and telling that connection about a
             * failed cleanup of an NG context that is already gone would
             * disturb a session that is working. The cleanup is
             * best-effort and is not retried.
             */
            ogs_error("[%s:%d] Stale user plane deactivation timed out",
                    amf_ue->supi, sess->psi);
            break;
        }

        amf_nnrf_send_session_failure_to_ran(amf_ue, sess, ran_ue_id);
        break;

    default:
        ogs_fatal("Not implemented [%s:%d]",
                OpenAPI_service_name_ToString(service_name),
                sbi_xact->sbi_object_type);
        ogs_assert_if_reached();
    }
}
