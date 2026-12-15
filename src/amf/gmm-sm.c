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

#include "ngap-handler.h"
#include "gmm-handler.h"
#include "gmm-build.h"
#include "nas-path.h"
#include "nas-security.h"
#include "ngap-path.h"
#include "nausf-handler.h"
#include "nsmf-handler.h"
#include "nudm-handler.h"
#include "npcf-handler.h"
#include "namf-handler.h"
#include "n5geir-handler.h"
#include "sbi-path.h"
#include "amf-sm.h"
#include "namf-build.h"

#undef OGS_LOG_DOMAIN
#define OGS_LOG_DOMAIN __gmm_log_domain

#define AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s) do {                   \
    CLEAR_AMF_UE_TIMER((amf_ue)->t3560);                                 \
    (amf_ue)->registration_session_release_after_authentication = false; \
    if ((amf_ue)->can_restore_context) {                                 \
        amf_ue_restore_memento((amf_ue), &((amf_ue)->memento));            \
        (amf_ue)->security_context_available = 1;                        \
        (amf_ue)->mac_failed = 0;                                        \
        if (!OGS_FSM_CHECK((s), gmm_state_registered))                   \
            OGS_FSM_TRAN((s), &gmm_state_registered);                    \
        ogs_warn("[%s] Failure in transaction; restoring context and "  \
                  "transitioning to REGISTERED.", (amf_ue)->supi);      \
    } else {                                                           \
        OGS_FSM_TRAN((s), &gmm_state_exception);                         \
        ogs_warn("[%s] Failure in transaction; no context "             \
                  "restoration.", (amf_ue)->supi);                      \
    }                                                                  \
} while (0)

typedef enum {
    GMM_COMMON_STATE_DEREGISTERED,
    GMM_COMMON_STATE_REGISTERED,
} gmm_common_state_e;

static void common_register_state(ogs_fsm_t *s, amf_event_t *e,
        gmm_common_state_e state);

static void gmm_continue_registration(ogs_fsm_t *s, amf_ue_t *amf_ue);

void gmm_state_initial(ogs_fsm_t *s, amf_event_t *e)
{
    ogs_assert(s);

    amf_sm_debug(e);

    OGS_FSM_TRAN(s, &gmm_state_de_registered);
}

void gmm_state_final(ogs_fsm_t *s, amf_event_t *e)
{
    ogs_assert(s);

    amf_sm_debug(e);
}

void gmm_state_de_registered(ogs_fsm_t *s, amf_event_t *e)
{
    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_sbi_message_t *sbi_message = NULL;

    int r, state = 0, xact_count;

    amf_nsmf_pdusession_sm_context_param_t param;

    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        /* De-registration ends any registration awaiting Complete. */
        amf_ue_unpublish_next_guti(amf_ue);
        AMF_UE_CLEAR_PAGING_INFO(amf_ue);
        AMF_UE_CLEAR_N2_TRANSFER(amf_ue, pdu_session_resource_setup_request);
        AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
        CLEAR_AMF_UE_ALL_TIMERS(amf_ue);

        /*
         * Issue #2040
         *
         * TS23.501
         * 5.4.4 UE Radio Capability handling
         * 5.4.4.1 UE radio capability information storage in the AMF
         *
         * The AMF deletes the UE radio capability when the UE RM state
         * in the AMF transitions to RM-DEREGISTERED. When the AMF receives
         * Registration Request with the Registration type set to Initial
         * Registration or when it receives the first Registration Request
         * after E-UTRA/EPC Attach with Registration type set to Mobility
         * Registration Update, the AMF deletes the UE radio capability.
         *
         * TS24.501
         * 5.5.2 De-registration procedure
         * 5.5.2.1 General
         *
         * When the AMF enters the state 5GMM-DEREGISTERED for 3GPP access,
         * the AMF shall delete the stored UE radio capability information
         * or the UE radio capability ID, if any.
         *
         * (DEPRECATED) Issue #1917 (from Switch-Off to De-Registration)
         *
         * When the UE sends a De-registration Request with Switch-Off,
         * AMF should remove the the stored UE Radio Capability.
         *
         * Otherwise, the Radio Capability will not match
         * because the gNB will not query the Radio Capability
         * when the UE changes USIM.
         */
        OGS_ASN_CLEAR_DATA(&amf_ue->ueRadioCapability);
        break;
    case OGS_FSM_EXIT_SIG:
        /*
         * The UE context survives a de-registration and is found again by
         * 5G-S-TMSI on the next attach, so the handover counters have to be
         * cleared by hand here. Leaving them would report handovers from a
         * previous registration against the current one.
         */
        amf_ue->ho_attempted = 0;
        amf_ue->ho_completed = 0;
        amf_ue->ho_rejected = 0;
        break;

    case AMF_EVENT_5GMM_MESSAGE:
        common_register_state(s, e, GMM_COMMON_STATE_DEREGISTERED);
        break;

    case AMF_EVENT_5GMM_TIMER:
        switch (e->h.timer_id) {
        case AMF_TIMER_T3570:
            if (amf_ue->t3570.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3570)->max_count) {
                ogs_warn("Retransmission of Identity-Request failed. "
                        "Stop retransmission");
                CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
            } else {
                amf_ue->t3570.retry_count++;
                r = nas_5gs_send_identity_request(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_T3522:
            if (amf_ue->t3522.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3522)->max_count) {
                ogs_warn("Retransmission of Deregistration-Request failed. "
                        "Stop retransmission");
                CLEAR_AMF_UE_TIMER(amf_ue->t3522);
                OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
            } else {
                amf_ue->t3522.retry_count++;
                r = nas_5gs_send_de_registration_request(amf_ue,
                        OpenAPI_deregistration_reason_NULL, 0);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_MOBILE_REACHABLE:

            /*
             * TS 24.501
             * 5.3.7 Handling of the periodic registration update timer and
             *
             * Upon expiry of the mobile reachable timer the network shall
             * start the implicit de-registration timer over 3GPP access.
             * The default value of the implicit de-registration timer over
             * 3GPP access is 4 minutes greater than the value of timer T3512.
             */

            ogs_warn("[%s] Mobile Reachable Timer Expired", amf_ue->supi);

            ogs_list_for_each(&amf_ue->sess_list, sess) {
                if (sess->paging.ongoing == true &&
                    sess->paging.n1n2_failure_txf_notif_uri != NULL) {
                    ogs_assert(true ==
                        amf_sbi_send_n1_n2_failure_notify(
                            sess,
                            OpenAPI_n1_n2_message_transfer_cause_UE_NOT_REACHABLE_FOR_SESSION));
                }
            }

            /* Stop Paging */
            AMF_UE_CLEAR_PAGING_INFO(amf_ue);
            AMF_UE_CLEAR_N2_TRANSFER(
                    amf_ue, pdu_session_resource_setup_request);
            AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
            CLEAR_AMF_UE_TIMER(amf_ue->t3513);

            ogs_timer_start(amf_ue->implicit_deregistration.timer,
                    ogs_time_from_sec(amf_self()->time.t3512.value + 240));
            break;

        case AMF_TIMER_IMPLICIT_DEREGISTRATION:

            /*
             * TS 24.501
             * 5.3.7 Handling of the periodic registration update timer and
             *
             * If the implicit de-registration timer expires before the UE
             * contacts the network, the network shall implicitly de-register
             * the UE.
             *
             * TS 23.502
             * 4.2.2.3.3 Network-initiated Deregistration
             *
             * The AMF does not send the Deregistration Request message
             * to the UE for Implicit Deregistration.
             */

            ogs_info("[%s] Do Network-initiated De-register UE", amf_ue->supi);

            state = AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED;

            if (UDM_SDM_SUBSCRIBED(amf_ue)) {
                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_nudm_sdm, NULL,
                        amf_nudm_sdm_build_subscription_delete,
                        amf_ue, state, NULL);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot unsubscribe from UDM SDM [%d]",
                            amf_ue->id, r);
            } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_npcf_am_policy_control, NULL,
                    amf_npcf_am_policy_control_build_delete,
                    amf_ue, state, NULL);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot delete PCF AM policy association [%d]",
                            amf_ue->id, r);
            }
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
        }
        break;

    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);
        state = e->h.sbi.state;

        xact_count = amf_sess_xact_count(amf_ue);

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)

                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_de_registered()
                     *
                     * - AMF_UE_INITIATED_DE_REGISTERED
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Authentication Result Removal
                     * 5. AM_Policy_Association_Termination
                     * 6. Deregistration request
                     * 7. UEContextReleaseCommand
                     * 8. UEContextReleaseComplete
                     *
                     * - AMF_RELEASE_SM_CONTEXT_NO_STATE
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Authentication Result Removal
                     * 6. AM_Policy_Association_Termination
                     * 7. Deregistration request
                     * 8. UEContextReleaseCommand
                     * 9. UEContextReleaseComplete
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    CLEAR_5G_AKA_CONFIRMATION(amf_ue);

                    if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE ||
                        state == AMF_UE_INITIATED_DE_REGISTERED) {

                        if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                            r = amf_ue_sbi_discover_and_send(
                                    OpenAPI_service_name_npcf_am_policy_control,
                                    NULL,
                                    amf_npcf_am_policy_control_build_delete,
                                    amf_ue, state, NULL);
                            if (r != OGS_OK)
                                ogs_error("[UE:%d] Cannot delete PCF AM policy association [%d]",
                                        amf_ue->id, r);
                        } else {
                            r = nas_5gs_send_de_registration_accept(amf_ue);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                        }

                    } else if (state ==
                            AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                               state ==
                            AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {

                        memset(&param, 0, sizeof(param));
                        param.ue_location = true;
                        param.ue_timezone = true;

                        r = amf_sbi_send_release_all_sessions(
                                NULL, amf_ue, state, &param);
                        if (r != OGS_OK)
                            ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                    amf_ue->id, r);

                        if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                            amf_sess_xact_count(amf_ue) == xact_count) {

                            if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_npcf_am_policy_control,
                                        NULL,
                                        amf_npcf_am_policy_control_build_delete,
                                        amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete PCF "
                                            "AM policy association [%d]", amf_ue->id, r);
                            }
                        }
                    }
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA)
            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION)
            CASE(OGS_SBI_RESOURCE_NAME_EAP_SESSION)
                ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            /*
             * A combined SDM response (dataset-names) has no resource
             * component[1] and is only handled in
             * gmm_state_initial_context_setup(). Arriving here means the
             * UE state has changed since the request was sent; ignore it
             * instead of asserting in the SWITCH DEFAULT below.
             */
            if (!sbi_message->h.resource.component[1]) {
                ogs_warn("[%s] Ignore late dataset-names response "
                        "[%d] in (%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method);
                break;
            }
            if ((sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)) {
                ogs_error("[%s] HTTP response error [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SMF_SELECT_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXT_IN_SMF_DATA)
                ogs_error("[%s] Ignore SBI message [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_de_registered()
                     *
                     * - AMF_UE_INITIATED_DE_REGISTERED
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Authentication Result Removal
                     * 5. AM_Policy_Association_Termination
                     * 6. Deregistration request
                     * 7. UEContextReleaseCommand
                     * 8. UEContextReleaseComplete
                     *
                     * - AMF_RELEASE_SM_CONTEXT_NO_STATE
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Authentication Result Removal
                     * 6. AM_Policy_Association_Termination
                     * 7. Deregistration request
                     * 8. UEContextReleaseCommand
                     * 9. UEContextReleaseComplete
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE ||
                        state == AMF_UE_INITIATED_DE_REGISTERED ||
                        state == AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                        state == AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {
                        UDM_SDM_CLEAR(amf_ue);

                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_uecm, NULL,
                                amf_nudm_uecm_build_registration_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[UE:%d] Cannot deregister UE from UDM [%d]",
                                    amf_ue->id, r);
                    } else {
                        ogs_fatal("[%s:%d] Invalid state [%d] in (%s:%s)",
                                amf_ue->supi, state, sbi_message->res_status,
                                sbi_message->h.method,
                                sbi_message->h.resource.component[1]);
                        ogs_assert_if_reached();
                    }
                    break;
                DEFAULT
                    ogs_error("[%s] Ignore invalid HTTP method [%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                END
                break;

            DEFAULT
                ogs_fatal("[%s] Invalid resource name [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:
            if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                ogs_error("[%s] HTTP response error [%d]",
                        amf_ue->supi, sbi_message->res_status);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PATCH)
                    SWITCH(sbi_message->h.resource.component[2])
                    CASE(OGS_SBI_RESOURCE_NAME_AMF_3GPP_ACCESS)
                    /*
                     * gmm_state_de_registered()
                     *
                     * - AMF_UE_INITIATED_DE_REGISTERED
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Authentication Result Removal
                     * 5. AM_Policy_Association_Termination
                     * 6. Deregistration request
                     * 7. UEContextReleaseCommand
                     * 8. UEContextReleaseComplete
                     *
                     * - AMF_RELEASE_SM_CONTEXT_NO_STATE
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Authentication Result Removal
                     * 6. AM_Policy_Association_Termination
                     * 7. Deregistration request
                     * 8. UEContextReleaseCommand
                     * 9. UEContextReleaseComplete
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                        if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE ||
                            state == AMF_UE_INITIATED_DE_REGISTERED) {
                            if (state == AMF_UE_INITIATED_DE_REGISTERED &&
                                ogs_sbi_xact_find_by_id(
                                    amf_ue->confirmation_for_5g_aka.
                                    delete_xact_id)) {
                                /*
                                 * A repeated deregistration reached this step
                                 * while the first AUSF DELETE is pending.
                                 * Its response continues the deregistration;
                                 * a second DELETE would supersede it.
                                 */
                                ogs_warn("[%s] AUSF DELETE already pending",
                                        amf_ue->supi);
                            } else if (CHECK_5G_AKA_CONFIRMATION(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                    OpenAPI_service_name_nausf_auth, NULL,
                                    amf_nausf_auth_build_authenticate_delete,
                                    amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete AUSF "
                                            "authentication context [%d]", amf_ue->id, r);
                            } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_npcf_am_policy_control,
                                        NULL,
                                        amf_npcf_am_policy_control_build_delete,
                                        amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete PCF "
                                            "AM policy association [%d]", amf_ue->id, r);
                            } else {
                                r = nas_5gs_send_de_registration_accept(amf_ue);
                                ogs_expect(r == OGS_OK);
                                ogs_assert(r != OGS_ERROR);
                            }
                        } else if (state ==
                                AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                                state ==
                                AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {
                            if (CHECK_5G_AKA_CONFIRMATION(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_nausf_auth, NULL,
                                        amf_nausf_auth_build_authenticate_delete,
                                        amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete AUSF "
                                            "authentication context [%d]", amf_ue->id, r);
                            } else {
                                memset(&param, 0, sizeof(param));
                                param.ue_location = true;
                                param.ue_timezone = true;

                                r = amf_sbi_send_release_all_sessions(
                                        NULL, amf_ue, state, &param);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                            amf_ue->id, r);

                                if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                                    amf_sess_xact_count(amf_ue) == xact_count) {

                                    if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                        r = amf_ue_sbi_discover_and_send(
                                                OpenAPI_service_name_npcf_am_policy_control,
                                                NULL,
                                                amf_npcf_am_policy_control_build_delete,
                                                amf_ue, state, NULL);
                                        if (r != OGS_OK)
                                            ogs_error("[UE:%d] Cannot delete PCF "
                                                    "AM policy association [%d]", amf_ue->id, r);
                                    }
                                }
                            }
                        } else {
                            ogs_fatal("Invalid state [%d]", state);
                            ogs_assert_if_reached();
                        }
                        break;
                    DEFAULT
                        ogs_error("Ignoring invalid resource name [%s]",
                                 sbi_message->h.resource.component[2]);
                    END
                    break;

                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_POLICIES)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    if (sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_CREATED) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;

                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_de_registered()
                     *
                     * - AMF_UE_INITIATED_DE_REGISTERED
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Authentication Result Removal
                     * 5. AM_Policy_Association_Termination
                     * 6. Deregistration request
                     * 7. UEContextReleaseCommand
                     * 8. UEContextReleaseComplete
                     *
                     * - AMF_RELEASE_SM_CONTEXT_NO_STATE
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Authentication Result Removal
                     * 6. AM_Policy_Association_Termination
                     * 7. Deregistration request
                     * 8. UEContextReleaseCommand
                     * 9. UEContextReleaseComplete
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE ||
                        state == AMF_UE_INITIATED_DE_REGISTERED) {
                        r = nas_5gs_send_de_registration_accept(amf_ue);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);

                        PCF_AM_POLICY_CLEAR(amf_ue);
                    } else if (state ==
                            AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED) {
                        ogs_warn("[%s] Implicit De-registered", amf_ue->supi);
                        OGS_FSM_TRAN(&amf_ue->sm,
                                &gmm_state_ue_context_will_remove);

                    } else if (state ==
                            AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {
                        ogs_warn("[%s] Explicit De-registered", amf_ue->supi);

                        amf_ue->explict_de_registered.sbi_done = true;

                        if (amf_ue->explict_de_registered.n1_done == true) {
                            r = ngap_send_ran_ue_context_release_command(
                                    ran_ue_find_by_id(amf_ue->ran_ue_id),
                                    NGAP_Cause_PR_misc,
                                    NGAP_CauseMisc_om_intervention,
                                    NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                        }
                    } else {
                        ogs_fatal("Invalid state [%d]", state);
                        ogs_assert_if_reached();
                    }
                    break;

                DEFAULT
                    ogs_error("Unknown method [%s]", sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER)

                    r = OGS_ERROR;

                    if (sbi_message->res_status == OGS_SBI_HTTP_STATUS_OK) {
                        amf_ue->amf_ue_context_transfer_state =
                            UE_CONTEXT_TRANSFER_NEW_AMF_STATE;
                        r = amf_namf_comm_handle_ue_context_transfer_response(
                                sbi_message, amf_ue);
                        if (r != OGS_OK) {
                            ogs_error("failed to handle "
                                    "UE_CONTEXT_TRANSFER response");
                            amf_ue->amf_ue_context_transfer_state =
                                UE_CONTEXT_INITIAL_STATE;
                        }
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                        amf_ue->amf_ue_context_transfer_state =
                            UE_CONTEXT_INITIAL_STATE;
                    }

                    if (r != OGS_OK) {
                        if (!(AMF_UE_HAVE_SUCI(amf_ue) ||
                                AMF_UE_HAVE_SUPI(amf_ue))) {
                            CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                            r = nas_5gs_send_identity_request(amf_ue);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                            break;
                        }
                    }

                    memset(&param, 0, sizeof(param));
                    param.ue_location = true;
                    param.ue_timezone = true;

                    r = amf_sbi_send_release_all_sessions(
                            ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                            AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
                    if (r != OGS_OK)
                        ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                amf_ue->id, r);

                    if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                        amf_sess_xact_count(amf_ue) == xact_count) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nausf_auth, NULL,
                                amf_nausf_auth_build_authenticate,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK) {
                            ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                                    amf_ue->id, r);
                            break;
                        }
                    }

                    OGS_FSM_TRAN(s, &gmm_state_authentication);
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();
        }
        break;

    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
    }
}

