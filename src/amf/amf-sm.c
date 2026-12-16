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

#include "sbi-path.h"
#include "ngap-path.h"
#include "nas-path.h"
#include "ngap-handler.h"
#include "nnrf-handler.h"
#include "namf-handler.h"
#include "namf-oam.h"
#include "nsmf-handler.h"
#include "nnssf-handler.h"
#include "nas-security.h"
#include "gmm-handler.h"

static amf_ue_t *bind_ue_to_new_ng_connection(ran_ue_t *ran_ue,
        ogs_nas_5gs_message_t *message, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf);

void amf_state_initial(ogs_fsm_t *s, amf_event_t *e)
{
    amf_sm_debug(e);

    ogs_assert(s);

    OGS_FSM_TRAN(s, &amf_state_operational);
}

void amf_state_final(ogs_fsm_t *s, amf_event_t *e)
{
    amf_sm_debug(e);

    ogs_assert(s);
}

void amf_state_operational(ogs_fsm_t *s, amf_event_t *e)
{
    int r, rv;
    char buf[OGS_ADDRSTRLEN];
    const char *api_version = NULL;

    ogs_sock_t *sock = NULL;
    ogs_sockaddr_t *addr = NULL;
    amf_gnb_t *gnb = NULL;
    uint16_t max_num_of_ostreams = 0;

    ogs_ngap_message_t ngap_message;
    ogs_pkbuf_t *pkbuf = NULL;
    int rc;

    ogs_nas_5gs_message_t nas_message;
    ogs_nas_security_header_type_t h;
    ran_ue_t *ran_ue = NULL;
    amf_ue_t *amf_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_pool_id_t sbi_object_id = OGS_INVALID_POOL_ID;
    ogs_sbi_xact_t *sbi_xact = NULL;
    ogs_pool_id_t sbi_xact_id = OGS_INVALID_POOL_ID;
    int state = AMF_CREATE_SM_CONTEXT_NO_STATE;
    ogs_pool_id_t ran_ue_id = OGS_INVALID_POOL_ID;
    ogs_pool_id_t target_ue_id = OGS_INVALID_POOL_ID;
    ogs_sbi_stream_t *stream = NULL;
    ogs_pool_id_t stream_id = OGS_INVALID_POOL_ID;
    ogs_sbi_request_t *sbi_request = NULL;

    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;
    ogs_sbi_response_t *sbi_response = NULL;
    ogs_sbi_message_t sbi_message;

    int service_name_id = OpenAPI_service_name_NULL;

    amf_sm_debug(e);

    ogs_assert(s);

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    case OGS_EVENT_SBI_SERVER:
        sbi_request = e->h.sbi.request;
        ogs_assert(sbi_request);

        stream_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
        ogs_assert(stream_id >= OGS_MIN_POOL_ID &&
                stream_id <= OGS_MAX_POOL_ID);

        stream = ogs_sbi_stream_find_by_id(stream_id);
        if (!stream) {
            ogs_error("STREAM has already been removed [%d]", stream_id);
            break;
        }

        /*
         * Special handling for NAMF_OAM custom API
         */
        if (sbi_request->h.uri &&
            strstr(sbi_request->h.uri, OGS_SBI_SERVICE_NAME_NAMF_OAM) != NULL) {
            rv = ogs_sbi_parse_header(&sbi_message, &sbi_request->h);
            if (rv != OGS_OK) {
                ogs_error("cannot parse HTTP header");
                ogs_assert(true ==
                    ogs_sbi_server_send_error(
                        stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                        NULL, "cannot parse HTTP header", NULL, NULL));
                break;
            } else {
                amf_namf_oam_handler(stream, &sbi_message, sbi_request);
                break;
            }
        }

        /*
         * For standard APIs: parse the complete request (header + body)
         */
        rv = ogs_sbi_parse_request(&sbi_message, sbi_request);
        if (rv != OGS_OK) {
            /* 'sbi_message' buffer is released in ogs_sbi_parse_request() */
            ogs_error("cannot parse HTTP sbi_message");
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    NULL, "cannot parse HTTP sbi_message", NULL, NULL));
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

        case OpenAPI_service_name_namf_comm:
            SWITCH(sbi_message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_UE_CONTEXTS)
                SWITCH(sbi_message.h.resource.component[2])
                CASE(OGS_SBI_RESOURCE_NAME_N1_N2_MESSAGES)
                    SWITCH(sbi_message.h.method)
                    CASE(OGS_SBI_HTTP_METHOD_POST)
                        rv = amf_namf_comm_handle_n1_n2_message_transfer(
                                stream, &sbi_message);
                        if (rv != OGS_OK) {
                            ogs_assert(true ==
                                ogs_sbi_server_send_error(stream,
                                    OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                    &sbi_message,
                                    "Failed to handle N1N2 Message Transfer",
                                    NULL, NULL));
                        }
                        break;

                    DEFAULT
                        ogs_error("Invalid HTTP method [%s]",
                                sbi_message.h.method);
                        ogs_assert(true ==
                            ogs_sbi_server_send_error(stream,
                                OGS_SBI_HTTP_STATUS_FORBIDDEN, &sbi_message,
                                "Invalid HTTP method", sbi_message.h.method,
                                NULL));
                    END
                    break;

                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER)
                    SWITCH(sbi_message.h.method)
                    CASE(OGS_SBI_HTTP_METHOD_POST)
                        amf_namf_comm_handle_ue_context_transfer_request(
                                stream, &sbi_message);
                        break;
                    DEFAULT
                        ogs_error("Invalid HTTP method [%s]",
                                sbi_message.h.method);
                        ogs_assert(true ==
                            ogs_sbi_server_send_error(stream,
                                OGS_SBI_HTTP_STATUS_FORBIDDEN, &sbi_message,
                                "Invalid HTTP method", sbi_message.h.method,
                                NULL));
                    END
                    break;

                CASE(OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE)
                    SWITCH(sbi_message.h.method)
                    CASE(OGS_SBI_HTTP_METHOD_POST)
                        amf_namf_comm_handle_registration_status_update_request(
                                stream, &sbi_message);
                        break;
                    DEFAULT
                        ogs_error("Invalid HTTP method [%s]",
                                sbi_message.h.method);
                        ogs_assert(true ==
                            ogs_sbi_server_send_error(stream,
                                OGS_SBI_HTTP_STATUS_FORBIDDEN, &sbi_message,
                                "Invalid HTTP method", sbi_message.h.method,
                                NULL));
                    END
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            sbi_message.h.resource.component[2]);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                            "Invalid resource name",
                            sbi_message.h.resource.component[2], NULL));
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

        case OGS_SBI_SERVICE_NAME_ID_NAMF_CALLBACK:
            SWITCH(sbi_message.h.resource.component[1])
            CASE(OGS_SBI_RESOURCE_NAME_SM_CONTEXT_STATUS)
                amf_namf_callback_handle_sm_context_status(
                        stream, &sbi_message);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_DEREG_NOTIFY)
                amf_namf_callback_handle_dereg_notify(stream, &sbi_message);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_SDMSUBSCRIPTION_NOTIFY)
                amf_namf_callback_handle_sdm_data_change_notify(
                        stream, &sbi_message);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_AM_POLICY_NOTIFY)
                ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        sbi_message.h.resource.component[1]);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                        "Invalid resource name",
                        sbi_message.h.resource.component[1], NULL));
            END
            break;

        default:
            ogs_error("Invalid API name [%s]", sbi_message.h.service.name);
            ogs_assert(true ==
                ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_BAD_REQUEST, &sbi_message,
                    "Invalid API name", sbi_message.h.resource.component[0],
                    NULL));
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
        case OpenAPI_service_name_nnssf_nsselection:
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
                        amf_nnrf_handle_nf_discover(sbi_xact, &sbi_message);
                    else {
                        ogs_error("HTTP response error [%d]",
                                sbi_message.res_status);
                        amf_nnrf_handle_failed_amf_discovery(sbi_xact);
                    }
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

        case OpenAPI_service_name_nausf_auth:
        case OpenAPI_service_name_nudm_uecm:
        case OpenAPI_service_name_nudm_sdm:
        case OpenAPI_service_name_npcf_am_policy_control:
        case OpenAPI_service_name_namf_comm:
        case OpenAPI_service_name_n5g_eir_eic:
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

            state = sbi_xact->state;

            sbi_object_id = sbi_xact->sbi_object_id;
            ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
                    sbi_object_id <= OGS_MAX_POOL_ID);

            /*
             * [Issue #5317]
             *
             * The service in the response URI selects this branch, not
             * the transaction. UE and session pool IDs both start at 1,
             * so looking up the owner ID in the wrong pool can find an
             * unrelated context, and ogs_sbi_xact_remove() would then
             * unlink the transaction from an owner that may already be
             * freed. Check the owner type first, as the CLIENT_WAIT
             * timeout path in nnrf-handler.c does.
             *
             * On mismatch, drop only the response and leave the
             * transaction to its owner. Its t_response timer is still
             * running, so the CLIENT_WAIT timeout path releases it by
             * sbi_object_type and reports the failure to the procedure
             * that is waiting, or frees it if the owner has been removed.
             */
            if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_UE_TYPE) {
                ogs_error("[%s] Response for non-UE transaction "
                        "[xact:%d,type:%d]",
                        sbi_message.h.service.name,
                        sbi_xact_id, sbi_xact->sbi_object_type);
                break;
            }

            amf_ue = amf_ue_find_by_id(sbi_object_id);
            if (!amf_ue) {
                ogs_error("UE(amf_ue) Context has already been removed");
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);

            if (AMF_AUTH_XACT_STATE(service_name_id, state)) {
                /* A later registration may already be using the same URI. */
                if (amf_ue->confirmation_for_5g_aka.xact_id != sbi_xact_id)
                    break;
                amf_ue->confirmation_for_5g_aka.xact_id = OGS_INVALID_POOL_ID;
                if (!OGS_FSM_CHECK(&amf_ue->sm, gmm_state_authentication))
                    break;
                if (state == AMF_AUTH_CONFIRM &&
                        sbi_message.res_status != OGS_SBI_HTTP_STATUS_OK)
                    CLEAR_5G_AKA_PENDING(amf_ue);
            }

            /*
             * AUSF DELETE from a UE-initiated deregistration.
             *
             * A new Registration can start before the response arrives.
             * The GMM state handling it would then treat the response
             * as its own: authentication rejects the Registration on
             * 204, and registered deletes the new AM policy association
             * or sends Deregistration Accept.
             *
             * Only the pending DELETE in gmm_state_de_registered continues
             * the deregistration. A new AKA confirmation clears
             * delete_xact_id, so the older response is then ignored and
             * cannot clear a URI that the AUSF has reused.
             */
            if (service_name_id == OpenAPI_service_name_nausf_auth &&
                    state == AMF_UE_INITIATED_DE_REGISTERED) {
                if (amf_ue->confirmation_for_5g_aka.delete_xact_id !=
                        sbi_xact_id) {
                    ogs_warn("[%s] Ignore superseded AUSF DELETE response "
                            "[%d]", amf_ue->supi, sbi_message.res_status);
                    break;
                }
                amf_ue->confirmation_for_5g_aka.delete_xact_id =
                    OGS_INVALID_POOL_ID;

                if (!OGS_FSM_CHECK(&amf_ue->sm, gmm_state_de_registered)) {
                    /* No new AKA confirmation since the DELETE was sent,
                     * so the stored URI is the deleted one. */
                    CLEAR_5G_AKA_CONFIRMATION(amf_ue);
                    ogs_warn("[%s] Ignore AUSF DELETE response of an earlier "
                            "deregistration [%d]",
                            amf_ue->supi, sbi_message.res_status);
                    break;
                }
            }

            ogs_assert(OGS_FSM_STATE(&amf_ue->sm));

            e->amf_ue_id = amf_ue->id;
            e->h.sbi.message = &sbi_message;;
            e->h.sbi.state = state;

            ogs_fsm_dispatch(&amf_ue->sm, e);
            break;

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

            state = sbi_xact->state;

            sbi_object_id = sbi_xact->sbi_object_id;
            ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
                    sbi_object_id <= OGS_MAX_POOL_ID);

            if (sbi_xact->user_data) {
                amf_sbi_xact_ctx_t *ctx = sbi_xact->user_data;

                if (ctx->ran_ue_id != OGS_INVALID_POOL_ID)
                    ran_ue_id = ctx->ran_ue_id;
                if (ctx->target_ue_id != OGS_INVALID_POOL_ID)
                    target_ue_id = ctx->target_ue_id;
            }

            /* [Issue #5317] See the owner type check in the UE branch. */
            if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_SESS_TYPE) {
                ogs_error("[%s] Response for non-session transaction "
                        "[xact:%d,type:%d]",
                        sbi_message.h.service.name,
                        sbi_xact_id, sbi_xact->sbi_object_type);
                break;
            }

            sess = amf_sess_find_by_id(sbi_object_id);
            if (!sess) {
            /*
             * 1. If AMF-UE context is duplicated in Identity-Response,
             *    OLD AMF-UE's all session contexts are removed.
             * 2. If there is an unfinished transaction with SMF,
             *    Transaction's session context is NULL.
             *
             * For example,
             *
             * 1. gNB->AMF : PDUSessionResourceSetupResponse
             * 2. AMF->SMF : [POST] /nsmf-pdusession/v1/sm-contexts/1/modify
             * 3. UE ->AMF : Registration request with Unknwon GUTI
             * 4. AMF->UE  : Identity request
             * 5. UE ->AMF : Identity response
             *               AMF UE context duplicated.
             *               All session contexts are removed
             * 6. SMF->AMF : RESPONSE /nsmf-pdusession/v1/sm-contexts/1/modify
             *               No Session Context
             *               Assertion
             *
             * OR
             *
             * In ./tests/vonr/af-test/test3_func()
             * 1. Send PDU session establishment request
             * 2. Receive PDU session establishment accept
             * 3. Send PDUSessionResourceSetupResponse
             * 4. Send De-registration request
             * 5. SMF->AMF : RESPONSE /nsmf-pdusession/v1/sm-contexts/3/release
             * 6. SMF->AMF : RESPONSE /nsmf-pdusession/v1/sm-contexts/1/modify
             *
             * IF THIS HAPPENS IN THE REAL WORLD,
             * I WILL MODIFY THE ASSERTS BELOW.
             */
                ogs_error("Session has already been removed");
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);

            amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
            if (!amf_ue) {
                ogs_error("UE(amf-ue) context has already been removed");
                break;
            }

            ogs_assert(OGS_FSM_STATE(&amf_ue->sm));

            if (ran_ue_id >= OGS_MIN_POOL_ID && ran_ue_id <= OGS_MAX_POOL_ID)
                ran_ue = ran_ue_find_by_id(ran_ue_id);

            SWITCH(sbi_message.h.resource.component[2])
            CASE(OGS_SBI_RESOURCE_NAME_MODIFY)
                amf_nsmf_pdusession_handle_update_sm_context(
                        amf_ue, ran_ue, sess, state, target_ue_id,
                        &sbi_message);
                break;

            CASE(OGS_SBI_RESOURCE_NAME_RELEASE)
                if (sbi_message.res_status == OGS_SBI_HTTP_STATUS_NO_CONTENT ||
                    sbi_message.res_status == OGS_SBI_HTTP_STATUS_OK) {
                    ogs_info("[%s:%d] Release SM context [%d]",
                            amf_ue->supi, sess->psi, sbi_message.res_status);
                } else if (sbi_message.res_status ==
                        OGS_SBI_HTTP_STATUS_NOT_FOUND) {
                    /* SMF has no SM context (e.g. after SMF restart) */
                    ogs_warn("[%s:%d] SM context already released [%d]",
                            amf_ue->supi, sess->psi, sbi_message.res_status);
                } else {
                    ogs_error("[%s:%d] HTTP response error [%d]",
                            amf_ue->supi, sess->psi, sbi_message.res_status);
                    if (state ==
                            AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION) {
                        amf_sbi_fail_registration_session_release(
                                amf_ue, ran_ue, sbi_message.res_status);
                        break;
                    }
                }
                amf_nsmf_pdusession_handle_release_sm_context(
                        amf_ue, ran_ue, sess, state);
                break;

            DEFAULT
                rv = amf_nsmf_pdusession_handle_create_sm_context(
                        amf_ue, ran_ue, sess, &sbi_message);
                if (rv != OGS_OK) {
                    /*
                     * 1. First PDU session establishment request
                     *    (PSI:5, internet)
                     * 2. First session created
                     * 3. Seconds PDU session establishment request
                     *    (PSI:5, ims)
                     * 4. AMF sends DUPLICATED_PDU_SESSION_ID to the SMF
                     * 5. AMF try to create second PDU session.
                     * 6. But, Second session rejected due to Subscription Info.
                     *
                     * In above situation, AMF need to clear SM_CONTEXT_REF.
                     * Otherwise, AMF have redundant PDU session.
                     *
                     * Moreover, AMF could send UEContextReleaseRequest
                     * with deactivating this redundant session.
                     *
                     * So, if CreateSMContext is failed,
                     * we'll clear SM_CONTEXT_REF.
                     */
                    ogs_error("[%s:%d] create_sm_context failed() [%d]",
                            amf_ue->supi, sess->psi, sbi_message.res_status);
                    AMF_SESS_CLEAR(sess);
                }
            END
            break;

        case OpenAPI_service_name_nnssf_nsselection:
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

            if (sbi_xact->user_data) {
                amf_sbi_xact_ctx_t *ctx = sbi_xact->user_data;

                if (ctx->ran_ue_id != OGS_INVALID_POOL_ID)
                    ran_ue_id = ctx->ran_ue_id;
            }

            state = sbi_xact->state;

            /* [Issue #5317] See the owner type check in the UE branch. */
            if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_SESS_TYPE) {
                ogs_error("[%s] Response for non-session transaction "
                        "[xact:%d,type:%d]",
                        sbi_message.h.service.name,
                        sbi_xact_id, sbi_xact->sbi_object_type);
                break;
            }

            sess = amf_sess_find_by_id(sbi_object_id);
            if (!sess) {
                ogs_error("Session has already been removed");
                ogs_sbi_xact_free(sbi_xact);
                break;
            }
            ogs_sbi_xact_remove(sbi_xact);

            amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
            if (!amf_ue) {
                ogs_error("UE(amf-ue) context has already been removed");
                break;
            }

            ogs_assert(OGS_FSM_STATE(&amf_ue->sm));

            if (ran_ue_id >= OGS_MIN_POOL_ID && ran_ue_id <= OGS_MAX_POOL_ID)
                ran_ue = ran_ue_find_by_id(ran_ue_id);

            amf_nnssf_nsselection_handle_get(
                    amf_ue, ran_ue, sess, state, &sbi_message);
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

            ogs_sbi_self()->nf_instance->load = amf_instance_get_load();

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

            amf_nnrf_handle_failed_amf_discovery(sbi_xact);
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    ogs_timer_get_name(e->h.timer_id), e->h.timer_id);
        }
        break;

    case AMF_EVENT_NGAP_LO_ACCEPT:
        sock = e->ngap.sock;
        ogs_assert(sock);
        addr = e->ngap.addr;
        ogs_assert(addr);

        ogs_info("gNB-N2 accepted[%s] in master_sm module",
            OGS_ADDR(addr, buf));

        gnb = amf_gnb_find_by_addr(addr);
        if (!gnb) {
            gnb = amf_gnb_add(sock, addr);
            if (!gnb) {
                ogs_error("amf_gnb_add() failed");
                ogs_sock_destroy(sock);
                ogs_free(addr);
            }
        } else {
            ogs_warn("gNB context duplicated with IP-address [%s]!!!",
                    OGS_ADDR(addr, buf));
            ogs_sock_destroy(sock);
            ogs_free(addr);
            ogs_warn("N2 Socket Closed");
        }

        break;

    case AMF_EVENT_NGAP_LO_SCTP_COMM_UP:
        sock = e->ngap.sock;
        ogs_assert(sock);
        addr = e->ngap.addr;
        ogs_assert(addr);

        max_num_of_ostreams = e->ngap.max_num_of_ostreams;

        gnb = amf_gnb_find_by_addr(addr);
        if (!gnb) {
            gnb = amf_gnb_add(sock, addr);
            if (!gnb) {
                ogs_error("amf_gnb_add() failed");
                ogs_free(addr);
                break;
            }
        } else {
            ogs_free(addr);
        }

        if (gnb->max_num_of_ostreams)
            gnb->max_num_of_ostreams =
                    ogs_min(max_num_of_ostreams, gnb->max_num_of_ostreams);
        else
            gnb->max_num_of_ostreams = max_num_of_ostreams;

        ogs_info("gNB-N2[%s] max_num_of_ostreams : %d",
            OGS_ADDR(gnb->sctp.addr, buf), gnb->max_num_of_ostreams);

        break;

    case AMF_EVENT_NGAP_LO_CONNREFUSED:
        sock = e->ngap.sock;
        ogs_assert(sock);
        addr = e->ngap.addr;
        ogs_assert(addr);

        gnb = amf_gnb_find_by_addr(addr);
        if (gnb) {
            ogs_info("gNB-N2[%s] connection refused!!!", OGS_ADDR(addr, buf));
            amf_sbi_send_deactivate_all_ue_in_gnb(
                    gnb, AMF_REMOVE_S1_CONTEXT_BY_LO_CONNREFUSED);
            amf_gnb_remove(gnb);
        } else {
            ogs_warn("gNB-N2[%s] connection refused, Already Removed!",
                    OGS_ADDR(addr, buf));
        }
        ogs_free(addr);

        break;
    case AMF_EVENT_NGAP_MESSAGE:
        sock = e->ngap.sock;
        ogs_assert(sock);
        addr = e->ngap.addr;
        ogs_assert(addr);
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        gnb = amf_gnb_find_by_addr(addr);
        ogs_free(addr);

        ogs_assert(gnb);
        ogs_assert(OGS_FSM_STATE(&gnb->sm));

        rc = ogs_ngap_decode(&ngap_message, pkbuf);
        if (rc == OGS_OK) {
            e->gnb_id = gnb->id;
            e->ngap.message = &ngap_message;
            ogs_fsm_dispatch(&gnb->sm, e);
        } else {
            ogs_error("Cannot decode NGAP message");
            r = ngap_send_error_indication(
                    gnb, NULL, NULL, NGAP_Cause_PR_protocol, 
                    NGAP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }

        ogs_ngap_free(&ngap_message);
        ogs_pkbuf_free(pkbuf);
        break;

    case AMF_EVENT_NGAP_TIMER:
        ran_ue = ran_ue_find_by_id(e->ran_ue_id);
        if (!ran_ue) {
            ogs_error("NG Context has already been removed");
            break;
        }

        switch (e->h.timer_id) {
        case AMF_TIMER_NG_DELAYED_SEND:
            pkbuf = e->pkbuf;
            ogs_assert(pkbuf);

            r = ngap_send_to_ran_ue(ran_ue, pkbuf);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            ogs_timer_delete(e->timer);
            break;
        case AMF_TIMER_NG_HOLDING:
            ogs_warn("Implicit NG release");
            ogs_warn("    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]",
                  (long long)ran_ue->ran_ue_ngap_id,
                  (long long)ran_ue->amf_ue_ngap_id);
            ngap_handle_ue_context_release_action(ran_ue);
            break;
        default:
            ogs_error("Unknown timer[%s:%d]",
                    amf_timer_get_name(e->h.timer_id), e->h.timer_id);
            break;
        }
        break;

    case AMF_EVENT_5GMM_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        ran_ue = ran_ue_find_by_id(e->ran_ue_id);
        if (!ran_ue) {
            ogs_error("NG Context has already been removed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        if (ogs_nas_5gmm_decode(&nas_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_nas_5gmm_decode() failed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        amf_ue = amf_ue_find_by_id(ran_ue->amf_ue_id);
        h.type = e->nas.type;

        /* The integrity verdict of this message, checked when queued */
        if (amf_ue) {
            amf_ue->mac_failed = e->nas.mac_failed;
            e->amf_ue_id = amf_ue->id;
        }

        if (amf_ue && amf_ue->registration_session_release_pending) {
            ogs_error("[%s] Ignore NAS message while registration session "
                    "release is pending", amf_ue->supi);
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /*
         * TS 24.501 4.4.4.3: on an established secure connection, discard
         * a Service Request if the regular NAS integrity header is absent
         * or verification failed.
         */
        if (amf_ue && amf_ue->integrity_verified &&
            e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
            nas_message.gmm.h.message_type == OGS_NAS_5GS_SERVICE_REQUEST &&
            (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
            ogs_warn("[%s] Discard unverified Service request",
                    amf_ue->supi ? amf_ue->supi : "Unknown");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /*
         * REGISTRATION REQUEST on an NG context that already belongs to
         * someone else. The 5GS counterpart of the same defect in the
         * MME, see mme-sm.c.
         *
         * Before moving verification ahead of binding:
         *   InitialUEMessage(5G-S-TMSI of A) -> ran_ue bound to A
         *   Registration Request(SUCI of B) on the same connection
         *     -> dispatched to A's context, not to B's
         *
         * The identity in the message is never looked at, so
         * amf_ue_set_suci() re-labels A's context as B, and once the
         * request is authenticated amf_ue_release_old_context() moves B's
         * sessions into it. If A still owns sessions, that hits
         *
         *     ogs_assert(ogs_list_empty(&amf_ue->sess_list));
         *
         * and the AMF aborts. If B is unknown to the AMF there is no
         * abort - A's sessions silently become B's instead.
         *
         * Any UE can get here; a stale 5G-GUTI is enough.
         *
         * So re-resolve the identity, and if it names someone else:
         *
         *   registered, or owns a session -> release, drop the message
         *   otherwise                     -> leave it, nothing to lose
         *
         * Release is the same teardown a RAN-initiated UE Context
         * Release Request gets: deactivate the sessions towards the SMF,
         * then release the NG context. Handing the NG context over
         * instead would leave A's user plane on a connection that now
         * serves B.
         *
         * A UE Context Transfer can leave a context with a SUPI and no
         * SUCI, so either index counts as an identity.
         */
        if (amf_ue &&
            (AMF_UE_HAVE_SUCI(amf_ue) || AMF_UE_HAVE_SUPI(amf_ue)) &&
            nas_message.gmm.h.message_type ==
                OGS_NAS_5GS_REGISTRATION_REQUEST) {
            amf_ue_t *registering_ue = NULL;

            /* TS 24.501 4.4.4.3: discard it before checking its identity */
            if (e->ngap.code == NGAP_ProcedureCode_id_UplinkNASTransport &&
                amf_ue->integrity_verified &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(amf_ue))) {
                ogs_warn("[%s] Discard unverified Registration request",
                        amf_ue->supi);
                ogs_pkbuf_free(pkbuf);
                break;
            }

            registering_ue = amf_ue_find_by_message(&nas_message, NULL);
            if (registering_ue != amf_ue &&
                (OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered) ||
                 ogs_list_count(&amf_ue->sess_list))) {
                int old_xact_count = 0, new_xact_count = 0;

                ogs_warn("Registration Request identity does not match "
                        "the associated NG context");
                ogs_warn("    Associated SUCI[%s] SUPI[%s] ue_id[%d] "
                        "sessions[%d]",
                        amf_ue->suci ? amf_ue->suci : "Unknown",
                        amf_ue->supi ? amf_ue->supi : "Unknown",
                        amf_ue->id, ogs_list_count(&amf_ue->sess_list));
                if (registering_ue)
                    ogs_warn("    Requested SUCI[%s] SUPI[%s] ue_id[%d] "
                            "sessions[%d]",
                            registering_ue->suci ?
                                registering_ue->suci : "Unknown",
                            registering_ue->supi ?
                                registering_ue->supi : "Unknown",
                            registering_ue->id,
                            ogs_list_count(&registering_ue->sess_list));
                else
                    ogs_warn("    Requested identity has no AMF-UE "
                            "context yet");
                ogs_warn("    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]",
                        (long long)ran_ue->ran_ue_ngap_id,
                        (long long)ran_ue->amf_ue_ngap_id);

                /* Same teardown as a RAN-initiated release request */
                CLEAR_AMF_UE_ALL_TIMERS(amf_ue);

                old_xact_count = amf_sess_xact_count(amf_ue);

                ran_ue->deactivation.group = NGAP_Cause_PR_nas;
                ran_ue->deactivation.cause = NGAP_CauseNas_normal_release;

                amf_sbi_send_deactivate_all_sessions(
                        ran_ue, amf_ue, AMF_UPDATE_SM_CONTEXT_DEACTIVATED,
                        NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release);

                new_xact_count = amf_sess_xact_count(amf_ue);

                if (old_xact_count == new_xact_count) {
                    /*
                     * Nothing was sent to the SMF, so release from here.
                     * Which action depends on what we are keeping:
                     *
                     *   registered -> NG_REMOVE_AND_UNLINK
                     *                 de-associates the RAN-UE and runs
                     *                 the mobile reachable timer, which
                     *                 is what ages the context out
                     *   otherwise  -> NG_CONTEXT_REMOVE, as in
                     *                 ngap_handle_initial_context_setup_
                     *                 failure(); the mobile reachable
                     *                 timer is only handled in the
                     *                 de-registered and registered
                     *                 states, so starting it here would
                     *                 fire into a state that ignores it
                     */
                    r = ngap_send_ran_ue_context_release_command(ran_ue,
                            NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
                            OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered) ?
                                NGAP_UE_CTX_REL_NG_REMOVE_AND_UNLINK :
                                NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                }

                ogs_pkbuf_free(pkbuf);
                break;
            }
        }

        if (!amf_ue) {
            amf_ue = bind_ue_to_new_ng_connection(
                    ran_ue, &nas_message, h, pkbuf);
            if (!amf_ue) {
                ogs_pkbuf_free(pkbuf);
                break;
            }
        }

        ogs_assert(amf_ue);
        ogs_assert(OGS_FSM_STATE(&amf_ue->sm));

        e->amf_ue_id = amf_ue->id;
        e->nas.message = &nas_message;

        /*
         * TS 24.501 8.2.16: a protected 5GS Service Request uses the
         * regular NAS security header, so h.integrity_protected also
         * covers Service Requests.
         * A discarded message leaves the secure exchange established.
         */
        if (h.integrity_protected && SECURITY_CONTEXT_IS_VALID(amf_ue))
            amf_ue->integrity_verified = true;
        else if (e->ngap.code == NGAP_ProcedureCode_id_InitialUEMessage)
            amf_ue->integrity_verified = false;

        ogs_fsm_dispatch(&amf_ue->sm, e);

        ogs_pkbuf_free(pkbuf);
        break;

    case AMF_EVENT_5GMM_TIMER:
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        if (!amf_ue) {
            ogs_error("UE(amf_ue) Context has already been removed");
            break;
        }

        ogs_assert(OGS_FSM_STATE(&amf_ue->sm));

        ogs_fsm_dispatch(&amf_ue->sm, e);
        break;

    default:
        ogs_error("No handler for event %s", amf_event_get_name(e));
        break;
    }

    /* The verdict was that of this NAS message only, whatever its fate */
    if (e->h.id == AMF_EVENT_5GMM_MESSAGE) {
        amf_ue = amf_ue_find_by_id(e->amf_ue_id);
        if (amf_ue)
            amf_ue->mac_failed = 0;
    }
}

typedef enum {
    CREATE_UE_CONTEXT,
    REUSE_UE_CONTEXT,
    REJECT_SERVICE_REQUEST,
    RELEASE_NEW_CONNECTION,
} ng_binding_action_e;

typedef enum {
    NAS_VERIFIED,
    NAS_CANNOT_VERIFY, /* No integrity protection or no matching NAS keys */
    NAS_BAD_MAC,        /* MAC mismatch on an unciphered request */
    NAS_DISCARD,        /* Replay or MAC failure on a ciphered request */
} nas_verification_result_e;

static bool can_verify_nas(const amf_ue_t *amf_ue,
        ogs_nas_security_header_type_t h,
        const ogs_nas_5gs_message_t *message)
{
    if (!gmm_has_integrity_protection(amf_ue, h))
        return false;

    /* Each request carries its ngKSI in a different IE. */
    switch (message->gmm.h.message_type) {
    case OGS_NAS_5GS_REGISTRATION_REQUEST:
    {
        const ogs_nas_5gs_registration_type_t *type =
            &message->gmm.registration_request.registration_type;

        return gmm_check_ngksi(amf_ue, type->tsc, type->ksi);
    }
    case OGS_NAS_5GS_SERVICE_REQUEST:
    {
        const ogs_nas_key_set_identifier_t *ngksi =
            &message->gmm.service_request.ngksi;

        return gmm_check_ngksi(amf_ue, ngksi->tsc, ngksi->value);
    }
    case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
    {
        const ogs_nas_de_registration_type_t *type =
            &message->gmm.deregistration_request_from_ue.de_registration_type;

        return gmm_check_ngksi(amf_ue, type->tsc, type->ksi);
    }
    default:
        return false;
    }
}

static bool has_serving_ng_context(const amf_ue_t *amf_ue)
{
    if (!CM_CONNECTED(amf_ue) ||
        OGS_FSM_CHECK(&amf_ue->sm, gmm_state_de_registered))
        return false;

    /*
     * A SUPI alone does not establish a serving connection. AKA can supply
     * it before Security Mode Complete transfers the old UE's sessions.
     * A new AUSF challenge clears security_context_available, but a verified
     * connection still needs protection before the first PDU session exists.
     */
    return amf_ue->security_context_available || amf_ue->integrity_verified ||
        amf_ue->can_restore_context || !ogs_list_empty(&amf_ue->sess_list);
}

/*
 * A successful decode alone does not prove that a MAC was checked.
 * Verify once, since accepting a MAC also advances the uplink NAS COUNT.
 */
static nas_verification_result_e verify_before_ng_reuse(
        amf_ue_t *amf_ue, const ran_ue_t *ran_ue,
        ogs_nas_security_header_type_t h, ogs_pkbuf_t *pkbuf,
        const ogs_nas_5gs_message_t *message)
{
    int r;
    const bool ciphered = h.ciphered;

    if (!can_verify_nas(amf_ue, h, message))
        return NAS_CANNOT_VERIFY;

    /* Check only the MAC here. Keep the original ciphering indication
     * for the failure decision, including when null ciphering is used. */
    h.ciphered = 0;
    r = nas_5gs_security_decode(amf_ue, h, pkbuf);
    if (r == OGS_OK && !amf_ue->mac_failed)
        return NAS_VERIFIED;

    ogs_warn("[%s] NAS verification failed on new NG context "
            "[AMF_UE_NGAP_ID:%lld, rv:%d, mac_failed:%d]",
            amf_ue->suci ? amf_ue->suci : "Unknown",
            (long long)ran_ue->amf_ue_ngap_id, r, amf_ue->mac_failed);

    /* Clear mac_failed so a failed request on the new connection
     * does not invalidate the existing UE security context. */
    amf_ue->mac_failed = 0;

    if (r != OGS_OK)
        return NAS_DISCARD; /* Replay detected by the NAS COUNT check */
    if (ciphered)
        return NAS_DISCARD; /* MAC failed on a ciphered request */

    /* Integrity only. A bad MAC may still allow fresh authentication. */
    return NAS_BAD_MAC;
}

/*
 * Decide which UE, if any, can use the new NG connection. For requests
 * that need verification, read the first matching row. Authentication
 * here means the UE is still connected on the original NG connection.
 *
 * Request                               CANNOT_VERIFY  BAD_MAC  VERIFIED
 * Registration during authentication    Release        Release  Reuse
 * Registration with a pending GUTI      Create         Release  Reuse
 * Registration on a serving UE          Create         Create   Reuse
 * Service during registration auth      Reject         Reject   Release
 * Other Service                         Reject         Reject   Reuse
 * Deregistration                        Release        Release  Reuse
 *
 * Create leaves the original UE in place. Release drops only the new
 * connection. Reject sends Service Reject (#9) on it before release.
 * NAS_DISCARD skips the table and always releases the new connection.
 */
static ng_binding_action_e prepare_ng_binding(
        amf_ue_t *amf_ue, const ran_ue_t *ran_ue,
        amf_ue_match_e match, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf, const ogs_nas_5gs_message_t *message)
{
    const uint8_t incoming_message_type = message->gmm.h.message_type;
    nas_verification_result_e result;
    uint8_t previous_message_type;
    bool authenticating;

    if (!amf_ue)
        return CREATE_UE_CONTEXT;

    previous_message_type = amf_ue->nas.message_type;

    /* Keep the original connection until the SMF replies arrive.
     * This takes precedence even over a pending GUTI match. */
    if (amf_ue->registration_session_release_pending) {
        ogs_error("[%s] Ignore new NG context while registration "
                "session release is pending", amf_ue->supi);
        return RELEASE_NEW_CONNECTION;
    }

    /* A first registration can be authenticating without any sessions. */
    authenticating = OGS_FSM_CHECK(&amf_ue->sm, gmm_state_authentication) &&
        CM_CONNECTED(amf_ue);
    if (authenticating)
        goto verify;

    /* Only a Registration Request can match a pending GUTI. */
    if (match == AMF_UE_MATCH_PENDING_GUTI)
        goto verify;

    if (incoming_message_type == OGS_NAS_5GS_REGISTRATION_REQUEST &&
        has_serving_ng_context(amf_ue))
        goto verify;

    /* Service and Deregistration need verification even for an idle UE.
     * Otherwise a discarded request would leave the UE connected. */
    if (incoming_message_type == OGS_NAS_5GS_SERVICE_REQUEST ||
        incoming_message_type == OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE)
        goto verify;

    /* For an ordinary Registration Request, leave mac_failed set on
     * a MAC mismatch so GMM can start fresh authentication. */
    h.ciphered = 0;
    if (h.integrity_protected &&
        nas_5gs_security_decode(amf_ue, h, pkbuf) != OGS_OK) {
        ogs_warn("[%s] nas_security_decode() failed", amf_ue->suci);
        amf_ue->mac_failed = 0;
        return RELEASE_NEW_CONNECTION;
    }

    return REUSE_UE_CONTEXT;

verify:
    result = verify_before_ng_reuse(amf_ue, ran_ue, h, pkbuf, message);
    if (result == NAS_DISCARD)
        return RELEASE_NEW_CONNECTION;

    if (incoming_message_type == OGS_NAS_5GS_SERVICE_REQUEST) {
        if (result != NAS_VERIFIED)
            return REJECT_SERVICE_REQUEST;

        /*
         * TS 24.501 5.6.1.1 and 7.4. The UE cannot start service during
         * registration on this access. Keep the registration connection
         * and release the new one without sending cause #9 for a valid MAC.
         * Check which procedure started authentication, since Service
         * Request itself can trigger authentication (5.6.1.3).
         */
        if (authenticating &&
            previous_message_type == OGS_NAS_5GS_REGISTRATION_REQUEST) {
            ogs_warn("[UE:%d] Release new NG connection for Service Request "
                    "during registration authentication [AMF_UE_NGAP_ID:%lld]",
                    amf_ue->id, (long long)ran_ue->amf_ue_ngap_id);
            return RELEASE_NEW_CONNECTION;
        }
    }

    /* A verified Deregistration Request can cancel registration in GMM. */
    if (result == NAS_VERIFIED)
        return REUSE_UE_CONTEXT;

    if (incoming_message_type == OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {
        if (result == NAS_CANNOT_VERIFY)
            ogs_error("[%s] Cannot verify Deregistration Request "
                    "on new NG context [AMF_UE_NGAP_ID:%lld]",
                    amf_ue->suci ? amf_ue->suci : "Unknown",
                    (long long)ran_ue->amf_ue_ngap_id);
        return RELEASE_NEW_CONNECTION;
    }

    /* Only unverified Registration Requests remain. A separate UE context
     * could replace the AUSF challenge on the existing connection (#5302).
     * Protect that challenge even when the request used a pending GUTI. */
    if (authenticating) {
        if (result == NAS_CANNOT_VERIFY)
            ogs_warn("[UE:%d] Cannot verify Registration Request during "
                    "authentication, releasing new NG connection "
                    "[AMF_UE_NGAP_ID:%lld]",
                    amf_ue->id, (long long)ran_ue->amf_ue_ngap_id);
        return RELEASE_NEW_CONNECTION;
    }

    /* Keep the pending GUTI exchange intact after a failed MAC. */
    if (match == AMF_UE_MATCH_PENDING_GUTI && result == NAS_BAD_MAC)
        return RELEASE_NEW_CONNECTION;

    /*
     * Authenticate separately if the keys are unavailable. This preserves
     * the original connection and sessions even if authentication fails.
     * A serving UE also takes this path on an unciphered MAC failure.
     * Security Mode Command then requests the original Registration
     * Request via RINMR (TS 24.501 4.4.4.3).
     */
    return CREATE_UE_CONTEXT;
}

static void activate_ng_connection(amf_ue_t *amf_ue, ran_ue_t *ran_ue)
{
    /*
     * TS23.502
     * 4.2.3.2 UE Triggered Service Request
     *
     * 4. [Conditional]
     * AMF to SMF: Nsmf_PDUSession_UpdateSMContext Request
     *
     * The AMF may receive a Service Request to establish another
     * NAS signalling connection via a NG-RAN while it has
     * maintained an old NAS signalling connection for UE still
     * via NG-RAN. In this case, AMF shall trigger the AN release
     * procedure toward the old NG-RAN to release the old NAS
     * signalling connection as defined in clause 4.2.6
     * with following logic:
     */

    /* If NAS(amf_ue_t) has already been associated with
     * older NG(ran_ue_t) context */
    if (CM_CONNECTED(amf_ue)) {
        /*
         * Issue #2786
         *
         * In cases where the UE sends an Integrity Un-Protected Registration
         * Request or Service Request, there is an issue of sending
         * a UEContextReleaseCommand for the OLD RAN Context.
         *
         * For example, if the UE switchs off and power-on after
         * the first connection, the 5G Core sends a UEContextReleaseCommand.
         *
         * However, since there is no RAN context for this on the gNB,
         * the gNB does not send a UEContextReleaseComplete,
         * so the deletion of the RAN Context does not function properly.
         *
         * To solve this problem, the 5G Core has been modified to implicitly
         * delete the RAN Context instead of sending a UEContextReleaseCommand.
         */
        HOLDING_NG_CONTEXT(amf_ue);
    }
    amf_ue_associate_ran_ue(amf_ue, ran_ue);

    /*
     * TS 24.501
     * 5.3.7 Handling of the periodic registration update timer
     *
     * The mobile reachable timer shall be stopped
     * when a NAS signalling connection is established for the UE.
     * The implicit de-registration timer shall be stopped
     * when a NAS signalling connection is established for the UE.
     */
    CLEAR_AMF_UE_TIMER(amf_ue->mobile_reachable);
    CLEAR_AMF_UE_TIMER(amf_ue->implicit_deregistration);
}

/*
 * Bind the incoming NG connection, or return NULL to discard its NAS message.
 * The caller owns pkbuf on all paths.
 */
static amf_ue_t *bind_ue_to_new_ng_connection(ran_ue_t *ran_ue,
        ogs_nas_5gs_message_t *message, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf)
{
    amf_ue_match_e match;
    amf_ue_t *amf_ue;
    ng_binding_action_e action;
    int r;

    amf_ue = amf_ue_find_by_message(message, &match);

    action = prepare_ng_binding(
            amf_ue, ran_ue, match, h, pkbuf, message);
    if (action == REJECT_SERVICE_REQUEST) {
        /* TS 24.501 4.4.4.3: reject on the new connection only (#9). */
        r = nas_5gs_send_service_reject(ran_ue, amf_ue,
                OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK);
        if (r != OGS_OK)
            ogs_error("[%s] Cannot send Service Reject "
                    "[AMF_UE_NGAP_ID:%lld, rv:%d]",
                    amf_ue->suci ? amf_ue->suci : "Unknown",
                    (long long)ran_ue->amf_ue_ngap_id, r);
        goto release;
    }

    if (action == RELEASE_NEW_CONNECTION)
        goto release;

    if (action == CREATE_UE_CONTEXT) {
        if (amf_ue) {
            ogs_info("[UE:%d] Keep existing UE context and authenticate "
                    "Registration separately [AMF_UE_NGAP_ID:%lld]",
                    amf_ue->id, (long long)ran_ue->amf_ue_ngap_id);
        }
        amf_ue = amf_ue_add(ran_ue);
        if (!amf_ue) {
            r = ngap_send_ran_ue_context_release_command(ran_ue,
                    NGAP_Cause_PR_misc,
                    NGAP_CauseMisc_control_processing_overload,
                    NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0);
            if (r != OGS_OK) {
                ogs_error("Cannot release NG context after UE allocation "
                        "failure [AMF_UE_NGAP_ID:%lld, rv:%d]",
                        (long long)ran_ue->amf_ue_ngap_id, r);
                ran_ue_remove(ran_ue);
            }
            return NULL;
        }
        ogs_assert(CM_IDLE(amf_ue));
    }

    activate_ng_connection(amf_ue, ran_ue);
    return amf_ue;

release:
    /* Only the new NG connection is released. A failed command may
     * not have started the holding timer, so remove it locally. */
    r = ngap_send_ran_ue_context_release_command(ran_ue,
            NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
            NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0);
    if (r != OGS_OK) {
        ogs_error("Cannot send UE Context Release Command "
                "[AMF_UE_NGAP_ID:%lld, rv:%d]",
                (long long)ran_ue->amf_ue_ngap_id, r);
        ran_ue_remove(ran_ue);
    }
    return NULL;
}
