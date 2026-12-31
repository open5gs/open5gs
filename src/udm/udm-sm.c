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
#include "nnrf-handler.h"

void udm_state_initial(ogs_fsm_t *s, udm_event_t *e)
{
    udm_sm_debug(e);

    ogs_assert(s);

    OGS_FSM_TRAN(s, &udm_state_operational);
}

void udm_state_final(ogs_fsm_t *s, udm_event_t *e)
{
    udm_sm_debug(e);
}

void udm_state_operational(ogs_fsm_t *s, udm_event_t *e)
{
    int rv;
    int service_name_id = OpenAPI_service_name_NULL;
    const char *api_version = NULL;
    char *supi = NULL;
    bool ue_allocation_failed = false;
    int psi = OGS_PDU_SESSION_ID_UNASSIGNED;

    ogs_sbi_stream_t *stream = NULL;
    ogs_pool_id_t stream_id = OGS_INVALID_POOL_ID;
    ogs_sbi_request_t *request = NULL;

    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_message_t message;
    ogs_sbi_xact_t *sbi_xact = NULL;
    ogs_pool_id_t sbi_xact_id = OGS_INVALID_POOL_ID;

    udm_ue_t *udm_ue = NULL;
    ogs_pool_id_t udm_ue_id = OGS_INVALID_POOL_ID;
    udm_sess_t *sess = NULL;
    ogs_pool_id_t sess_id = OGS_INVALID_POOL_ID;

    udm_sm_debug(e);

    ogs_assert(s);

    switch (e->h.id) {
    case OGS_FSM_ENTRY_SIG:
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    case OGS_EVENT_SBI_SERVER:
        request = e->h.sbi.request;
        ogs_assert(request);

        stream_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
        ogs_assert(stream_id >= OGS_MIN_POOL_ID &&
                stream_id <= OGS_MAX_POOL_ID);

        stream = ogs_sbi_stream_find_by_id(stream_id);
        if (!stream) {
            ogs_error("STREAM has already been removed [%d]", stream_id);
            break;
        }

        rv = ogs_sbi_parse_request(&message, request);
        if (rv != OGS_OK) {
            /* 'message' buffer is released in ogs_sbi_parse_request() */
            ogs_error("cannot parse HTTP message");
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    NULL, "cannot parse HTTP message", NULL, NULL));
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                message.h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nudm_sdm:
            api_version = OGS_SBI_API_V2;
            break;
        default:
            api_version = OGS_SBI_API_V1;
        }

        if (strcmp(message.h.api.version, api_version) != 0) {
            ogs_error("Not supported version [%s]", message.h.api.version);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    &message, "Not supported version", NULL, NULL));
            ogs_sbi_message_free(&message);
            break;
        }

        switch (service_name_id) {
        case OpenAPI_service_name_nnrf_nfm:

            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_STATUS_NOTIFY)
                SWITCH(message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_nnrf_nfm_handle_nf_status_notify(stream, &message);
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]",
                            message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_FORBIDDEN, &message,
                            "Invalid HTTP method", message.h.method,
                            NULL));
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        message.h.resource.component[0]);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                        "Unknown resource name",
                        message.h.resource.component[0], NULL));
            END
            break;

        case OpenAPI_service_name_nudm_ueau:
        case OpenAPI_service_name_nudm_uecm:
        case OpenAPI_service_name_nudm_sdm:
            if (!message.h.resource.component[0]) {
                ogs_error("Not found [%s]", message.h.method);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_NOT_FOUND,
                        &message, "Not found", message.h.method, NULL));
                break;
            }

            if (!message.param.num_of_dataset_names) {
                if (!message.h.resource.component[1]) {
                    ogs_error("Invalid resource name [%s]", message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                            &message, "Invalid resource name", message.h.method,
                            NULL));
                    break;
                }

                SWITCH(message.h.resource.component[1])
                CASE(OGS_SBI_RESOURCE_NAME_AUTH_EVENTS)
                    if (message.h.resource.component[2]) {
                        udm_ue = udm_ue_find_by_ctx_id(
                                message.h.resource.component[2]);
                    }
                DEFAULT
                END
            }

            if (!udm_ue) {
                supi = ogs_supi_from_supi_or_suci(
                    message.h.resource.component[0]);
                if (supi && ogs_supi_is_valid(supi) == false) {
                    ogs_error("Invalid SUPI [%s]", supi);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                            "Invalid SUPI", supi, NULL));
                    ogs_free(supi);
                    break;
                }
                if (supi) {
                    udm_ue = udm_ue_find_by_supi(supi);
                }
                if (supi && !udm_ue) {
                    SWITCH(message.h.method)
                    CASE(OGS_SBI_HTTP_METHOD_POST)
                    CASE(OGS_SBI_HTTP_METHOD_GET)
                        udm_ue = udm_ue_add(message.h.resource.component[0]);
                        if (!udm_ue)
                            ue_allocation_failed = true;
                        break;

                    CASE(OGS_SBI_HTTP_METHOD_PUT)
                        /*
                         * Re-registration can skip authentication, so this
                         * AMF registration PUT may be the first request for
                         * the UE after its old context was released.
                         */
                        if (service_name_id == OpenAPI_service_name_nudm_uecm &&
                            message.h.resource.component[1] &&
                            !strcmp(message.h.resource.component[1],
                                OGS_SBI_RESOURCE_NAME_REGISTRATIONS) &&
                            message.h.resource.component[2] &&
                            !strcmp(message.h.resource.component[2],
                                OGS_SBI_RESOURCE_NAME_AMF_3GPP_ACCESS) &&
                            !message.h.resource.component[3]) {
                            udm_ue = udm_ue_add(
                                    message.h.resource.component[0]);
                            if (!udm_ue)
                                ue_allocation_failed = true;
                        }
                        break;

                    DEFAULT
                        ogs_error("Invalid HTTP method [%s]", message.h.method);
                    END
                }
                ogs_free(supi);
            }

            if (!udm_ue) {
                if (ue_allocation_failed) {
                    ogs_error("Cannot allocate UDM UE context [%s]",
                            message.h.resource.component[0]);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                            &message, "Insufficient resources",
                            "Cannot allocate UE context",
                            "INSUFFICIENT_RESOURCES"));
                } else {
                    ogs_error("Not found [%s]", message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_NOT_FOUND,
                            &message, "Not found", message.h.method, NULL));
                }
                break;
            }

            if (service_name_id == OpenAPI_service_name_nudm_ueau &&
                message.h.resource.component[1] &&
                !strcmp(message.h.resource.component[1],
                    OGS_SBI_RESOURCE_NAME_AUTH_EVENTS) &&
                !strcmp(message.h.method, OGS_SBI_HTTP_METHOD_PUT)) {
                if (!message.h.resource.component[2] ||
                    strcmp(message.h.resource.component[2], udm_ue->ctx_id) ||
                    strcmp(message.h.resource.component[0], udm_ue->supi) ||
                    !udm_ue->auth_event) {
                    ogs_error("[%s] Authentication event not found",
                        message.h.resource.component[0]);
                    ogs_assert(true == ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_NOT_FOUND, &message,
                        "Authentication event not found",
                        message.h.resource.component[0], NULL));
                    break;
                }
            }

            SWITCH(message.h.resource.component[2])
            CASE(OGS_SBI_RESOURCE_NAME_SMF_REGISTRATIONS)
                if (!message.h.resource.component[3]) {
                    ogs_error("[%s] No pduSessionId", udm_ue->supi);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                            "No pduSessionId", message.h.method, NULL));
                    break;
                }

                psi = ogs_pdu_session_id_from_string(
                        message.h.resource.component[3]);
                if (ogs_pdu_session_id_is_valid(psi) == false &&
                    ogs_pdu_session_id_is_for_4g_only_ue(psi) == false) {
                    ogs_error("Invalid PDU Session Identity [%s]",
                            message.h.resource.component[3]);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                            &message, "Invalid PDU Session Identity",
                            message.h.resource.component[3], NULL));
                    break;
                }

                sess = udm_sess_find_by_psi(udm_ue, psi);
                if (!sess) {
                    sess = udm_sess_add(udm_ue, psi);
                    if (!sess) {
                        ogs_error("[%s:%d] Cannot allocate UDM session context",
                                udm_ue->supi, psi);
                        ogs_assert(true ==
                            ogs_sbi_server_send_error(stream,
                                OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                                &message, "Insufficient resources",
                                "Cannot allocate session context",
                                "INSUFFICIENT_RESOURCES"));
                        break;
                    }
                    ogs_debug("[%s:%d] UDM session added",
                            udm_ue->supi, sess->psi);
                }

                ogs_assert(sess);
                ogs_assert(OGS_FSM_STATE(&sess->sm));

                e->sess_id = sess->id;
                e->h.sbi.message = &message;
                ogs_fsm_dispatch(&sess->sm, e);
                if (OGS_FSM_CHECK(&sess->sm, udm_sess_state_exception)) {
                    ogs_error("[%s:%d] State machine exception",
                            udm_ue->suci, sess->psi);
                    udm_sess_remove(sess);
                }
                break;

            DEFAULT
                ogs_assert(OGS_FSM_STATE(&udm_ue->sm));

                e->udm_ue_id = udm_ue->id;
                e->h.sbi.message = &message;
                ogs_fsm_dispatch(&udm_ue->sm, e);
                if (OGS_FSM_CHECK(&udm_ue->sm, udm_ue_state_exception)) {
                    ogs_error("[%s] State machine exception", udm_ue->suci);
                    udm_ue_remove(udm_ue);
                } else if (OGS_FSM_CHECK(
                            &udm_ue->sm, udm_ue_state_deregistered)) {
                    ogs_info("[%s] Release UE context", udm_ue->supi);
                    udm_ue_remove(udm_ue);
                }
            END
            break;

        default:
            ogs_error("Invalid API name [%s]", message.h.service.name);
            ogs_assert(true ==
                ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                    "Invalid API name", message.h.service.name, NULL));
        }

        /* In lib/sbi/server.c, notify_completed() releases 'request' buffer. */
        ogs_sbi_message_free(&message);
        break;

    case OGS_EVENT_SBI_CLIENT:
        ogs_assert(e);

        response = e->h.sbi.response;
        ogs_assert(response);
        rv = ogs_sbi_parse_response(&message, response);
        if (rv != OGS_OK) {
            ogs_error("cannot parse HTTP response");
            ogs_sbi_message_free(&message);
            ogs_sbi_response_free(response);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                message.h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nudm_sdm:
            api_version = OGS_SBI_API_V2;
            break;
        default:
            api_version = OGS_SBI_API_V1;
        }

        if (strcmp(message.h.api.version, api_version) != 0) {
            ogs_error("Not supported version [%s]", message.h.api.version);
            ogs_sbi_message_free(&message);
            ogs_sbi_response_free(response);
            break;
        }

        switch (service_name_id) {
        case OpenAPI_service_name_nnrf_nfm:

            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_INSTANCES)
                nf_instance = e->h.sbi.data;
                ogs_assert(nf_instance);

                /* Dispatch only while the NF instance FSM is active. */
                if (OGS_FSM_STATE(&nf_instance->sm)) {
                    e->h.sbi.message = &message;
                    ogs_fsm_dispatch(&nf_instance->sm, e);
                } else
                    ogs_warn("NF instance FSM has been finalized");

                break;

            CASE(OGS_SBI_RESOURCE_NAME_SUBSCRIPTIONS)
                ogs_nnrf_nfm_handle_nf_status_subscription_response(
                        &message, e->h.sbi.data);
                break;
            
            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nnrf_disc:
            SWITCH(message.h.resource.component[0])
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

                SWITCH(message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_GET)
                    if (message.res_status == OGS_SBI_HTTP_STATUS_OK)
                        udm_nnrf_handle_nf_discover(sbi_xact, &message);
                    else
                        ogs_error("HTTP response error [%d]",
                                message.res_status);
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", message.h.method);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nudr_dr:
            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_SUBSCRIPTION_DATA)
                SWITCH(message.h.resource.component[3])
                CASE(OGS_SBI_RESOURCE_NAME_SMF_REGISTRATIONS)
                    sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
                    ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                            sbi_xact_id <= OGS_MAX_POOL_ID);

                    sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                    if (!sbi_xact) {
                        /* CLIENT_WAIT timer could remove SBI transaction
                         * before receiving SBI message */
                        ogs_error(
                                "SBI transaction has already been removed [%d]",
                                sbi_xact_id);
                        break;
                    }

                    sess_id = sbi_xact->sbi_object_id;
                    ogs_assert(sess_id >= OGS_MIN_POOL_ID &&
                            sess_id <= OGS_MAX_POOL_ID);

                    /*
                     * The SBI client event initially carries a UDR transaction
                     * ID, but the session FSM expects an HTTP stream ID.
                     * Although UDM normally associates these requests with a
                     * stream, clear the ID if no valid association exists.
                     * Otherwise, the transaction ID could match another stream.
                     */
                    if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                        sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(sbi_xact->assoc_stream_id);
                    else
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

                    /*
                     * [Issue #5319]
                     *
                     * The resource in the response URI selects this branch,
                     * not the transaction. UE and session pool IDs both
                     * start at 1, so looking up the owner ID in the wrong
                     * pool can find an unrelated context, and
                     * ogs_sbi_xact_remove() would then unlink the
                     * transaction from an owner that may already be freed
                     * or reused by another context. Check the owner type
                     * first, as the CLIENT_WAIT timeout path does.
                     *
                     * On mismatch, drop only the response and leave the
                     * transaction to its owner. Its t_response timer is
                     * still running, so the CLIENT_WAIT timeout path
                     * releases it by sbi_object_type, or frees it if the
                     * owner has been removed.
                     */
                    if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_SESS_TYPE) {
                        ogs_error("[%s] Response for non-session transaction "
                                "[xact:%d,type:%d]",
                                message.h.service.name,
                                sbi_xact_id, sbi_xact->sbi_object_type);
                        break;
                    }

                    sess = udm_sess_find_by_id(sess_id);
                    if (!sess) {
                        ogs_error("SESS Context has already been removed");
                        ogs_sbi_xact_free(sbi_xact);
                        break;
                    }
                    ogs_sbi_xact_remove(sbi_xact);

                    udm_ue = udm_ue_find_by_id(sess->udm_ue_id);
                    if (!udm_ue) {
                        ogs_error("UE Context has already been removed");
                        break;
                    }

                    e->sess_id = sess->id;
                    e->h.sbi.message = &message;

                    /*
                     * An SMF deregistration can be the last operation for
                     * a purged UE. Its xact was removed above. Let the
                     * session FSM reply to the SMF before releasing the UE.
                     */
                    ogs_fsm_dispatch(&sess->sm, e);
                    if (OGS_FSM_CHECK(&sess->sm, udm_sess_state_exception)) {
                        ogs_error("[%s:%d] State machine exception",
                                udm_ue->suci, sess->psi);
                        udm_sess_remove(sess);
                    } else if (udm_ue_is_deregistered(udm_ue)) {
                        ogs_info("[%s] Release UE context", udm_ue->supi);
                        udm_ue_remove(udm_ue);
                    }
                    break;

                DEFAULT
                    sbi_xact_id = OGS_POINTER_TO_UINT(e->h.sbi.data);
                    ogs_assert(sbi_xact_id >= OGS_MIN_POOL_ID &&
                            sbi_xact_id <= OGS_MAX_POOL_ID);

                    sbi_xact = ogs_sbi_xact_find_by_id(sbi_xact_id);
                    if (!sbi_xact) {
                        /* CLIENT_WAIT timer could remove SBI transaction
                         * before receiving SBI message */
                        ogs_error(
                                "SBI transaction has already been removed [%d]",
                                sbi_xact_id);
                        break;
                    }

                    udm_ue_id = sbi_xact->sbi_object_id;
                    ogs_assert(udm_ue_id >= OGS_MIN_POOL_ID &&
                            udm_ue_id <= OGS_MAX_POOL_ID);

                    /*
                     * The UE FSM also expects a stream ID, not the original
                     * UDR transaction ID. Clear it if there is no valid
                     * stream association to avoid using an unrelated stream.
                     */
                    if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                        sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(sbi_xact->assoc_stream_id);
                    else
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

                    e->h.sbi.state = sbi_xact->state;

                    /* [Issue #5319] See the owner type check for
                     * SMF_REGISTRATIONS. */
                    if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_UE_TYPE) {
                        ogs_error("[%s] Response for non-UE transaction "
                                "[xact:%d,type:%d]",
                                message.h.service.name,
                                sbi_xact_id, sbi_xact->sbi_object_type);
                        break;
                    }

                    udm_ue = udm_ue_find_by_id(udm_ue_id);
                    if (!udm_ue) {
                        ogs_error("UE Context has already been removed");
                        ogs_sbi_xact_free(sbi_xact);
                        break;
                    }
                    ogs_sbi_xact_remove(sbi_xact);

                    e->udm_ue_id = udm_ue->id;
                    e->h.sbi.message = &message;

                    /*
                     * On UDR 204 for authentication result removal, the UE
                     * FSM clears auth_event and replies to the AUSF. Check
                     * after dispatch so this response can release the UE
                     * when the SMF and SDM cleanup has already finished.
                     */
                    ogs_fsm_dispatch(&udm_ue->sm, e);
                    if (OGS_FSM_CHECK(&udm_ue->sm, udm_ue_state_exception)) {
                        ogs_warn("[%s] State machine exception", udm_ue->suci);
                        udm_ue_remove(udm_ue);
                    } else if (udm_ue_is_deregistered(udm_ue)) {
                        ogs_info("[%s] Release UE context", udm_ue->supi);
                        udm_ue_remove(udm_ue);
                    }
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        default:
            ogs_error("Invalid API name [%s]", message.h.service.name);
            ogs_assert_if_reached();
        }

        ogs_sbi_message_free(&message);
        ogs_sbi_response_free(response);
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

            ogs_sbi_self()->nf_instance->load = get_ue_load();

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

            stream_id = sbi_xact->assoc_stream_id;
            ogs_assert(stream_id >= OGS_MIN_POOL_ID &&
                    stream_id <= OGS_MAX_POOL_ID);
            stream = ogs_sbi_stream_find_by_id(stream_id);

            switch (sbi_xact->sbi_object_type) {
            case OGS_SBI_OBJ_UE_TYPE:
                udm_ue_id = sbi_xact->sbi_object_id;
                udm_ue = udm_ue_find_by_id(udm_ue_id);
                if (!udm_ue) {
                    ogs_error("UE context [%d] has already been removed",
                            udm_ue_id);
                    ogs_sbi_xact_free(sbi_xact);
                    break;
                }
                ogs_sbi_xact_remove(sbi_xact);
                break;
            case OGS_SBI_OBJ_SESS_TYPE:
                sess_id = sbi_xact->sbi_object_id;
                sess = udm_sess_find_by_id(sess_id);
                if (!sess) {
                    ogs_error("Session [%d] has already been removed", sess_id);
                    ogs_sbi_xact_free(sbi_xact);
                    break;
                }
                ogs_sbi_xact_remove(sbi_xact);
                break;
            default:
                ogs_fatal("Not implemented [%s:%d]",
                        OpenAPI_service_name_ToString(sbi_xact->service_name),
                        sbi_xact->sbi_object_type);
                ogs_assert_if_reached();
            }

            ogs_error("Cannot receive SBI message");

            if (!stream) {
                ogs_error("STREAM has already been removed [%d]", stream_id);
                break;
            }
            ogs_assert(true ==
                ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT, NULL,
                    "Cannot receive SBI message", NULL, NULL));
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    ogs_timer_get_name(e->h.timer_id), e->h.timer_id);
        }
        break;

    default:
        ogs_error("No handler for event %s", udm_event_get_name(e));
        break;
    }
}