void gmm_state_registered(ogs_fsm_t *s, amf_event_t *e)
{
    int i, r, state, xact_count = 0;

    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_sbi_message_t *sbi_message = NULL;

    amf_nsmf_pdusession_sm_context_param_t param;

    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        ogs_assert(amf_ue->num_of_slice <= OGS_MAX_NUM_OF_SLICE);
        for (i = 0; i < amf_ue->num_of_slice; i++) {
            amf_metrics_inst_by_slice_add(&amf_ue->nr_tai.plmn_id,
                    &amf_ue->slice[i].s_nssai,
                    AMF_METR_GAUGE_RM_REGISTERED_SUB_NBR, 1);
        }
        break;
    case OGS_FSM_EXIT_SIG:
        ogs_assert(amf_ue->num_of_slice <= OGS_MAX_NUM_OF_SLICE);
        for (i = 0; i < amf_ue->num_of_slice; i++) {
            amf_metrics_inst_by_slice_add(&amf_ue->nr_tai.plmn_id,
                    &amf_ue->slice[i].s_nssai,
                    AMF_METR_GAUGE_RM_REGISTERED_SUB_NBR, -1);
        }
        break;

    case AMF_EVENT_5GMM_MESSAGE:
        common_register_state(s, e, GMM_COMMON_STATE_REGISTERED);
        break;

    case AMF_EVENT_5GMM_TIMER:
        switch (e->h.timer_id) {
        case AMF_TIMER_T3513:
            if (amf_ue->t3513.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3513)->max_count) {
                amf_sess_t *sess = NULL;

                /* Paging failed */
                ogs_warn("[%s] Paging failed. Stop", amf_ue->supi);

                ogs_list_for_each(&amf_ue->sess_list, sess) {
                    if (sess->paging.ongoing == true &&
                        sess->paging.n1n2_failure_txf_notif_uri != NULL) {
                        ogs_assert(true ==
                            amf_sbi_send_n1_n2_failure_notify(
                                sess,
                                OpenAPI_n1_n2_message_transfer_cause_UE_NOT_RESPONDING));
                    }
                }

                AMF_UE_CLEAR_PAGING_INFO(amf_ue);
                AMF_UE_CLEAR_N2_TRANSFER(
                        amf_ue, pdu_session_resource_setup_request);
                AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
                CLEAR_AMF_UE_TIMER(amf_ue->t3513);

            } else {
                amf_ue->t3513.retry_count++;
                /* If t3513 is timeout, the saved pkbuf is used.  */
                r = ngap_send_paging(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_T3522:
            if (amf_ue->t3522.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3522)->max_count) {
                ogs_warn("Retransmission of Deregistration-Request failed. "
                        "Stop retransmission");
                CLEAR_AMF_UE_TIMER(amf_ue->t3522);
                OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
            } else {
                amf_ue->t3522.retry_count++;
                r = nas_5gs_send_de_registration_request(amf_ue,
                        OpenAPI_deregistration_reason_NULL, 0);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_T3555:
            if (amf_ue->t3555.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3555)->max_count) {
                /* Configuration update command failed */
                ogs_warn("[%s] Configuration update failed. Stop",
                        amf_ue->supi);
                CLEAR_AMF_UE_TIMER(amf_ue->t3555);

            } else {
                amf_ue->t3555.retry_count++;

                /*
                 * If t3555 is timeout, the saved pkbuf is used.
                 * In this case, ack should be set to 1 for timer expiration
                 */
                r = nas_5gs_send_configuration_update_command(amf_ue, NULL);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_T3570:
            if (amf_ue->t3570.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3570)->max_count) {
                ogs_warn("Retransmission of Identity-Request failed. "
                        "Stop retransmission");
                CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
            } else {
                amf_ue->t3570.retry_count++;
                r = nas_5gs_send_identity_request(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case AMF_TIMER_MOBILE_REACHABLE:

            /*
             * TS 24.501
             * 5.3.7 Handling of the periodic registration update timer and
             *
             * Upon expiry of the mobile reachable timer the network shall
             * start the implicit de-registration timer over 3GPP access.
             * The default value of the implicit de-registration timer over
             * 3GPP access is 4 minutes greater than the value of timer T3512.
             */

            ogs_warn("[%s] Mobile Reachable Timer Expired", amf_ue->supi);

            ogs_list_for_each(&amf_ue->sess_list, sess) {
                if (sess->paging.ongoing == true &&
                    sess->paging.n1n2_failure_txf_notif_uri != NULL) {
                    ogs_assert(true ==
                        amf_sbi_send_n1_n2_failure_notify(
                            sess,
                            OpenAPI_n1_n2_message_transfer_cause_UE_NOT_REACHABLE_FOR_SESSION));
                }
            }

            /* Stop Paging */
            AMF_UE_CLEAR_PAGING_INFO(amf_ue);
            AMF_UE_CLEAR_N2_TRANSFER(
                    amf_ue, pdu_session_resource_setup_request);
            AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
            CLEAR_AMF_UE_TIMER(amf_ue->t3513);

            ogs_timer_start(amf_ue->implicit_deregistration.timer,
                    ogs_time_from_sec(amf_self()->time.t3512.value + 240));
            break;

        case AMF_TIMER_IMPLICIT_DEREGISTRATION:

            /*
             * TS 24.501
             * 5.3.7 Handling of the periodic registration update timer and
             *
             * If the implicit de-registration timer expires before the UE
             * contacts the network, the network shall implicitly de-register
             * the UE.
             *
             * TS 23.502
             * 4.2.2.3.3 Network-initiated Deregistration
             *
             * The AMF does not send the Deregistration Request message
             * to the UE for Implicit Deregistration.
             */

            ogs_info("[%s] Do Network-initiated De-register UE", amf_ue->supi);

            state = AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED;

            if (UDM_SDM_SUBSCRIBED(amf_ue)) {
                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_nudm_sdm, NULL,
                        amf_nudm_sdm_build_subscription_delete,
                        amf_ue, state, NULL);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot unsubscribe from UDM SDM [%d]",
                            amf_ue->id, r);
            } else if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_npcf_am_policy_control, NULL,
                    amf_npcf_am_policy_control_build_delete,
                    amf_ue, state, NULL);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot delete PCF AM policy association [%d]",
                            amf_ue->id, r);
            }
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
        }
        break;

    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);
        state = e->h.sbi.state;

        xact_count = amf_sess_xact_count(amf_ue);

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)
                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_registered()
                     *
                     * - AMF_UE_INITIATED_DE_REGISTERED
                     * 1. PDU session establishment request
                     * 2. PDUSessionResourceSetupRequest +
                     *    PDU session establishment accept
                     * 3. PDUSessionResourceSetupResponse
                     * 4. Authentication Result Removal
                     * 5. AM_Policy_Association_Termination
                     * 6. Deregistration request
                     * 7. UEContextReleaseCommand
                     * 8. UEContextReleaseComplete
                     *
                     * - AMF_RELEASE_SM_CONTEXT_NO_STATE
                     * 1. PDU session release request
                     * 2. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 3. PDUSessionResourceReleaseREsponse
                     * 4. PDU session release complete
                     * 5. Authentication Result Removal
                     * 6. AM_Policy_Association_Termination
                     * 7. Deregistration request
                     * 8. UEContextReleaseCommand
                     * 9. UEContextReleaseComplete
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    CLEAR_5G_AKA_CONFIRMATION(amf_ue);

                    if (state == AMF_RELEASE_SM_CONTEXT_NO_STATE ||
                        state == AMF_UE_INITIATED_DE_REGISTERED) {

                        if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                            r = amf_ue_sbi_discover_and_send(
                                    OpenAPI_service_name_npcf_am_policy_control,
                                    NULL,
                                    amf_npcf_am_policy_control_build_delete,
                                    amf_ue, state, NULL);
                            if (r != OGS_OK)
                                ogs_error("[UE:%d] Cannot delete PCF AM policy association [%d]",
                                        amf_ue->id, r);
                        } else {
                            r = nas_5gs_send_de_registration_accept(amf_ue);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                        }

                    } else if (state ==
                            AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                               state ==
                            AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {

                        memset(&param, 0, sizeof(param));
                        param.ue_location = true;
                        param.ue_timezone = true;

                        r = amf_sbi_send_release_all_sessions(
                                NULL, amf_ue, state, &param);
                        if (r != OGS_OK)
                            ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                    amf_ue->id, r);

                        if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                            amf_sess_xact_count(amf_ue) == xact_count) {

                            if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_npcf_am_policy_control,
                                        NULL,
                                        amf_npcf_am_policy_control_build_delete,
                                        amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete PCF "
                                            "AM policy association [%d]", amf_ue->id, r);
                            }
                        }
                    }
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA)
            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION)
            CASE(OGS_SBI_RESOURCE_NAME_EAP_SESSION)
                ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            /*
             * A combined SDM response (dataset-names) has no resource
             * component[1] and is only handled in
             * gmm_state_initial_context_setup(). Arriving here means the
             * UE state has changed since the request was sent; ignore it
             * instead of asserting in the SWITCH DEFAULT below.
             */
            if (!sbi_message->h.resource.component[1]) {
                ogs_warn("[%s] Ignore late dataset-names response "
                        "[%d] in (%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method);
                break;
            }
            if ((sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)) {
                ogs_error("[%s] HTTP response error [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SMF_SELECT_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXT_IN_SMF_DATA)
                ogs_error("[%s] Ignore SBI message [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_registered()
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    if (state ==
                            AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                        state ==
                            AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {
                        UDM_SDM_CLEAR(amf_ue);

                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_uecm, NULL,
                                amf_nudm_uecm_build_registration_delete,
                                amf_ue, state, NULL);
                        if (r != OGS_OK)
                            ogs_error("[UE:%d] Cannot deregister UE from UDM [%d]",
                                    amf_ue->id, r);
                    } else if (state == AMF_UE_INITIATED_DE_REGISTERED) {
/*
 * Issues: #4209
 *
 * gmm_state_registered()
 *
 * Ignore SDM subscription DELETE response.
 *
 * In some scenarios, a DELETE response for SDM_SUBSCRIPTIONS may arrive
 * while the AMF is already handling a subsequent Registration Request
 * (Integrity Protected). In this code path, the DELETE response is not
 * relevant and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                        ogs_warn("[%s] Ignoring SDM_SUBSCRIPTIONS DELETE "
                                "response [%d] in (%s:%s)",
                                amf_ue->supi, sbi_message->res_status,
                                sbi_message->h.method,
                                sbi_message->h.resource.component[1]);

                        UDM_SDM_CLEAR(amf_ue);
                    } else {
                        ogs_fatal("[%s:%d] Invalid state [%d] in (%s:%s)",
                                amf_ue->supi, state, sbi_message->res_status,
                                sbi_message->h.method,
                                sbi_message->h.resource.component[1]);
                        ogs_assert_if_reached();
                    }
                    break;
                DEFAULT
                    ogs_error("[%s] Ignore invalid HTTP method [%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                END
                break;

            DEFAULT
                ogs_fatal("[%s] Invalid resource name [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:
            if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                ogs_error("[%s] HTTP response error [%d]",
                        amf_ue->supi, sbi_message->res_status);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PATCH)
                    SWITCH(sbi_message->h.resource.component[2])
                    CASE(OGS_SBI_RESOURCE_NAME_AMF_3GPP_ACCESS)
                    /*
                     * gmm_state_registered()
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                        if (state ==
                                AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED ||
                            state ==
                                AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {

                            if (CHECK_5G_AKA_CONFIRMATION(amf_ue)) {
                                r = amf_ue_sbi_discover_and_send(
                                        OpenAPI_service_name_nausf_auth,
                                        NULL,
                                        amf_nausf_auth_build_authenticate_delete,
                                        amf_ue, state, NULL);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot delete AUSF "
                                            "authentication context [%d]", amf_ue->id, r);

                            } else {
                                memset(&param, 0, sizeof(param));
                                param.ue_location = true;
                                param.ue_timezone = true;

                                r = amf_sbi_send_release_all_sessions(
                                        NULL, amf_ue, state, &param);
                                if (r != OGS_OK)
                                    ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                            amf_ue->id, r);

                                if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                                    amf_sess_xact_count(amf_ue) == xact_count) {

                                    if (PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                                        r = amf_ue_sbi_discover_and_send(
                                                OpenAPI_service_name_npcf_am_policy_control,
                                                NULL,
                                                amf_npcf_am_policy_control_build_delete,
                                                amf_ue, state, NULL);
                                        if (r != OGS_OK)
                                            ogs_error("[UE:%d] Cannot delete PCF "
                                                    "AM policy association [%d]", amf_ue->id, r);
                                    }
                                }
                            }
                        } else if (state == AMF_UE_INITIATED_DE_REGISTERED) {
/*
 * Issues: #5029
 *
 * gmm_state_registered()
 *
 * Ignore UECM registration PATCH response.
 *
 * The PATCH was sent by a UE-initiated De-registration in
 * gmm_state_de_registered(). If a new Registration Request for the same
 * UE completes before the response arrives, the response is no longer
 * relevant to the current registration.
 */
                            ogs_warn("[%s] Ignoring UECM REGISTRATIONS PATCH "
                                    "response [%d] in (%s:%s)",
                                    amf_ue->supi, sbi_message->res_status,
                                    sbi_message->h.method,
                                    sbi_message->h.resource.component[1]);
                        } else {
                            ogs_fatal("Invalid state [%d]", state);
                            ogs_assert_if_reached();
                        }
                        break;
                    DEFAULT
                        ogs_warn("Ignoring invalid resource name [%s]",
                                 sbi_message->h.resource.component[2]);
                    END
                    break;

                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_POLICIES)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    if (sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_CREATED) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;

                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /*
                     * gmm_state_registered()
                     *
                     * - AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED
                     * 1. Implicit Timer Expiration
                     * 2. UDM_SDM_Unsubscribe
                     * 3. UDM_UECM_Deregisration
                     * 4. PDU session release request
                     * 5. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 6. PDUSessionResourceReleaseResponse
                     * 7. Authentication Result Removal
                     * 8. AM_Policy_Association_Termination
                     *
                     * - AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED
                     * 1. UDM_UECM_DeregistrationNotification
                     * 2. Deregistration request
                     * 3. UDM_SDM_Unsubscribe
                     * 4. UDM_UECM_Deregisration
                     * 5. PDU session release request
                     * 6. PDUSessionResourceReleaseCommand +
                     *    PDU session release command
                     * 7. PDUSessionResourceReleaseResponse
                     * 8. Authentication Result Removal
                     * 9. AM_Policy_Association_Termination
                     * 10.Deregistration accept
                     * 11.Signalling Connecion Release
                     */
                    if (state == AMF_NETWORK_INITIATED_IMPLICIT_DE_REGISTERED) {
                        ogs_warn("[%s] Implicit De-registered", amf_ue->supi);
                        OGS_FSM_TRAN(&amf_ue->sm,
                                &gmm_state_ue_context_will_remove);

                    } else if (state ==
                            AMF_NETWORK_INITIATED_EXPLICIT_DE_REGISTERED) {
                        ogs_warn("[%s] Explicit De-registered", amf_ue->supi);

                        amf_ue->explict_de_registered.sbi_done = true;

                        if (amf_ue->explict_de_registered.n1_done == true) {
                            r = ngap_send_ran_ue_context_release_command(
                                    ran_ue_find_by_id(amf_ue->ran_ue_id),
                                    NGAP_Cause_PR_misc,
                                    NGAP_CauseMisc_om_intervention,
                                    NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                        }

                    } else if (state == AMF_UE_INITIATED_DE_REGISTERED) {
                        /* Re-registration completed before the old PCF DELETE
                         * response arrived. Preserve the current association. */
                        ogs_warn("[%s] Ignoring stale AM policy DELETE "
                                "response [%d]", amf_ue->supi,
                                sbi_message->res_status);
                    } else {
                        ogs_fatal("Invalid state [%d]", state);
                        ogs_assert_if_reached();
                    }
                    break;

                DEFAULT
                    ogs_error("Unknown method [%s]", sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER)

                    r = OGS_ERROR;

                    if (sbi_message->res_status == OGS_SBI_HTTP_STATUS_OK) {
                        amf_ue->amf_ue_context_transfer_state =
                            UE_CONTEXT_TRANSFER_NEW_AMF_STATE;
                        r = amf_namf_comm_handle_ue_context_transfer_response(
                                sbi_message, amf_ue);
                        if (r != OGS_OK) {
                            ogs_error("failed to handle "
                                    "UE_CONTEXT_TRANSFER response");
                            amf_ue->amf_ue_context_transfer_state =
                                UE_CONTEXT_INITIAL_STATE;
                        }
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                        amf_ue->amf_ue_context_transfer_state =
                            UE_CONTEXT_INITIAL_STATE;
                    }

                    if (r != OGS_OK) {
                        if (!(AMF_UE_HAVE_SUCI(amf_ue) ||
                                AMF_UE_HAVE_SUPI(amf_ue))) {
                            CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                            r = nas_5gs_send_identity_request(amf_ue);
                            ogs_expect(r == OGS_OK);
                            ogs_assert(r != OGS_ERROR);
                            break;
                        }
                    }

                    xact_count = amf_sess_xact_count(amf_ue);

                    memset(&param, 0, sizeof(param));
                    param.ue_location = true;
                    param.ue_timezone = true;

                    r = amf_sbi_send_release_all_sessions(
                            ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                            AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
                    if (r != OGS_OK)
                        ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                amf_ue->id, r);

                    if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                        amf_sess_xact_count(amf_ue) == xact_count) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nausf_auth, NULL,
                                amf_nausf_auth_build_authenticate,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK) {
                            ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                                    amf_ue->id, r);
                            break;
                        }
                    }

                    OGS_FSM_TRAN(s, &gmm_state_authentication);
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();
        }
        break;

    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
    }
}

static void common_register_state(ogs_fsm_t *s, amf_event_t *e,
        gmm_common_state_e state)
{
    int r, xact_count = 0;
    ogs_nas_5gmm_cause_t gmm_cause;

    amf_ue_t *amf_ue = NULL;
    amf_ue_t *suci_owner = NULL;
    ran_ue_t *ran_ue = NULL;
    amf_sess_t *sess = NULL;
    ogs_nas_5gs_message_t *nas_message = NULL;
    ogs_nas_security_header_type_t h;
    ogs_nas_de_registration_type_t *de_registration_type = NULL;

    amf_nsmf_pdusession_sm_context_param_t param;

    ogs_assert(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    /* If transition is from REGISTERED, allow restoration */
    if (state == GMM_COMMON_STATE_REGISTERED) {
        amf_ue->can_restore_context = 1;
        amf_ue_save_memento(amf_ue, &amf_ue->memento);
    } else if (state == GMM_COMMON_STATE_DEREGISTERED) {
        /* Transition from de-registered: do not restore */
        amf_ue->can_restore_context = 0;
    } else
        ogs_assert_if_reached();

    switch (e->h.id) {
    case AMF_EVENT_5GMM_MESSAGE:
        nas_message = e->nas.message;
        ogs_assert(nas_message);

        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("No NG Context SUPI[%s] NAS-Type[%d] "
                    "RAN-UE-ID[%d:%p]",
                    amf_ue->supi, nas_message->gmm.h.message_type,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));
            ogs_assert(e->pkbuf);
            ogs_log_hexdump(OGS_LOG_ERROR, e->pkbuf->data, e->pkbuf->len);
            break;
        }

        h.type = e->nas.type;

        xact_count = amf_sess_xact_count(amf_ue);

        switch (nas_message->gmm.h.message_type) {
        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            /*
             * TS 24.501 4.4.4.3: once the secure exchange of NAS messages is
             * established on the connection, discard one in an Uplink NAS
             * Transport that is not integrity protected or that fails the
             * integrity check, as DEREGISTRATION REQUEST below.
             */
            if (amf_ue->integrity_verified &&
                e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_warn("[%s] Discard unverified Registration request",
                        amf_ue->supi);
                break;
            }

            amf_ue->registration_session_release_after_authentication = false;
            ogs_info("Registration request");
            gmm_cause = gmm_handle_registration_request(
                    amf_ue, h, e->ngap.code,
                    &nas_message->gmm.registration_request);

            switch (amf_ue->nas.registration.value) {
            case OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL:
                amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_RM_REG_INIT_REQ);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_MOBILITY_UPDATING:
                amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_RM_REG_MOB_REQ);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_PERIODIC_UPDATING:
                amf_metrics_inst_global_inc(
                        AMF_METR_GLOB_CTR_RM_REG_PERIOD_REQ);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_EMERGENCY:
                amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_RM_REG_EMERG_REQ);
                break;
            default:
                ogs_error("Unknown reg_type[%d]",
                        amf_ue->nas.registration.value);
            }

            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("gmm_handle_registration_request() failed [%d]",
                            gmm_cause);
                r = nas_5gs_send_registration_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            if (gmm_registration_request_from_old_amf(amf_ue,
                        &nas_message->gmm.registration_request) == true) {
                /* Send UE context transfer to old AMF */
                ogs_sbi_discovery_option_t *discovery_option = NULL;
                ogs_guami_t guami;

                amf_ue->amf_ue_context_transfer_state =
                    UE_CONTEXT_INITIAL_STATE;

                discovery_option = ogs_sbi_discovery_option_new();
                ogs_assert(discovery_option);

                /* Configure Home PLMN ID */
                ogs_nas_to_plmn_id(
                        &amf_ue->home_plmn_id, &amf_ue->old_guti.nas_plmn_id);

                memcpy(&guami.plmn_id, &amf_ue->home_plmn_id,
                        sizeof(ogs_plmn_id_t));
                memcpy(&guami.amf_id, &amf_ue->old_guti.amf_id,
                        sizeof(ogs_amf_id_t));

                ogs_sbi_discovery_option_set_guami(discovery_option, &guami);

                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_namf_comm, discovery_option,
                        amf_namf_comm_build_ue_context_transfer,
                        amf_ue, state, nas_message);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot request UE context from old AMF [%d]",
                            amf_ue->id, r);
                break;
            }

            if (!(AMF_UE_HAVE_SUCI(amf_ue) || AMF_UE_HAVE_SUPI(amf_ue))) {
                CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                r = nas_5gs_send_identity_request(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                break;
            }

            if (h.integrity_protected && SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                amf_ue->can_restore_context = false;

                /*
                 * If the OLD RAN_UE is being maintained in AMF-UE Context,
                 * it deletes the NG Context after exchanging
                 * the UEContextReleaseCommand/Complete with the gNB
                 */
                CLEAR_NG_CONTEXT(amf_ue);

                gmm_cause = gmm_handle_registration_update(
                        ran_ue, amf_ue, &nas_message->gmm.registration_request);
                if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                    ogs_error("[%s] gmm_handle_registration_update() "
                                "failed [%d]", amf_ue->suci, gmm_cause);
                    r = nas_5gs_send_registration_reject(
                            ran_ue, amf_ue, gmm_cause);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                    AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                    break;
                }

                if (amf_sess_xact_count(amf_ue) == xact_count) {

                    if (amf_update_allowed_nssai(amf_ue) == false) {
                        ogs_error("No Allowed-NSSAI");
                        r = nas_5gs_send_gmm_reject(
                                ran_ue, amf_ue,
                                OGS_5GMM_CAUSE_NO_NETWORK_SLICES_AVAILABLE);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                        AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                        break;
                    }

                    if (!UDM_SDM_SUBSCRIBED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_nudm_uecm, NULL,
                                amf_nudm_uecm_build_registration,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK) {
                            ogs_error("[UE:%d] Cannot register UE with UDM [%d]",
                                    amf_ue->id, r);
                            break;
                        }
                        OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                        break;
                    } else if (!PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_npcf_am_policy_control,
                                NULL,
                                amf_npcf_am_policy_control_build_create,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK) {
                            ogs_error("[UE:%d] Cannot create PCF AM policy association [%d]",
                                    amf_ue->id, r);
                            break;
                        }
                        OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                        break;
                    }

                    CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                    r = nas_5gs_send_registration_accept(amf_ue);
                    if (r != OGS_OK)
                        ogs_error("[%s] Cannot send Registration Accept",
                                amf_ue->supi);
                }

                if (amf_ue->next.m_tmsi)
                    OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                else
                    OGS_FSM_TRAN(s, &gmm_state_registered);

            } else {
                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_nausf_auth, NULL,
                        amf_nausf_auth_build_authenticate,
                        amf_ue, 0, NULL);
                if (r != OGS_OK) {
                    ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                            amf_ue->id, r);
                    break;
                }

                amf_ue->registration_session_release_after_authentication = true;
                OGS_FSM_TRAN(s, &gmm_state_authentication);
            }
            break;

        case OGS_NAS_5GS_SERVICE_REQUEST:
            /* TS 24.501 4.4.4.3: discard it, as REGISTRATION REQUEST above */
            if (e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_warn("[%s] Discard unverified Service request",
                        amf_ue->supi);
                break;
            }

            ogs_info("Service request");

            if (state != GMM_COMMON_STATE_REGISTERED) {
                ogs_info("[%s] Handling service request failed "
                        "[Not registered]", amf_ue->suci);
                r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                    OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK
                    );
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            gmm_cause = gmm_handle_service_request(
                    amf_ue, h, e->ngap.code, &nas_message->gmm.service_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_service_request() failed [%d]",
                            amf_ue->suci, gmm_cause);
                r = nas_5gs_send_service_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            if (!AMF_UE_HAVE_SUCI(amf_ue)) {
                ogs_info("Service request : Unknown UE");
                r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                    OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK
                    );
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            if (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                ogs_error("No Security Context");
                r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                    OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK
                    );
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /*
             * If the OLD RAN_UE is being maintained in AMF-UE Context,
             * it deletes the NG Context after exchanging
             * the UEContextReleaseCommand/Complete with the gNB
             */
            CLEAR_NG_CONTEXT(amf_ue);

            gmm_cause = gmm_handle_service_update(
                    ran_ue, amf_ue, &nas_message->gmm.service_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_service_update() failed [%d]",
                            amf_ue->suci, gmm_cause);
                r = nas_5gs_send_service_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            OGS_FSM_TRAN(s, gmm_state_registered);
            break;

        case OGS_NAS_5GS_IDENTITY_RESPONSE:
            if (amf_ue->nas.message_type == 0) {
                ogs_warn("No Received NAS message");
                r = ngap_send_error_indication2(
                        ran_ue,
                        NGAP_Cause_PR_protocol,
                        NGAP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /*
             * TS 24.501 5.4.3.2: the AMF sends IDENTITY REQUEST only for a
             * UE whose SUCI and SUPI it does not have.  A response from a
             * UE with either answers no request (7.4); ignore it instead of
             * relabelling this context with the SUCI in the message.
             */
            if (AMF_UE_HAVE_SUCI(amf_ue) || AMF_UE_HAVE_SUPI(amf_ue)) {
                ogs_error("[%s] Unexpected Identity response",
                        amf_ue->suci ? amf_ue->suci : amf_ue->supi);
                break;
            }

            CLEAR_AMF_UE_TIMER(amf_ue->t3570);

            ogs_info("Identity response");
            gmm_cause = gmm_handle_identity_response(amf_ue,
                    &nas_message->gmm.identity_response);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("gmm_handle_identity_response() "
                            "failed [%d] in type [%d]",
                            gmm_cause, amf_ue->nas.message_type);
                r = nas_5gs_send_gmm_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            if (!AMF_UE_HAVE_SUCI(amf_ue)) {
                ogs_error("No SUCI");
                r = nas_5gs_send_gmm_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /* The Identity Response may be our first chance to match the
             * SUCI. Keep the other connection's authentication intact. */
            suci_owner = amf_ue_find_by_suci(amf_ue->suci);
            if (suci_owner && suci_owner != amf_ue &&
                OGS_FSM_CHECK(&suci_owner->sm, gmm_state_authentication) &&
                CM_CONNECTED(suci_owner)) {
                ogs_warn("[UE:%d] Stop registration after Identity Response "
                        "while UE [%d] is authenticating on another connection",
                        amf_ue->id, suci_owner->id);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            memset(&param, 0, sizeof(param));
            param.ue_location = true;
            param.ue_timezone = true;

            /* Count only releases sent for this UE. A different SUPI
             * owner keeps its sessions throughout authentication. */
            xact_count = amf_sess_xact_count(amf_ue);
            r = amf_sbi_send_release_all_sessions(
                    ran_ue, amf_ue, AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
            if (r != OGS_OK)
                ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                        amf_ue->id, r);

            if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                amf_sess_xact_count(amf_ue) == xact_count) {
                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_nausf_auth, NULL,
                        amf_nausf_auth_build_authenticate,
                        amf_ue, 0, NULL);
                if (r != OGS_OK) {
                    ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                            amf_ue->id, r);
                    break;
                }
            }

            /* Sessions inherited at Security Mode Complete are released
             * during registration, after the optional equipment check. */
            amf_ue->registration_session_release_after_authentication = true;

            OGS_FSM_TRAN(s, &gmm_state_authentication);
            break;

        case OGS_NAS_5GS_5GMM_STATUS:
            ogs_warn("[%s] 5GMM STATUS : Cause[%d]",
                    amf_ue->suci, nas_message->gmm.gmm_status.gmm_cause);
            break;

        case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
            ogs_info("[%s] Deregistration request", amf_ue->supi);

            de_registration_type = &nas_message->gmm.
                deregistration_request_from_ue.de_registration_type;
            if (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue) ||
                !gmm_check_ngksi(amf_ue, de_registration_type->tsc,
                    de_registration_type->ksi)) {
                ogs_error("No Security Context");
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /*
             * If the OLD RAN_UE is being maintained in AMF-UE Context,
             * it deletes the NG Context after exchanging
             * the UEContextReleaseCommand/Complete with the gNB
             */
            CLEAR_NG_CONTEXT(amf_ue);

            gmm_handle_deregistration_request(
                    amf_ue, &nas_message->gmm.deregistration_request_from_ue);
            OGS_FSM_TRAN(s, &gmm_state_de_registered);
            break;

        case OGS_NAS_5GS_DEREGISTRATION_ACCEPT_TO_UE:
            /* TS 24.501 4.4.4.3: discard it, as DEREGISTRATION REQUEST above */
            if (state == GMM_COMMON_STATE_REGISTERED &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_error("No Security Context");
                break;
            }

            ogs_info("[%s] Deregistration accept", amf_ue->supi);
            CLEAR_AMF_UE_TIMER(amf_ue->t3522);

            amf_ue->explict_de_registered.n1_done = true;

            if (amf_ue->explict_de_registered.sbi_done == true) {
                r = ngap_send_ran_ue_context_release_command(ran_ue,
                        NGAP_Cause_PR_misc, NGAP_CauseMisc_om_intervention,
                        NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;

        case OGS_NAS_5GS_CONFIGURATION_UPDATE_COMPLETE:
            /* TS 24.501 4.4.4.3: no exception for this message; discard it */
            if (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                ogs_error("No Security Context");
                break;
            }

            ogs_info("[%s] Configuration update complete", amf_ue->supi);

            amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_MM_CONF_UPDATE_SUCC);

            /*
             * TS24.501
             * 5.3.3 Temporary identities
             *
             * The AMF shall assign a new 5G-GUTI for a particular UE:
             *
             * a) during a successful initial registration procedure;
             * b) during a successful registration procedure
             *    for mobility registration update; and
             * c) after a successful service request procedure invoked
             *    as a response to a paging request from the network and
             *    before the release of the N1 NAS signalling connection
             *    as specified in subclause 5.4.4.1.
             *
             * The AMF should assign a new 5G-GUTI for a particular UE
             * during a successful registration procedure
             * for periodic registration update.
             *
             * The AMF may assign a new 5G-GUTI at any time for a particular UE
             * by performing the generic UE configuration update procedure.
             */
            if (amf_ue->next.m_tmsi) {
                amf_ue_confirm_guti(amf_ue);
            } else {
                ogs_info("[%s] No GUTI allocated", amf_ue->supi);
            }

            CLEAR_AMF_UE_TIMER(amf_ue->t3555);
            break;

        case OGS_NAS_5GS_UL_NAS_TRANSPORT:
            if (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                ogs_error("No Security Context");
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            gmm_handle_ul_nas_transport(
                    ran_ue, amf_ue, &nas_message->gmm.ul_nas_transport);
            break;

        case OGS_NAS_5GS_REGISTRATION_COMPLETE:
            ogs_error("[%s] Registration complete in INVALID-STATE",
                        amf_ue->supi);
            break;

        default:
            ogs_error("Unknown message [%d]", nas_message->gmm.h.message_type);
        }
        break;

    default:
        ogs_fatal("Unknown event[%s]", amf_event_get_name(e));
        ogs_assert_if_reached();
    }
}

/* Report the old challenge before requesting another vector. The report
 * outcome does not change whether the original NAS procedure can retry. */
static void finish_authentication_failure(ogs_fsm_t *s, amf_ue_t *amf_ue,
        int state)
{
    int r;

    if (state == AMF_AUTH_FAILURE_RESYNC || state == AMF_AUTH_FAILURE_RETRY) {
        r = amf_ue_sbi_discover_and_send(
                OpenAPI_service_name_nausf_auth, NULL,
                amf_nausf_auth_build_authenticate, amf_ue, 0,
                state == AMF_AUTH_FAILURE_RESYNC ?
                    amf_ue->confirmation_for_5g_aka.auts : NULL);
        if (r == OGS_OK)
            return;
        ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                amf_ue->id, r);

        /* The SBI sender already attempted the NAS reject for the new POST. */
    } else {
        r = nas_5gs_send_authentication_reject(amf_ue);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
    }
    AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
}

static void report_authentication_failure(ogs_fsm_t *s, amf_ue_t *amf_ue,
        int state)
{
    int r;

    CLEAR_AMF_UE_TIMER(amf_ue->t3560);
    r = amf_ue_sbi_discover_and_send(
            OpenAPI_service_name_nausf_auth, NULL,
            amf_nausf_auth_build_authenticate_confirmation,
            amf_ue, state, NULL);
    /* The request owns its URI. The AUSF may now release this resource. */
    CLEAR_5G_AKA_PENDING(amf_ue);
    if (r != OGS_OK) {
        ogs_error("[UE:%d] Cannot report authentication failure to AUSF [%d]",
                amf_ue->id, r);
        finish_authentication_failure(s, amf_ue, state);
    }
}

/*
 * TS 24.501 4.4.4.3, NOTE 2: a plain Deregistration can cancel a first
 * Registration before secure NAS exchange. Protect a verified connection
 * even if a new challenge has cleared the NAS security context.
 */
static bool deregistration_requires_integrity(const amf_ue_t *amf_ue)
{
    amf_ue_t *owner;

    if (amf_ue->integrity_verified || amf_ue->can_restore_context)
        return true;

    /* GMM waits for 5G-EIR in security mode, before initial context setup. */
    if (amf_ue->eir_check_pending ||
        OGS_FSM_CHECK(&amf_ue->sm, gmm_state_initial_context_setup))
        return true;

    /* Before AKA we may only know the SUCI. Afterwards, a different
     * SUCI can still resolve to the serving UE's SUPI. */
    if (AMF_UE_HAVE_SUPI(amf_ue)) {
        owner = amf_ue_find_by_supi(amf_ue->supi);
        if (owner && owner != amf_ue)
            return true;
    }
    if (!AMF_UE_HAVE_SUCI(amf_ue))
        return false;

    owner = amf_ue_find_by_suci(amf_ue->suci);
    return owner && owner != amf_ue;
}

static bool check_deregistration_request(const amf_ue_t *amf_ue,
        ogs_nas_security_header_type_t h, const ogs_nas_5gs_message_t *message)
{
    const ogs_nas_de_registration_type_t *type =
        &message->gmm.deregistration_request_from_ue.de_registration_type;

    if (!h.integrity_protected && deregistration_requires_integrity(amf_ue))
        return false;

    /* Without a valid security context, only a plain cancellation is possible. */
    if (!SECURITY_CONTEXT_IS_VALID(amf_ue))
        return !h.integrity_protected;

    return gmm_check_ngksi(amf_ue, type->tsc, type->ksi);
}

void gmm_state_authentication(ogs_fsm_t *s, amf_event_t *e)
{
    int r, rv, failure_state;
    ogs_nas_5gmm_cause_t gmm_cause;

    amf_ue_t *amf_ue = NULL;
    ran_ue_t *ran_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_nas_5gs_message_t *nas_message = NULL;
    ogs_nas_security_header_type_t h;

    ogs_nas_5gs_authentication_failure_t *authentication_failure = NULL;
    ogs_nas_authentication_failure_parameter_t
        *authentication_failure_parameter = NULL;

    ogs_sbi_message_t *sbi_message = NULL;

    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        amf_ue->auth_synch_fail_count = 0;
        amf_ue->auth_ngksi_fail_count = 0;
        break;
    case OGS_FSM_EXIT_SIG:
        amf_ue_cancel_auth_xact(amf_ue);
        CLEAR_5G_AKA_PENDING(amf_ue);
        break;
    case AMF_EVENT_5GMM_AUTH_FAILURE_REPORT_TIMEOUT:
        finish_authentication_failure(s, amf_ue, e->h.sbi.state);
        break;
    case AMF_EVENT_5GMM_MESSAGE:
        nas_message = e->nas.message;
        ogs_assert(nas_message);

        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("No NG Context SUPI[%s] NAS-Type[%d] "
                    "RAN-UE-ID[%d:%p]",
                    amf_ue->supi, nas_message->gmm.h.message_type,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));
            ogs_assert(e->pkbuf);
            ogs_log_hexdump(OGS_LOG_ERROR, e->pkbuf->data, e->pkbuf->len);
            break;
        }

        h.type = e->nas.type;

        /* While the vector POST or confirmation PUT is pending, no NAS
         * response can confirm a challenge (Issue #5028). */
        if ((nas_message->gmm.h.message_type == OGS_NAS_5GS_AUTHENTICATION_RESPONSE ||
             nas_message->gmm.h.message_type == OGS_NAS_5GS_AUTHENTICATION_FAILURE) &&
            (!amf_ue->confirmation_for_5g_aka.pending_uri ||
             amf_ue->confirmation_for_5g_aka.xact_id)) {
            ogs_warn("[%s] No outstanding authentication challenge", amf_ue->suci);
            break;
        }

        switch (nas_message->gmm.h.message_type) {
        case OGS_NAS_5GS_AUTHENTICATION_RESPONSE:

            rv = gmm_handle_authentication_response(
                    amf_ue, &nas_message->gmm.authentication_response);

            if (rv != OGS_OK) {
                ogs_warn("gmm_handle_authentication_response() failed");
                report_authentication_failure(
                        s, amf_ue, AMF_AUTH_FAILURE_REJECT);
                break;
            }

            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_nausf_auth, NULL,
                    amf_nausf_auth_build_authenticate_confirmation,
                    amf_ue, 0, amf_ue->xres_star);
            if (r != OGS_OK) {
                ogs_error("[UE:%d] Cannot send authentication confirmation to AUSF [%d]",
                        amf_ue->id, r);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
            }
            break;

        case OGS_NAS_5GS_AUTHENTICATION_FAILURE:
            authentication_failure = &nas_message->gmm.authentication_failure;
            ogs_assert(authentication_failure);
            authentication_failure_parameter = &authentication_failure->
                authentication_failure_parameter;
            ogs_assert(authentication_failure_parameter);

            ogs_warn("[%s] Authentication failure [%d]", amf_ue->suci,
                    authentication_failure->gmm_cause);

            amf_metrics_inst_by_cause_add(authentication_failure->gmm_cause,
                    AMF_METR_CTR_AMF_AUTH_FAIL, 1);

            failure_state = AMF_AUTH_FAILURE_REJECT;

            switch (authentication_failure->gmm_cause) {
            case OGS_5GMM_CAUSE_MAC_FAILURE:
                ogs_warn("Authentication failure(MAC failure)");
                break;

            case OGS_5GMM_CAUSE_NON_5G_AUTHENTICATION_UNACCEPTABLE:
                ogs_error("Authentication failure"
                        "(Non-5GS authentication unacceptable)");
                break;

            case OGS_5GMM_CAUSE_NGKSI_ALREADY_IN_USE:
                ogs_warn("[%s] Authentication failure"
                        "(ngKSI already in use[count=%d])",
                        amf_ue->suci, amf_ue->auth_ngksi_fail_count);

                amf_ue->auth_ngksi_fail_count++;

                if (amf_ue->auth_ngksi_fail_count >= 2) {
                    ogs_warn("[%s] Too many ngKSI authentication failures, "
                            "sending AUTHENTICATION REJECT", amf_ue->suci);
                    break;
                }

                failure_state = AMF_AUTH_FAILURE_RETRY;
                break;

            case OGS_5GMM_CAUSE_SYNCH_FAILURE:
                ogs_warn("[%s] Authentication failure(Synch failure[count=%d])",
                        amf_ue->suci, amf_ue->auth_synch_fail_count);

                amf_ue->auth_synch_fail_count++;

                if (amf_ue->auth_synch_fail_count >= 2) {
                    ogs_warn("[%s] Too many authentication synch failures, "
                            "sending AUTHENTICATION REJECT", amf_ue->suci);
                    break;
                }

                if (authentication_failure_parameter->length != OGS_AUTS_LEN) {
                    ogs_error("Invalid AUTS Length [%d]",
                            authentication_failure_parameter->length);
                    break;
                }
                memcpy(amf_ue->confirmation_for_5g_aka.auts,
                        authentication_failure_parameter->auts, OGS_AUTS_LEN);
                failure_state = AMF_AUTH_FAILURE_RESYNC;
                break;

            default:
                ogs_error("Unknown GMM_CAUSE{%d] in Authentication"
                        " failure",
                        authentication_failure->gmm_cause);
                break;
            }

            report_authentication_failure(s, amf_ue, failure_state);
            break;

        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            ogs_warn("Registration request");
            gmm_cause = gmm_handle_registration_request(
                    amf_ue, h, e->ngap.code,
                    &nas_message->gmm.registration_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_registration_request() failed [%d]",
                            amf_ue->suci, gmm_cause);
                r = nas_5gs_send_registration_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /* Finish reporting the superseded challenge before requesting
             * another vector: the AUSF can reuse the same resource URI. */
            if (amf_ue->confirmation_for_5g_aka.xact_id) {
                ogs_sbi_xact_t *xact = ogs_sbi_xact_find_by_id(
                        amf_ue->confirmation_for_5g_aka.xact_id);
                if (xact && AMF_AUTH_FAILURE_REPORT(xact->state)) {
                    xact->state = AMF_AUTH_FAILURE_RETRY;
                    break;
                }
            } else if (amf_ue->confirmation_for_5g_aka.pending_uri) {
                report_authentication_failure(s, amf_ue, AMF_AUTH_FAILURE_RETRY);
                break;
            }

            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_nausf_auth, NULL,
                    amf_nausf_auth_build_authenticate, amf_ue, 0, NULL);
            if (r != OGS_OK)
                ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                        amf_ue->id, r);
            break;

        case OGS_NAS_5GS_5GMM_STATUS:
            ogs_warn("[%s] 5GMM STATUS : Cause[%d]",
                    amf_ue->suci, nas_message->gmm.gmm_status.gmm_cause);
            break;

        case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
            if (!check_deregistration_request(amf_ue, h, nas_message)) {
                ogs_warn("[UE:%d] Discard unverified Deregistration request "
                        "during authentication", amf_ue->id);
                break;
            }

            ogs_info("[UE:%d] Deregistration request during authentication",
                    amf_ue->id);
            gmm_handle_deregistration_request(
                    amf_ue, &nas_message->gmm.deregistration_request_from_ue);
            OGS_FSM_TRAN(s, &gmm_state_de_registered);
            break;

        default:
            ogs_error("Unknown message[%d]", nas_message->gmm.h.message_type);
            break;
        }
        break;
    case AMF_EVENT_5GMM_TIMER:
        switch (e->h.timer_id) {
        case AMF_TIMER_T3560:
            /* Ignore a queued expiry after the challenge was answered. */
            if (!amf_ue->t3560.pkbuf)
                break;
            if (amf_ue->t3560.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3560)->max_count) {
                ogs_warn("[%s] Retransmission failed. Stop retransmission",
                        amf_ue->suci);
                report_authentication_failure(
                        s, amf_ue, AMF_AUTH_FAILURE_REJECT);
                break;
            } else {
                amf_ue->t3560.retry_count++;
                r = nas_5gs_send_authentication_request(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;
        default:
            ogs_error("[%s] Unknown timer[%s:%d]", amf_ue->suci,
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
            break;
        }
        break;
    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            failure_state = e->h.sbi.state;
            if (AMF_AUTH_FAILURE_REPORT(failure_state)) {
                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK ||
                    !sbi_message->ConfirmationDataResponse ||
                    sbi_message->ConfirmationDataResponse->auth_result !=
                        OpenAPI_auth_result_AUTHENTICATION_FAILURE)
                    ogs_warn("[%s] Unexpected failure confirmation response [%d]",
                            amf_ue->suci, sbi_message->res_status);
                finish_authentication_failure(s, amf_ue, failure_state);
                break;
            }
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)

                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }

                    r = nas_5gs_send_gmm_reject_from_sbi(
                            amf_ue, sbi_message->res_status);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                    AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                    break;
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    rv = amf_nausf_auth_handle_authenticate(
                            amf_ue, sbi_message);
                    if (rv != OGS_OK) {
                        ogs_error("[%s] Cannot handle SBI message",
                                amf_ue->suci);
                        r = nas_5gs_send_authentication_reject(amf_ue);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                        AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                        break;
                    }
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    rv = amf_nausf_auth_handle_authenticate_confirmation(
                            amf_ue, sbi_message);
                    if (rv != OGS_OK) {
                        ogs_error("[%s] Cannot handle SBI message",
                                amf_ue->suci);
                        r = nas_5gs_send_authentication_reject(amf_ue);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                        AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                        break;
                    } else {
                        amf_ue->selected_int_algorithm =
                            amf_selected_int_algorithm(amf_ue);
                        amf_ue->selected_enc_algorithm =
                            amf_selected_enc_algorithm(amf_ue);

                        if (amf_ue->selected_int_algorithm ==
                                OGS_NAS_SECURITY_ALGORITHMS_EIA0) {
                            ogs_error("Encrypt[0x%x] can be skipped "
                                "with NEA0, but Integrity[0x%x] cannot be "
                                "bypassed with NIA0",
                                amf_ue->selected_enc_algorithm,
                                amf_ue->selected_int_algorithm);
                            AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                            break;
                        }

                        OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_security_mode);
                    }
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:
            if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT &&
                sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                ogs_error("[%s] HTTP response error [%d]",
                        amf_ue->supi, sbi_message->res_status);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    /*
                     * Issue #2733
                     *
                     * We need to ignore this message in this state.
                     */
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PATCH)
                    /*
                     * Issue #4074
                     *
                     * We need to ignore this message in this state.
                     */
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            /*
             * A combined SDM response (dataset-names) has no resource
             * component[1] and is only handled in
             * gmm_state_initial_context_setup(). Arriving here means the
             * UE state has changed since the request was sent; ignore it
             * instead of asserting in the SWITCH DEFAULT below.
             */
            if (!sbi_message->h.resource.component[1]) {
                ogs_warn("[%s] Ignore late dataset-names response "
                        "[%d] in (%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method);
                break;
            }
            if ((sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)) {
                ogs_error("[%s] HTTP response error [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SMF_SELECT_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXT_IN_SMF_DATA)
                ogs_error("[%s] Ignore SBI message [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
/*
 * Issues: #4209
 *
 * gmm_state_authentication()
 *
 * Ignore SDM subscription DELETE response.
 *
 * In some scenarios, a DELETE response for SDM_SUBSCRIPTIONS may arrive
 * while the AMF is already handling a subsequent Registration Request
 * (Integrity Protected). In this code path, the DELETE response is not
 * relevant and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                    ogs_warn("[%s] Ignoring SDM_SUBSCRIPTIONS DELETE response"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);

                    UDM_SDM_CLEAR(amf_ue);
                    break;
                DEFAULT
                    ogs_error("[%s] Ignoring invalid HTTP method"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                END
                break;
            DEFAULT
                ogs_fatal("[%s] Invalid resource name [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_POLICIES)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    if (sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_CREATED) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                DEFAULT
                    ogs_error("Unknown method [%s]", sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER)
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE)
/*
 * Issues: #4691
 *
 * gmm_state_authentication()
 *
 * Ignore late Namf_Communication response.
 *
 * A UEContextTransfer or RegistrationStatusUpdate response may arrive
 * while the AMF is already handling a subsequent Registration Request.
 * In this code path, the response belongs to the previous registration
 * procedure and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                    ogs_warn("[%s] Ignoring Namf_Communication response"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[2]);
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();
        }
        break;

    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
        break;
    }
}

static void gmm_continue_registration(ogs_fsm_t *s, amf_ue_t *amf_ue)
{
    int r;
    bool registration;
    ran_ue_t *ran_ue = NULL;
    amf_nsmf_pdusession_sm_context_param_t param;

    ogs_assert(s);
    ogs_assert(amf_ue);

    registration = amf_ue->nas.message_type == OGS_NAS_5GS_REGISTRATION_REQUEST;
    if (registration) {
        if (amf_ue->registration_session_release_after_authentication) {
            ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
            ogs_assert(ran_ue);

            memset(&param, 0, sizeof(param));
            param.ue_location = true;
            param.ue_timezone = true;
            amf_ue->registration_session_release_pending = true;
            r = amf_sbi_send_release_all_sessions(ran_ue, amf_ue,
                    AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION, &param);
            if (r != OGS_OK) {
                ogs_error("[%s] Cannot continue registration: "
                        "failed to send all SM context releases [%d]",
                        amf_ue->supi, r);
                /* Other release requests may already be in flight. Their
                 * replies clean up those sessions but cannot resume registration. */
                amf_ue->registration_session_release_pending = false;
                return;
            }
            amf_ue->registration_session_release_after_authentication = false;
            if (!AMF_SESSION_SYNC_DONE(amf_ue,
                        AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION)) {
                OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                return;
            }
            amf_ue->registration_session_release_pending = false;
        }
    } else if (amf_ue->nas.message_type != OGS_NAS_5GS_SERVICE_REQUEST) {
        ogs_fatal("Invalid OGS_NAS_5GS[%d]", amf_ue->nas.message_type);
        ogs_assert_if_reached();
    }

    r = amf_ue_sbi_discover_and_send(
            OpenAPI_service_name_nudm_uecm, NULL,
            amf_nudm_uecm_build_registration, amf_ue, 0, NULL);
    if (r != OGS_OK) {
        ogs_error("[UE:%d] Cannot register UE with UDM [%d]",
                amf_ue->id, r);
        return;
    }

    if (registration)
        OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
    else
        OGS_FSM_TRAN(s, &gmm_state_registered);
}

static void gmm_complete_equipment_identity_check(
        ogs_fsm_t *s, amf_ue_t *amf_ue, ogs_nas_5gmm_cause_t cause)
{
    int r;
    ran_ue_t *ran_ue = NULL;

    ogs_assert(s);
    ogs_assert(amf_ue);

    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    if (!ran_ue) {
        ogs_error("[%s] NG context has already been removed", amf_ue->supi);
        OGS_FSM_TRAN(s, &gmm_state_exception);
        return;
    }

    if (cause == OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
        ogs_info("[%s] Continue registration after 5G-EIR check",
                amf_ue->supi);
        gmm_continue_registration(s, amf_ue);
        return;
    }

    ogs_warn("[%s] Registration rejected after 5G-EIR check [cause:%d]",
            amf_ue->supi, cause);
    r = nas_5gs_send_registration_reject(ran_ue, amf_ue, cause);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
    OGS_FSM_TRAN(s, &gmm_state_exception);
}

static void gmm_security_mode_completed(ogs_fsm_t *s, amf_ue_t *amf_ue)
{
    int r;
    ogs_nas_5gmm_cause_t cause;

    ogs_assert(s);
    ogs_assert(amf_ue);

    if (amf_ue->eir_check_pending) {
        ogs_error("[%s] 5G-EIR check is already pending", amf_ue->supi);
        return;
    }

    if (!amf_n5geir_eic_check_wanted(amf_ue)) {
        ogs_info("[%s] Skip 5G-EIR check [message:%d,type:%d,enabled:%d]",
                amf_ue->supi, amf_ue->nas.message_type,
                amf_ue->nas.registration.value,
                amf_self()->eir.enabled);
        gmm_continue_registration(s, amf_ue);
        return;
    }

    if (ogs_pei_is_valid(amf_ue->pei)) {
        r = amf_ue_sbi_discover_and_send_eir(amf_ue);
        if (r == OGS_OK) {
            amf_ue->eir_check_pending = true;
            ogs_info("[%s] Waiting for 5G-EIR equipment status", amf_ue->supi);
            return;
        }

        cause = amf_n5geir_eic_failure_cause();
    } else {
        ogs_error("[%s] No usable PEI for 5G-EIR "
                "[missing_pei_action:%s]", amf_ue->supi,
                amf_self()->eir.missing_pei_action ==
                    OGS_EIR_ACTION_REJECT ? "reject" : "allow");
        cause = amf_self()->eir.missing_pei_action == OGS_EIR_ACTION_REJECT ?
            OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED :
            OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
    }

    gmm_complete_equipment_identity_check(s, amf_ue, cause);
}

void gmm_state_security_mode(ogs_fsm_t *s, amf_event_t *e)
{
    int r;
    ogs_nas_5gmm_cause_t gmm_cause;
    amf_ue_t *amf_ue = NULL;
    ran_ue_t *ran_ue = NULL;
    ogs_nas_5gs_message_t *nas_message = NULL;
    ogs_nas_security_header_type_t h;
    ogs_sbi_message_t *sbi_message = NULL;
    ogs_sbi_xact_t *xact = NULL, *next_xact = NULL;
    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    amf_ue = amf_ue_find_by_id(e->amf_ue_id);
    ogs_assert(amf_ue);

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        CLEAR_AMF_UE_TIMER(amf_ue->t3560);
        r = nas_5gs_send_security_mode_command(amf_ue);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        break;
    case OGS_FSM_EXIT_SIG:
        /* A result belongs only to this registration procedure. */
        amf_ue->eir_check_pending = false;
        ogs_list_for_each_safe(&amf_ue->sbi.xact_list, next_xact, xact) {
            if (xact->service_name == OpenAPI_service_name_n5g_eir_eic) {
                ogs_error("[%s] Cancel pending 5G-EIR transaction",
                        amf_ue->supi);
                ogs_sbi_xact_remove(xact);
            }
        }
        break;
    case AMF_EVENT_5GMM_EIR_FAILURE:
        if (!amf_ue->eir_check_pending) {
            ogs_error("[%s] Ignore stale 5G-EIR failure", amf_ue->supi);
            break;
        }

        gmm_cause = amf_n5geir_eic_failure_cause();
        gmm_complete_equipment_identity_check(s, amf_ue, gmm_cause);
        break;
    case AMF_EVENT_5GMM_MESSAGE:
        nas_message = e->nas.message;
        ogs_assert(nas_message);

        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("No NG Context SUPI[%s] NAS-Type[%d] "
                    "RAN-UE-ID[%d:%p]",
                    amf_ue->supi, nas_message->gmm.h.message_type,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));
            ogs_assert(e->pkbuf);
            ogs_log_hexdump(OGS_LOG_ERROR, e->pkbuf->data, e->pkbuf->len);
            break;
        }

        h.type = e->nas.type;

        if (amf_ue->eir_check_pending &&
                nas_message->gmm.h.message_type !=
                    OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {
            ogs_warn("[%s] Ignore NAS message while 5G-EIR check is pending",
                    amf_ue->supi);
            break;
        }

        switch (nas_message->gmm.h.message_type) {
        case OGS_NAS_5GS_SECURITY_MODE_COMPLETE:
            ogs_info("[%s] Security mode complete", amf_ue->supi);

        /*
         * TS24.501
         * Section 4.4.4.3
         * Integrity checking of NAS signalling messages in the AMF
         *
         * Once the secure exchange of NAS messages has been established
         * for the NAS signalling connection, the receiving 5GMM entity
         * in the AMF shall not process any NAS signalling messages
         * unless they have been successfully integrity checked by the NAS.
         * If any NAS signalling message, having not successfully passed
         * the integrity check, is received, then the NAS in the AMF shall
         * discard that message. If any NAS signalling message is received,
         * as not integrity protected even though the secure exchange
         * of NAS messages has been established, then the NAS shall discard
         * this message.
         */
            if (h.integrity_protected == 0) {
                ogs_error("[%s] Security-mode : No Integrity Protected",
                        amf_ue->supi);
                break;
            }

            /* TS 24.501 4.4.5: discard an unciphered message that shall
             * have been ciphered, as this one is (5.4.2.3), with 5G-EA0 too. */
            if (h.ciphered == 0) {
                ogs_error("[%s] Security-mode : Not Ciphered", amf_ue->supi);
                break;
            }

            if (!SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                ogs_error("[%s] No Security Context", amf_ue->supi);
                break;
            }

            CLEAR_AMF_UE_TIMER(amf_ue->t3560);

            gmm_cause = gmm_handle_security_mode_complete(
                    amf_ue, &nas_message->gmm.security_mode_complete);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_security_mode_complete() "
                            "failed [%d] in type [%d]",
                            amf_ue->suci, gmm_cause, amf_ue->nas.message_type);
                r = nas_5gs_send_gmm_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            /*
             * AKA alone is too early. A Security Mode Reject must leave the
             * serving UE intact. Claim the SUPI and its sessions only now,
             * before CLEAR_NG_CONTEXT releases the old connection.
             */
            amf_ue_claim_supi(amf_ue);
            amf_ue->can_restore_context = false;
            CLEAR_NG_CONTEXT(amf_ue);

            if (amf_ue->amf_ue_context_transfer_state ==
                    UE_CONTEXT_TRANSFER_NEW_AMF_STATE) {
                /*
                * UE context transfer message has been sent
                * to old AMF after Registration request.
                * Now Registrations status update needs to be sent.
                */
                ogs_sbi_discovery_option_t *discovery_option = NULL;
                ogs_guami_t guami;
                int state = e->h.sbi.state;

                discovery_option = ogs_sbi_discovery_option_new();
                ogs_assert(discovery_option);

                memcpy(&guami.plmn_id, &amf_ue->home_plmn_id,
                        sizeof(ogs_plmn_id_t));
                memcpy(&guami.amf_id, &amf_ue->old_guti.amf_id,
                        sizeof(ogs_amf_id_t));

                ogs_sbi_discovery_option_set_guami(discovery_option, &guami);

                r = amf_ue_sbi_discover_and_send(
                        OpenAPI_service_name_namf_comm, discovery_option,
                        amf_namf_comm_build_registration_status_update,
                        amf_ue, state,
                        (void *)OpenAPI_ue_context_transfer_status_TRANSFERRED);
                if (r != OGS_OK) {
                    ogs_error("[UE:%d] Cannot confirm UE context transfer to old AMF [%d]",
                            amf_ue->id, r);
                    break;
                }

                amf_ue->amf_ue_context_transfer_state =
                    REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE;
                break;
            }

            ogs_kdf_kgnb_and_kn3iwf(
                    amf_ue->kamf, amf_ue->ul_count.i32,
                    amf_ue->nas.access_type, amf_ue->kgnb);
            ogs_kdf_nh_gnb(amf_ue->kamf, amf_ue->kgnb, amf_ue->nh);
            amf_ue->nhcc = 1;

            gmm_security_mode_completed(s, amf_ue);
            break;
        case OGS_NAS_5GS_SECURITY_MODE_REJECT:
            ogs_warn("[%s] Security mode reject : Cause[%d]",
                    amf_ue->supi,
                    nas_message->gmm.security_mode_reject.gmm_cause);
            AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
            break;
        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            ogs_error("Registration request");
            gmm_cause = gmm_handle_registration_request(
                    amf_ue, h, e->ngap.code,
                    &nas_message->gmm.registration_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_registration_request() failed [%d]",
                            amf_ue->suci, gmm_cause);
                r = nas_5gs_send_registration_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
                break;
            }

            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_nausf_auth, NULL,
                    amf_nausf_auth_build_authenticate, amf_ue, 0, NULL);
            if (r != OGS_OK) {
                ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                        amf_ue->id, r);
                break;
            }

            OGS_FSM_TRAN(s, &gmm_state_authentication);
            break;

        case OGS_NAS_5GS_SERVICE_REQUEST:
            ogs_info("[%s] Service request", amf_ue->supi);
            r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                    OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK
                    );
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            AMF_RESTORE_CONTEXT_ON_FAILURE(amf_ue, s);
            break;

        case OGS_NAS_5GS_5GMM_STATUS:
            ogs_warn("[%s] 5GMM STATUS : Cause[%d]",
                    amf_ue->supi, nas_message->gmm.gmm_status.gmm_cause);
            break;

        case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
            if (!check_deregistration_request(amf_ue, h, nas_message)) {
                ogs_warn("[UE:%d] Discard unverified Deregistration request "
                        "during security mode", amf_ue->id);
                break;
            }

            ogs_info("[UE:%d] Deregistration request during security mode",
                    amf_ue->id);
            gmm_handle_deregistration_request(
                    amf_ue, &nas_message->gmm.deregistration_request_from_ue);
            OGS_FSM_TRAN(s, &gmm_state_de_registered);
            break;

        default:
            ogs_error("Unknown message[%d]", nas_message->gmm.h.message_type);
            break;
        }
        break;
    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)

                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA)
            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION)
            CASE(OGS_SBI_RESOURCE_NAME_EAP_SESSION)
                ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE)
                    if (amf_ue->amf_ue_context_transfer_state !=
                            REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE) {
                        ogs_error("UE context transfer state not correct");
                    }
                    if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    r =
                    amf_namf_comm_handle_registration_status_update_response(
                            sbi_message, amf_ue);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    amf_ue->amf_ue_context_transfer_state =
                        UE_CONTEXT_INITIAL_STATE;

                    /* Continue with registration */
                    ogs_kdf_kgnb_and_kn3iwf(
                            amf_ue->kamf, amf_ue->ul_count.i32,
                            amf_ue->nas.access_type, amf_ue->kgnb);
                    ogs_kdf_nh_gnb(amf_ue->kamf, amf_ue->kgnb, amf_ue->nh);
                    amf_ue->nhcc = 1;

                    gmm_security_mode_completed(s, amf_ue);
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_n5g_eir_eic:
            if (!amf_ue->eir_check_pending) {
                ogs_error("[%s] Ignore unexpected 5G-EIR response",
                        amf_ue->supi);
                break;
            }

            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_EQUIPMENT_STATUS)
                gmm_cause = amf_n5geir_eic_handle_equipment_status(
                        amf_ue, sbi_message);
                gmm_complete_equipment_identity_check(s, amf_ue, gmm_cause);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:
            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PATCH)
                    /* Purge from a deregistration that the new
                     * registration has overtaken */
                    ogs_warn("[%s] Ignore SBI message", amf_ue->supi);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            if (sbi_message->h.resource.component[1] &&
                !strcmp(sbi_message->h.resource.component[1],
                        OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS) &&
                !strcmp(sbi_message->h.method, OGS_SBI_HTTP_METHOD_DELETE)) {
                /*
                 * Issues: #4209
                 *
                 * gmm_state_security_mode()
                 *
                 * A UE-initiated deregistration deletes the SDM subscription
                 * after its SM contexts are released. A new Registration
                 * can reach this state before the DELETE response arrives.
                 *
                 * Clear the old subscription as in the other states.
                 * Otherwise UDM_SDM_SUBSCRIBED() makes the new Registration
                 * skip its SDM subscription in nudm-handler.c.
                 */
                ogs_warn("[%s] Ignoring SDM_SUBSCRIPTIONS DELETE response"
                        "[%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);

                UDM_SDM_CLEAR(amf_ue);
                break;
            }
            ogs_error("Unexpected SDM response [%s]", sbi_message->h.method);
            ogs_assert_if_reached();
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            if (!strcmp(sbi_message->h.resource.component[0],
                        OGS_SBI_RESOURCE_NAME_POLICIES) &&
                !strcmp(sbi_message->h.method, OGS_SBI_HTTP_METHOD_DELETE)) {
                /* The new registration has overtaken deregistration. */
                ogs_warn("[%s] Ignoring stale AM policy DELETE "
                        "response [%d]", amf_ue->supi, sbi_message->res_status);
                break;
            }
            ogs_error("Unexpected AM policy response [%s]", sbi_message->h.method);
            ogs_assert_if_reached();
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();
        }
        break;

    case AMF_EVENT_5GMM_TIMER:
        switch (e->h.timer_id) {
        case AMF_TIMER_T3560:
            /* Security Mode Complete clears the saved command. Ignore a
             * queued expiry while waiting for UE context transfer or EIR. */
            if (!amf_ue->t3560.pkbuf) {
                ogs_error("[%s] Ignore T3560 expiry after command cleared",
                        amf_ue->supi);
                break;
            }

            if (amf_ue->t3560.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3560)->max_count) {
                ogs_warn("[%s] Retransmission failed. Stop", amf_ue->supi);
                r = nas_5gs_send_gmm_reject(
                        ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                        OGS_5GMM_CAUSE_SECURITY_MODE_REJECTED_UNSPECIFIED);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
            } else {
                amf_ue->t3560.retry_count++;
                r = nas_5gs_send_security_mode_command(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
            }
            break;
        default:
            ogs_error("Unknown timer[%s:%d]",
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
            break;
        }
        break;
    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
        break;
    }
}

void gmm_state_initial_context_setup(ogs_fsm_t *s, amf_event_t *e)
{
    int rv, r, state, xact_count;
    ogs_nas_5gmm_cause_t gmm_cause;

    amf_ue_t *amf_ue = NULL;
    ran_ue_t *ran_ue = NULL;
    amf_sess_t *sess = NULL;
    ogs_nas_5gs_message_t *nas_message = NULL;
    ogs_nas_security_header_type_t h;

    ogs_sbi_message_t *sbi_message = NULL;

    gmm_configuration_update_command_param_t gmm_param;

    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        break;
    case OGS_FSM_EXIT_SIG:
        if (amf_ue->registration_session_release_pending)
            amf_sbi_cancel_registration_session_release(amf_ue);
        break;

    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);
        state = e->h.sbi.state;

        if (amf_ue->registration_session_release_pending) {
            ogs_error("[%s] Ignore SBI result while registration session "
                    "release is pending", amf_ue->supi);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)

                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA)
            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION)
            CASE(OGS_SBI_RESOURCE_NAME_EAP_SESSION)
                ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    if (sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_CREATED &&
                        sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_NO_CONTENT &&
                        sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                        r = nas_5gs_send_gmm_reject(
                                ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                                OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                        OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                        break;
                    }

                    r = amf_ue_sbi_discover_and_send(
                            OpenAPI_service_name_nudm_sdm, NULL,
                            amf_nudm_sdm_build_get_datasets,
                            amf_ue, state, NULL);
                    if (r != OGS_OK)
                        ogs_error("[UE:%d] Cannot request subscription data from UDM [%d]",
                                amf_ue->id, r);
                    break;

                CASE(OGS_SBI_HTTP_METHOD_PATCH)
                    /* Purge from a deregistration that the new
                     * registration has overtaken */
                    ogs_warn("[%s] Ignore SBI message", amf_ue->supi);
                    break;

                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            if (sbi_message->h.resource.component[1] &&
                !strcmp(sbi_message->h.resource.component[1],
                        OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS) &&
                !strcmp(sbi_message->h.method, OGS_SBI_HTTP_METHOD_DELETE)) {
/*
 * Issues: #4209
 *
 * gmm_state_initial_context_setup()
 *
 * Ignore SDM subscription DELETE response.
 *
 * In some scenarios, a DELETE response for SDM_SUBSCRIPTIONS may arrive
 * while the AMF is already handling a subsequent Registration Request
 * (Integrity Protected). In this code path, the DELETE response is not
 * relevant and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                ogs_warn("[%s] Ignoring SDM_SUBSCRIPTIONS DELETE response"
                        "[%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);

                UDM_SDM_CLEAR(amf_ue);
                break;
            }

            /*
             * Combined SDM retrieval:
             *   GET /nudm-sdm/v2/{supi}?dataset-names=AM,SMF_SEL
             *
             * The response carries a single ProvisionedDataSets and has
             * no resource component[1].
             */
            if (!sbi_message->h.resource.component[1]) {
                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                    ogs_error("[%s] HTTP response error [%d] in "
                            "(%s:dataset-names)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method);
                    r = nas_5gs_send_gmm_reject_from_sbi(
                            amf_ue, sbi_message->res_status);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                    OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                    break;
                }

                rv = amf_nudm_sdm_handle_provisioned_data_sets(
                        amf_ue, state, sbi_message);
                if (rv != OGS_OK) {
                    ogs_error("[%s] amf_nudm_sdm_handle_provisioned"
                            "_data_sets(%s) failed",
                            amf_ue->supi, sbi_message->h.method);
                    OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                }
                break;
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SMF_SELECT_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXT_IN_SMF_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS)
                if ((sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) &&
                    (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED)) {
                    ogs_error("[%s] HTTP response error [%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                    r = nas_5gs_send_gmm_reject(
                            ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                            OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                    OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                    break;
                }

                rv = amf_nudm_sdm_handle_provisioned(
                        amf_ue, state, sbi_message);
                if (rv != OGS_OK) {
                    ogs_error("[%s] amf_nudm_sdm_handle_provisioned(%s:%s) "
                            "failed", amf_ue->supi, sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                    OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                    break;
                }
                break;

            DEFAULT
                ogs_fatal("[%s] Invalid resource name [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_POLICIES)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    rv = amf_npcf_am_policy_control_handle_create(
                            amf_ue, sbi_message);
                    if (rv != OGS_OK) {
                        ogs_error("[%s] amf_npcf_am_policy_control"
                                "_handle_create() failed", amf_ue->supi);
                        OGS_FSM_TRAN(&amf_ue->sm, &gmm_state_exception);
                        break;
                    }

                    ogs_assert(amf_ue->nas.message_type ==
                            OGS_NAS_5GS_REGISTRATION_REQUEST);
                    CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                    r = nas_5gs_send_registration_accept(amf_ue);
                    if (r != OGS_OK) {
                        ogs_error("[%s] Cannot send Registration Accept",
                                amf_ue->supi);
                        /* Keep pending N2 setup transfers for a T3550 retry
                         * and skip the transition to registered. */
                        break;
                    }

                    /* In nsmf-handler.c
                     *
                     * 1. AMF_SESS_STORE_N2_TRANSFER
                     * 2. if PCF_AM_POLICY is NOT associated
                     * 3. AMF sends npcf-am-policy-control/create to PCF
                     *
                     * In gmm-sm.c
                     * 4. Send Registration Accept
                     * 5. We should clear N2 transfer
                     *    (PDUSessionResourceSetupRequest)
                     */
                    AMF_UE_CLEAR_N2_TRANSFER(
                            amf_ue, pdu_session_resource_setup_request);

                    if (!amf_ue->next.m_tmsi)
                        OGS_FSM_TRAN(s, &gmm_state_registered);
                    break;

                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /* A previous deregistration may finish in this state.
                     * Preserve the current UE's policy association. */
                    ogs_warn("[%s] Ignoring stale AM policy DELETE "
                            "response [%d]", amf_ue->supi,
                            sbi_message->res_status);
                    break;

                DEFAULT
                    ogs_error("Unknown method [%s]", sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER)
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE)
/*
 * Issues: #4691
 *
 * gmm_state_initial_context_setup()
 *
 * Ignore late Namf_Communication response.
 *
 * A UEContextTransfer or RegistrationStatusUpdate response may arrive
 * while the AMF is already handling a subsequent Registration Request.
 * In this code path, the response belongs to the previous registration
 * procedure and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                    ogs_warn("[%s] Ignoring Namf_Communication response"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[2]);
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();
        }
        break;

    case AMF_EVENT_5GMM_MESSAGE:
        nas_message = e->nas.message;
        ogs_assert(nas_message);

        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("No NG Context SUPI[%s] NAS-Type[%d] "
                    "RAN-UE-ID[%d:%p]",
                    amf_ue->supi, nas_message->gmm.h.message_type,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));
            ogs_assert(e->pkbuf);
            ogs_log_hexdump(OGS_LOG_ERROR, e->pkbuf->data, e->pkbuf->len);
            break;
        }

        h.type = e->nas.type;

        if (amf_ue->registration_session_release_pending) {
            ogs_error("[%s] Ignore NAS message while registration session "
                    "release is pending", amf_ue->supi);
            break;
        }

        switch (nas_message->gmm.h.message_type) {
        case OGS_NAS_5GS_REGISTRATION_COMPLETE:
            ogs_info("[%s] Registration complete", amf_ue->supi);

            /*
             * TS 24.501 4.4.4.3: the secure exchange of NAS messages is
             * established. Discard a message that is not integrity protected
             * or that fails the integrity check.
             */
            if (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue)) {
                ogs_error("[%s] No Security Context", amf_ue->supi);
                break;
            }

            CLEAR_AMF_UE_TIMER(amf_ue->t3550);

            /*
             * TS24.501
             * 5.3.3 Temporary identities
             *
             * The AMF shall assign a new 5G-GUTI for a particular UE:
             *
             * a) during a successful initial registration procedure;
             * b) during a successful registration procedure
             *    for mobility registration update; and
             * c) after a successful service request procedure invoked
             *    as a response to a paging request from the network and
             *    before the release of the N1 NAS signalling connection
             *    as specified in subclause 5.4.4.1.
             *
             * The AMF should assign a new 5G-GUTI for a particular UE
             * during a successful registration procedure
             * for periodic registration update.
             *
             * The AMF may assign a new 5G-GUTI at any time for a particular UE
             * by performing the generic UE configuration update procedure.
             */
            if (amf_ue->next.m_tmsi) {
                amf_ue_confirm_guti(amf_ue);
            } else {
                ogs_error("[%s] No GUTI allocated", amf_ue->supi);
            }

            /*
             * TS24.501
             * 5.4.4.2 Generic UE configuration update procedure initiated
             *         by the network
             *
             * If an acknowledgement from the UE is requested, the AMF shall
             * indicate acknowledgement requested in the Configuration update
             * indication IE in the CONFIGURATION UPDATE COMMAND message and
             * shall start timer T3555. Acknowledgement shall be requested
             * for all parameters except when only NITZ is included.
             *
             * TS23.502
             * 4.2.4.2 UE Configuration Update procedure for access and
             * mobility management related parameters
             *
             * The AMF includes one or more of 5G-GUTI, TAI List,
             * Allowed NSSAI, Mapping Of Allowed NSSAI, Configured NSSAI
             * for the Serving PLMN, Mapping Of Configured NSSAI,
             * rejected S-NSSAIs, NITZ (Network Identity and Time Zone),
             * Mobility Restrictions parameters, LADN Information,
             * Operator-defined access category definitions or SMS Subscribed
             * Indication if the AMF wants to update these NAS parameters
             * without triggering a UE Registration procedure.
             */
            memset(&gmm_param, 0, sizeof(gmm_param));
            gmm_param.nitz = 1;
            r = nas_5gs_send_configuration_update_command(amf_ue, &gmm_param);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            switch (amf_ue->nas.registration.value) {
            case OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL:
                amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_RM_REG_INIT_SUCC);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_MOBILITY_UPDATING:
                amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_RM_REG_MOB_SUCC);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_PERIODIC_UPDATING:
                amf_metrics_inst_global_inc(
                        AMF_METR_GLOB_CTR_RM_REG_PERIOD_SUCC);
                break;
            case OGS_NAS_5GS_REGISTRATION_TYPE_EMERGENCY:
                amf_metrics_inst_global_inc(
                        AMF_METR_GLOB_CTR_RM_REG_EMERG_SUCC);
                break;
            default:
                ogs_error("Unknown reg_type[%d]",
                        amf_ue->nas.registration.value);
            }
            OGS_FSM_TRAN(s, &gmm_state_registered);
            break;

        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            /* TS 24.501 4.4.4.3: discard it, as REGISTRATION COMPLETE above */
            if (amf_ue->integrity_verified &&
                e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_warn("[%s] Discard unverified Registration request",
                        amf_ue->supi);
                break;
            }

            ogs_warn("Registration request");
            gmm_cause = gmm_handle_registration_request(
                    amf_ue, h, e->ngap.code,
                    &nas_message->gmm.registration_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("[%s] gmm_handle_registration_request() failed [%d]",
                            amf_ue->suci, gmm_cause);
                r = nas_5gs_send_registration_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                OGS_FSM_TRAN(s, gmm_state_exception);
                break;
            }

            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_nausf_auth, NULL,
                    amf_nausf_auth_build_authenticate,
                    amf_ue, 0, NULL);
            if (r != OGS_OK) {
                ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                        amf_ue->id, r);
                break;
            }

            amf_ue->registration_session_release_after_authentication = true;
            OGS_FSM_TRAN(s, &gmm_state_authentication);
            break;

        case OGS_NAS_5GS_SERVICE_REQUEST:
            /* TS 24.501 4.4.4.3: discard it, as REGISTRATION COMPLETE above */
            if (e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_warn("[%s] Discard unverified Service request",
                        amf_ue->supi);
                break;
            }

            ogs_info("[%s] Service request", amf_ue->supi);
            r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            OGS_FSM_TRAN(s, &gmm_state_exception);
            break;

        case OGS_NAS_5GS_5GMM_STATUS:
            ogs_warn("[%s] 5GMM STATUS : Cause[%d]",
                    amf_ue->supi, nas_message->gmm.gmm_status.gmm_cause);
            break;

        case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
            if (!check_deregistration_request(amf_ue, h, nas_message)) {
                ogs_warn("[UE:%d] Discard unverified Deregistration request "
                        "during initial context setup", amf_ue->id);
                break;
            }

            ogs_info("[UE:%d] Deregistration request during initial context setup",
                    amf_ue->id);
            gmm_handle_deregistration_request(
                    amf_ue, &nas_message->gmm.deregistration_request_from_ue);
            OGS_FSM_TRAN(s, &gmm_state_de_registered);
            break;

        default:
            ogs_error("Unknown message [%d]", nas_message->gmm.h.message_type);
            break;
        }
        break;
    case AMF_EVENT_5GMM_TIMER:
        switch (e->h.timer_id) {
        case AMF_TIMER_T3550:
            if (amf_ue->t3550.retry_count >=
                    amf_timer_cfg(AMF_TIMER_T3550)->max_count) {
                ogs_warn("[%s] Retransmission failed. Stop retransmission",
                        amf_ue->suci);
                /*
                 * TS 24.501, 5.5.1.2.8(c) and 5.5.1.3.8(c):
                 * abort registration without removing the UE context.
                 */
                CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                /* A later Service Request must not reuse setup transfers
                 * from this aborted registration. */
                AMF_UE_CLEAR_N2_TRANSFER(
                        amf_ue, pdu_session_resource_setup_request);
                OGS_FSM_TRAN(s, &gmm_state_registered);

                ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
                if (!ran_ue) {
                    ogs_timer_start(amf_ue->mobile_reachable.timer,
                            ogs_time_from_sec(
                                amf_self()->time.t3512.value + 240));
                    break;
                }

                xact_count = amf_sess_xact_count(amf_ue);
                ran_ue->deactivation.group = NGAP_Cause_PR_nas;
                ran_ue->deactivation.cause = NGAP_CauseNas_normal_release;

                amf_sbi_send_deactivate_all_sessions(
                        ran_ue, amf_ue, AMF_UPDATE_SM_CONTEXT_DEACTIVATED,
                        NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release);

                if (amf_sess_xact_count(amf_ue) == xact_count) {
                    r = ngap_send_ran_ue_context_release_command(ran_ue,
                            NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
                            NGAP_UE_CTX_REL_NG_REMOVE_AND_UNLINK, 0);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                }
            } else {
                amf_ue->t3550.retry_count++;
                r = nas_5gs_send_registration_accept(amf_ue);
                if (r != OGS_OK) {
                    ogs_error("[%s] Cannot retransmit Registration Accept "
                            "(T3550 attempt %u)", amf_ue->supi,
                            amf_ue->t3550.retry_count);
                } else {
                    /* The retry may have carried pending N2 setup transfers. */
                    AMF_UE_CLEAR_N2_TRANSFER(
                            amf_ue, pdu_session_resource_setup_request);
                }
            }
            break;
        default:
            ogs_error("[%s] Unknown timer[%s:%d]", amf_ue->suci,
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
            break;
        }
        break;
    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
        break;
    }
}

void gmm_state_ue_context_will_remove(ogs_fsm_t *s, amf_event_t *e)
{
    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        amf_ue_remove(amf_ue);
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
    }
}

void gmm_state_exception(ogs_fsm_t *s, amf_event_t *e)
{
    int xact_count = 0, r;
    ogs_nas_5gmm_cause_t gmm_cause;

    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;
    ran_ue_t *ran_ue = NULL;
    ogs_nas_5gs_message_t *nas_message = NULL;
    ogs_nas_security_header_type_t h;
    ogs_sbi_message_t *sbi_message = NULL;

    amf_nsmf_pdusession_sm_context_param_t param;
    int service_name_id = OpenAPI_service_name_NULL;

    ogs_assert(s);
    ogs_assert(e);

    amf_sm_debug(e);

    sess = amf_sess_find_by_id(e->sess_id);
    if (sess) {
        amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
        ogs_assert(amf_ue);
    } else {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        ogs_assert(amf_ue);
    }

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        AMF_UE_CLEAR_PAGING_INFO(amf_ue);
        AMF_UE_CLEAR_N2_TRANSFER(amf_ue, pdu_session_resource_setup_request);
        AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
        CLEAR_AMF_UE_ALL_TIMERS(amf_ue);

        if (amf_ue->amf_ue_context_transfer_state ==
                UE_CONTEXT_TRANSFER_NEW_AMF_STATE) {
            /*
            * UE context transfer message has been sent
            * to old AMF after Registration request.
            * Now Registrations status update needs to be sent.
            */
            ogs_sbi_discovery_option_t *discovery_option = NULL;
            ogs_guami_t guami;
            int state = e->h.sbi.state;

            discovery_option = ogs_sbi_discovery_option_new();
            ogs_assert(discovery_option);

            memcpy(&guami.plmn_id, &amf_ue->home_plmn_id,
                    sizeof(ogs_plmn_id_t));
            memcpy(&guami.amf_id, &amf_ue->old_guti.amf_id,
                    sizeof(ogs_amf_id_t));

            ogs_sbi_discovery_option_set_guami(discovery_option, &guami);

            r = amf_ue_sbi_discover_and_send(
                    OpenAPI_service_name_namf_comm, discovery_option,
                    amf_namf_comm_build_registration_status_update,
                    amf_ue, state,
                    (void *)OpenAPI_ue_context_transfer_status_NOT_TRANSFERRED);
            if (r != OGS_OK) {
                ogs_error("[UE:%d] Cannot report failed UE context transfer to old AMF [%d]",
                        amf_ue->id, r);
                break;
            }

            amf_ue->amf_ue_context_transfer_state =
                REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE;
            break;
        }

        xact_count = amf_sess_xact_count(amf_ue);

        memset(&param, 0, sizeof(param));
        param.ue_location = true;
        param.ue_timezone = true;

        r = amf_sbi_send_release_all_sessions(
                ran_ue_find_by_id(amf_ue->ran_ue_id), amf_ue,
                AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
        if (r != OGS_OK)
            ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                    amf_ue->id, r);

        if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
            amf_sess_xact_count(amf_ue) == xact_count) {
            r = ngap_send_ran_ue_context_release_command(
                    ran_ue_find_by_id(amf_ue->ran_ue_id),
                    NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
                    NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;
    case OGS_FSM_EXIT_SIG:
        break;

    case AMF_EVENT_5GMM_MESSAGE:
        nas_message = e->nas.message;
        ogs_assert(nas_message);

        ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            ogs_error("No NG Context SUPI[%s] NAS-Type[%d] "
                    "RAN-UE-ID[%d:%p]",
                    amf_ue->supi, nas_message->gmm.h.message_type,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));
            ogs_assert(e->pkbuf);
            ogs_log_hexdump(OGS_LOG_ERROR, e->pkbuf->data, e->pkbuf->len);
            break;
        }

        h.type = e->nas.type;

        xact_count = amf_sess_xact_count(amf_ue);

        switch (nas_message->gmm.h.message_type) {
        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            ogs_info("Registration request");
            gmm_cause = gmm_handle_registration_request(
                    amf_ue, h, e->ngap.code,
                    &nas_message->gmm.registration_request);
            if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("gmm_handle_registration_request() failed [%d]",
                            gmm_cause);
                r = nas_5gs_send_registration_reject(ran_ue, amf_ue, gmm_cause);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                OGS_FSM_TRAN(s, gmm_state_exception);
                break;
            }

            if (!(AMF_UE_HAVE_SUCI(amf_ue) || AMF_UE_HAVE_SUPI(amf_ue))) {
                CLEAR_AMF_UE_TIMER(amf_ue->t3570);
                r = nas_5gs_send_identity_request(amf_ue);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);

                OGS_FSM_TRAN(s, &gmm_state_de_registered);
                break;
            }

            if (h.integrity_protected && SECURITY_CONTEXT_IS_VALID(amf_ue)) {

                /*
                 * If the OLD RAN_UE is being maintained in AMF-UE Context,
                 * it deletes the NG Context after exchanging
                 * the UEContextReleaseCommand/Complete with the gNB
                 */
                CLEAR_NG_CONTEXT(amf_ue);

                gmm_cause = gmm_handle_registration_update(
                        ran_ue, amf_ue, &nas_message->gmm.registration_request);
                if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
                    ogs_error("[%s] gmm_handle_registration_update() "
                                "failed [%d]", amf_ue->suci, gmm_cause);
                    r = nas_5gs_send_registration_reject(
                            ran_ue, amf_ue, gmm_cause);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                    OGS_FSM_TRAN(s, gmm_state_exception);
                    break;
                }

                if (amf_sess_xact_count(amf_ue) == xact_count) {

                    if (amf_update_allowed_nssai(amf_ue) == false) {
                        ogs_error("No Allowed-NSSAI");
                        r = nas_5gs_send_gmm_reject(
                                ran_ue, amf_ue,
                                OGS_5GMM_CAUSE_NO_NETWORK_SLICES_AVAILABLE);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                        OGS_FSM_TRAN(s, gmm_state_exception);
                        break;
                    }

                    if (!PCF_AM_POLICY_ASSOCIATED(amf_ue)) {
                        r = amf_ue_sbi_discover_and_send(
                                OpenAPI_service_name_npcf_am_policy_control,
                                NULL,
                                amf_npcf_am_policy_control_build_create,
                                amf_ue, 0, NULL);
                        if (r != OGS_OK) {
                            ogs_error("[UE:%d] Cannot create PCF AM policy association [%d]",
                                    amf_ue->id, r);
                            break;
                        }
                        OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                        break;
                    }

                    CLEAR_AMF_UE_TIMER(amf_ue->t3550);
                    r = nas_5gs_send_registration_accept(amf_ue);
                    if (r != OGS_OK)
                        ogs_error("[%s] Cannot send Registration Accept",
                                amf_ue->supi);
                }

                if (amf_ue->next.m_tmsi)
                    OGS_FSM_TRAN(s, &gmm_state_initial_context_setup);
                else
                    OGS_FSM_TRAN(s, &gmm_state_registered);

            } else {
                memset(&param, 0, sizeof(param));
                param.ue_location = true;
                param.ue_timezone = true;

                r = amf_sbi_send_release_all_sessions(
                        ran_ue, amf_ue,
                        AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
                if (r != OGS_OK)
                    ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                            amf_ue->id, r);

                if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                    amf_sess_xact_count(amf_ue) == xact_count) {
                    r = amf_ue_sbi_discover_and_send(
                            OpenAPI_service_name_nausf_auth, NULL,
                            amf_nausf_auth_build_authenticate,
                            amf_ue, 0, NULL);
                    if (r != OGS_OK) {
                        ogs_error("[UE:%d] Cannot request authentication from AUSF [%d]",
                                amf_ue->id, r);
                        break;
                    }
                }

                OGS_FSM_TRAN(s, &gmm_state_authentication);
            }
            break;

        default:
            ogs_error("Unknown message [%d]", nas_message->gmm.h.message_type);
        }
        break;
    case OGS_EVENT_SBI_CLIENT:
        sbi_message = e->h.sbi.message;
        ogs_assert(sbi_message);

        ran_ue_t *ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
        if (!ran_ue) {
            int i;
            ogs_error("No NG Context SUPI[%s] Status[%d] RAN-UE-ID[%d:%p]",
                    amf_ue->supi, sbi_message->res_status,
                    amf_ue->ran_ue_id, ran_ue_find_by_id(amf_ue->ran_ue_id));

            if (sbi_message->h.method)
                ogs_error("    h.method[%s]", sbi_message->h.method);
            if (sbi_message->h.uri)
                ogs_error("    h.uri[%s]", sbi_message->h.uri);
            if (sbi_message->h.service.name)
                ogs_error("    h.service.name[%s]",
                        sbi_message->h.service.name);
            if (sbi_message->h.api.version)
                ogs_error("    h.api.version[%s]", sbi_message->h.api.version);
            for (i = 0; i < OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT &&
                        sbi_message->h.resource.component[i]; i++)
                ogs_error("    h.resource.component[%s:%d]",
                        sbi_message->h.resource.component[i], i);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                sbi_message->h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nausf_auth:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS)

                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA)
            CASE(OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION)
            CASE(OGS_SBI_RESOURCE_NAME_EAP_SESSION)
                ogs_error("[%s] Ignore SBI message", amf_ue->supi);
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_uecm:
            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_REGISTRATIONS)
                if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK &&
                    sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
                    if (sbi_message->res_status ==
                            OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                        ogs_warn("[%s] Cannot find SUCI [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    } else {
                        ogs_error("[%s] HTTP response error [%d]",
                            amf_ue->suci, sbi_message->res_status);
                    }
                }

                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_PUT)
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;
                CASE(OGS_SBI_HTTP_METHOD_PATCH)
/*
 * Issues: #5030
 *
 * gmm_state_exception()
 *
 * Ignore UECM registration PATCH response.
 *
 * The PATCH was sent by a De-registration in gmm_state_de_registered().
 * If a new Registration Request for the same UE is rejected before
 * the response arrives, the response is no longer relevant.
 */
                    ogs_warn("[%s] Ignoring UECM REGISTRATIONS PATCH "
                            "response [%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                    break;
                DEFAULT
                    ogs_error("[%s] Invalid HTTP method [%s]",
                            amf_ue->suci, sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudm_sdm:
            /*
             * A combined SDM response (dataset-names) has no resource
             * component[1] and is only handled in
             * gmm_state_initial_context_setup(). Arriving here means the
             * UE state has changed since the request was sent; ignore it
             * instead of asserting in the SWITCH DEFAULT below.
             */
            if (!sbi_message->h.resource.component[1]) {
                ogs_warn("[%s] Ignore late dataset-names response "
                        "[%d] in (%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method);
                break;
            }
            if ((sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_CREATED) &&
                (sbi_message->res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)) {
                ogs_error("[%s] HTTP response error [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
            }

            SWITCH(sbi_message->h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_SMF_SELECT_DATA)
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXT_IN_SMF_DATA)
                ogs_error("[%s] Ignore SBI message [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_DELETE)
/*
 * Issues: #4209
 *
 * gmm_state_exception()
 *
 * Ignore SDM subscription DELETE response.
 *
 * In some scenarios, a DELETE response for SDM_SUBSCRIPTIONS may arrive
 * while the AMF is already handling a subsequent Registration Request
 * (Integrity Protected). In this code path, the DELETE response is not
 * relevant and does not require any further processing.
 *
 * The response is intentionally ignored to avoid unnecessary handling.
 */
                    ogs_warn("[%s] Ignoring SDM_SUBSCRIPTIONS DELETE response"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);

                    UDM_SDM_CLEAR(amf_ue);
                    break;
                DEFAULT
                    ogs_error("[%s] Ignoring invalid HTTP method"
                            "[%d] in (%s:%s)",
                            amf_ue->supi, sbi_message->res_status,
                            sbi_message->h.method,
                            sbi_message->h.resource.component[1]);
                END
                break;
            DEFAULT
                ogs_fatal("[%s] Invalid resource name [%d] in (%s:%s)",
                        amf_ue->supi, sbi_message->res_status,
                        sbi_message->h.method,
                        sbi_message->h.resource.component[1]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_npcf_am_policy_control:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_POLICIES)
                SWITCH(sbi_message->h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    if (sbi_message->res_status !=
                            OGS_SBI_HTTP_STATUS_CREATED) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    ogs_error("[%s] Ignore SBI message", amf_ue->suci);
                    break;

                CASE(OGS_SBI_HTTP_METHOD_DELETE)
                    /* A previous deregistration may finish in this state.
                     * Preserve the current UE's policy association. */
                    ogs_warn("[%s] Ignoring stale AM policy DELETE "
                            "response [%d]", amf_ue->supi,
                            sbi_message->res_status);
                    break;

                DEFAULT
                    ogs_error("Unknown method [%s]", sbi_message->h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message->h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message->h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE)
                    if (amf_ue->amf_ue_context_transfer_state !=
                            REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE) {
                        ogs_error("UE context transfer state not correct");
                    }
                    if (sbi_message->res_status != OGS_SBI_HTTP_STATUS_OK) {
                        ogs_error("[%s] HTTP response error [%d]",
                                amf_ue->supi, sbi_message->res_status);
                    }
                    r =
                    amf_namf_comm_handle_registration_status_update_response(
                            sbi_message, amf_ue);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    amf_ue->amf_ue_context_transfer_state =
                        UE_CONTEXT_INITIAL_STATE;

                    /* Continue with release command */
                    xact_count = amf_sess_xact_count(amf_ue);

                    memset(&param, 0, sizeof(param));
                    param.ue_location = true;
                    param.ue_timezone = true;

                    r = amf_sbi_send_release_all_sessions(
                            ran_ue, amf_ue,
                            AMF_RELEASE_SM_CONTEXT_NO_STATE, &param);
                    if (r != OGS_OK)
                        ogs_error("[UE:%d] Cannot send all SM context releases [%d]",
                                amf_ue->id, r);

                    if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
                        amf_sess_xact_count(amf_ue) == xact_count) {
                        r = ngap_send_ran_ue_context_release_command(
                                ran_ue_find_by_id(amf_ue->ran_ue_id),
                                NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
                                NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                        ogs_expect(r == OGS_OK);
                        ogs_assert(r != OGS_ERROR);
                    }
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message->h.resource.component[2]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message->h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid service name [%s]", sbi_message->h.service.name);
            ogs_assert_if_reached();

        }
        break;

    default:
        ogs_error("Unknown event[%s]", amf_event_get_name(e));
    }
}
