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
#include "nnrf-handler.h"

void pcf_state_initial(ogs_fsm_t *s, pcf_event_t *e)
{
    pcf_sm_debug(e);

    ogs_assert(s);

    OGS_FSM_TRAN(s, &pcf_state_operational);
}

void pcf_state_final(ogs_fsm_t *s, pcf_event_t *e)
{
    pcf_sm_debug(e);
}

void pcf_state_operational(ogs_fsm_t *s, pcf_event_t *e)
{
    int rv;

    ogs_sbi_stream_t *stream = NULL;
    ogs_pool_id_t stream_id = OGS_INVALID_POOL_ID;
    ogs_sbi_request_t *request = NULL;

    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_message_t message;
    OpenAPI_policy_association_request_t *PolicyAssociationRequest = NULL;

    ogs_sbi_xact_t *sbi_xact = NULL;
    ogs_pool_id_t sbi_xact_id = OGS_INVALID_POOL_ID;

    int service_name_id = OpenAPI_service_name_NULL;
    OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;

    pcf_ue_am_t *pcf_ue_am = NULL;
    ogs_pool_id_t pcf_ue_am_id = OGS_INVALID_POOL_ID;
    pcf_ue_sm_t *pcf_ue_sm = NULL;
    pcf_sess_t *sess = NULL;
    ogs_pool_id_t sess_id = OGS_INVALID_POOL_ID;
    pcf_app_t *app_session = NULL;
    bool am_ue_allocation_failed = false;
    bool sm_context_allocation_failed = false;
    bool sm_ue_created = false;

    pcf_sm_debug(e);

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

        if (strcmp(message.h.api.version, OGS_SBI_API_V1) != 0) {
            ogs_error("Not supported version [%s]", message.h.api.version);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    &message, "Not supported version", NULL, NULL));
            ogs_sbi_message_free(&message);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                message.h.service.name);
        switch (service_name_id) {
        case OpenAPI_service_name_nnrf_nfm:

            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_NF_STATUS_NOTIFY)
                SWITCH(message.h.method)
                CASE(OGS_SBI_HTTP_METHOD_POST)
                    ogs_nnrf_nfm_handle_nf_status_notify(stream, &message);
                    break;

                DEFAULT
                    ogs_error("Invalid HTTP method [%s]", message.h.method);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_FORBIDDEN, &message,
                            "Invalid HTTP method", message.h.method, NULL));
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

        case OpenAPI_service_name_npcf_am_policy_control:
            PolicyAssociationRequest = message.PolicyAssociationRequest;
            if (!strcmp(message.h.method, OGS_SBI_HTTP_METHOD_POST) &&
                PolicyAssociationRequest &&
                ogs_supi_is_valid(PolicyAssociationRequest->supi) == false) {
                ogs_error("Invalid SUPI");
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                        "Invalid SUPI", NULL, NULL));
                break;
            }

            /* Reject an oversized list before finding or creating UE state. */
            if (PolicyAssociationRequest &&
                PolicyAssociationRequest->allowed_snssais &&
                PolicyAssociationRequest->allowed_snssais->count >
                    OGS_MAX_NUM_OF_SLICE) {
                ogs_error("Too many allowedSnssais [%ld:%d]",
                        PolicyAssociationRequest->allowed_snssais->count,
                        OGS_MAX_NUM_OF_SLICE);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_BAD_REQUEST, &message,
                        "Too many allowedSnssais", NULL, NULL));
                break;
            }

            SWITCH(message.h.method)
            CASE(OGS_SBI_HTTP_METHOD_POST)
                if (message.PolicyAssociationRequest &&
                    message.PolicyAssociationRequest->supi) {
                    pcf_ue_am = pcf_ue_am_find_by_supi(
                                message.PolicyAssociationRequest->supi);
                    if (!pcf_ue_am) {
                        pcf_ue_am = pcf_ue_am_add(
                            message.PolicyAssociationRequest->supi);
                        if (!pcf_ue_am)
                            am_ue_allocation_failed = true;
                    }
                }
                break;
            CASE(OGS_SBI_HTTP_METHOD_DELETE)
                if (message.h.resource.component[1]) {
                    pcf_ue_am = pcf_ue_am_find_by_association_id(
                                message.h.resource.component[1]);
                } else {
                    ogs_error("No Policy Association Id");
                }
                break;
            DEFAULT
            END

            if (!pcf_ue_am) {
                if (am_ue_allocation_failed) {
                    ogs_error("Cannot allocate PCF AM UE context [%s]",
                            message.PolicyAssociationRequest->supi);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                            &message, "Insufficient resources",
                            "Cannot allocate AM UE context",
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

            ogs_assert(OGS_FSM_STATE(&pcf_ue_am->sm));

            e->pcf_ue_am_id = pcf_ue_am->id;
            e->h.sbi.message = &message;
            ogs_fsm_dispatch(&pcf_ue_am->sm, e);
            if (OGS_FSM_CHECK(&pcf_ue_am->sm, pcf_am_state_exception)) {
                ogs_error("[%s] State machine exception", pcf_ue_am->supi);
                pcf_ue_am_remove(pcf_ue_am);
            } else if (OGS_FSM_CHECK(&pcf_ue_am->sm, pcf_am_state_deleted)) {
                ogs_debug("[%s] PCF-AM removed", pcf_ue_am->supi);
                pcf_ue_am_remove(pcf_ue_am);
            }
            break;

        case OpenAPI_service_name_npcf_smpolicycontrol:
            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_SM_POLICIES)
                if (!message.h.resource.component[1]) {
                    if (message.SmPolicyContextData &&
                        message.SmPolicyContextData->supi) {

                        if (ogs_pdu_session_id_is_valid(
                                message.SmPolicyContextData->
                                    pdu_session_id) == false &&
                            ogs_pdu_session_id_is_for_4g_only_ue(
                                message.SmPolicyContextData->
                                    pdu_session_id) == false) {
                            ogs_error("[%s:%d] Invalid PDU session identity",
                                    message.SmPolicyContextData->supi,
                                    message.SmPolicyContextData->
                                        pdu_session_id);
                            break;
                        }

                        if (ogs_supi_is_valid(
                                message.SmPolicyContextData->supi) == false) {
                            ogs_error("[%s:%d] Invalid SUPI",
                                    message.SmPolicyContextData->supi,
                                    message.SmPolicyContextData->
                                        pdu_session_id);
                            break;
                        }

                        pcf_ue_sm = pcf_ue_sm_find_by_supi(
                                    message.SmPolicyContextData->supi);
                        if (!pcf_ue_sm) {
                            if (!strcmp(message.h.method,
                                        OGS_SBI_HTTP_METHOD_POST)) {
                                pcf_ue_sm = pcf_ue_sm_add(
                                            message.SmPolicyContextData->supi);
                                if (!pcf_ue_sm) {
                                    sm_context_allocation_failed = true;
                                } else {
                                    sm_ue_created = true;
                                    ogs_debug("[%s:%d] PCF UE added",
                                        message.SmPolicyContextData->supi,
                                        message.SmPolicyContextData->
                                            pdu_session_id);
                                }
                            } else {
                                ogs_error("[%s:%d] Invalid HTTP method [%s]",
                                        message.SmPolicyContextData->supi,
                                        message.SmPolicyContextData->
                                            pdu_session_id,
                                        message.h.method);
                            }
                        }

                        if (pcf_ue_sm) {
                            sess = pcf_sess_find_by_psi(pcf_ue_sm, message.
                                    SmPolicyContextData->pdu_session_id);
                            if (!sess) {
                                if (!strcmp(message.h.method,
                                            OGS_SBI_HTTP_METHOD_POST)) {
                                    sess = pcf_sess_add(pcf_ue_sm, message.
                                        SmPolicyContextData->pdu_session_id);
                                    if (!sess) {
                                        sm_context_allocation_failed = true;
                                    } else
                                        ogs_debug("[%s:%d] PCF session added",
                                                    pcf_ue_sm->supi, sess->psi);
                                } else {
                                    ogs_error("[%s:%d] "
                                            "Invalid HTTP method [%s]",
                                            message.SmPolicyContextData->supi,
                                            message.SmPolicyContextData->
                                                pdu_session_id,
                                            message.h.method);
                                }
                            }
                        }
                    }
                } else {
                    sess = pcf_sess_find_by_sm_policy_id(
                            message.h.resource.component[1]);
                }
                break;

            DEFAULT
            END
            if (!sess) {
                if (sm_ue_created)
                    pcf_ue_sm_remove(pcf_ue_sm);
                if (sm_context_allocation_failed) {
                    ogs_error("[%s:%d] Cannot allocate PCF SM context",
                            message.SmPolicyContextData->supi,
                            message.SmPolicyContextData->pdu_session_id);
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                            &message, "Insufficient resources",
                            "Cannot allocate SM context",
                            "INSUFFICIENT_RESOURCES"));
                } else {
                    ogs_error("Not found [%s]", message.h.uri);
                /*
                 * TS29.512
                 * 4.2.2.2 SM Policy Association establishment
                 *
                 * If the user information received within the "supi" attribute
                 * is unknown, the PCF shall reject the request with an HTTP
                 * "400 Bad Request" response message including the "cause"
                 * attribute of ProblemDetails set to "USER_UNKNOWN".
                 */
                    ogs_assert(true ==
                        ogs_sbi_server_send_error(stream,
                            OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                            &message, "Not found",
                            message.h.uri, "USER_UNKNOWN"));
                }
                break;
            }

            ogs_assert(OGS_FSM_STATE(&sess->sm));

            e->sess_id = sess->id;
            e->h.sbi.message = &message;
            ogs_fsm_dispatch(&sess->sm, e);
            if (OGS_FSM_CHECK(&sess->sm, pcf_sm_state_exception)) {
                /* Clang scan-build SA: NULL pointer dereference:
                 * pcf_ue_sm=NULL, remove logging of pcf_ue_sm->supi. */
                ogs_error("[%s:%d] State machine exception",
                        pcf_ue_sm ? pcf_ue_sm->supi : "Unknown", sess->psi);
                PCF_SESS_CLEAR(sess);
            }
            break;

        case OpenAPI_service_name_npcf_policyauthorization:
            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_APP_SESSIONS)
                if (!message.h.resource.component[1]) {
                    if (message.AppSessionContext &&
                        message.AppSessionContext->asc_req_data &&
                        (message.AppSessionContext->asc_req_data->ue_ipv4 ||
                         message.AppSessionContext->asc_req_data->ue_ipv6)) {

                        if (!sess &&
                            message.AppSessionContext->asc_req_data->ue_ipv4)
                            sess = pcf_sess_find_by_ipv4addr(message.
                                    AppSessionContext->asc_req_data->ue_ipv4);
                        if (!sess &&
                            message.AppSessionContext->asc_req_data->ue_ipv6)
                            sess = pcf_sess_find_by_ipv6addr(message.
                                    AppSessionContext->asc_req_data->ue_ipv6);
                    }
                } else {
                    app_session = pcf_app_find_by_app_session_id(
                            message.h.resource.component[1]);
                    if (app_session)
                        sess = app_session->sess;
                }
                break;

            DEFAULT
            END

            if (!sess) {
                ogs_error("Not found [%s]", message.h.uri);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_NOT_FOUND,
                        &message, "Not found", message.h.uri, NULL));
                break;
            }

            ogs_assert(OGS_FSM_STATE(&sess->sm));

            e->sess_id = sess->id;
            e->app = app_session;
            e->h.sbi.message = &message;
            ogs_fsm_dispatch(&sess->sm, e);
            if (OGS_FSM_CHECK(&sess->sm, pcf_sm_state_exception)) {
                /* Clang scan-build SA: NULL pointer dereference:
                 * pcf_ue_sm=NULL, remove logging of pcf_ue_sm->supi. */
                ogs_error("[%s:%d] State machine exception",
                        pcf_ue_sm ? pcf_ue_sm->supi : "Unknown", sess->psi);
                PCF_SESS_CLEAR(sess);
            }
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

        if (strcmp(message.h.api.version, OGS_SBI_API_V1) != 0) {
            ogs_error("Not supported version [%s]", message.h.api.version);
            ogs_sbi_message_free(&message);
            ogs_sbi_response_free(response);
            break;
        }

        service_name_id = ogs_sbi_service_name_id_from_string(
                message.h.service.name);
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
                        pcf_nnrf_handle_nf_discover(sbi_xact, &message);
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
            CASE(OGS_SBI_RESOURCE_NAME_POLICY_DATA)
                SWITCH(message.h.resource.component[3])
                CASE(OGS_SBI_RESOURCE_NAME_AM_DATA)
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

                    pcf_ue_am_id = sbi_xact->sbi_object_id;
                    ogs_assert(pcf_ue_am_id >= OGS_MIN_POOL_ID &&
                            pcf_ue_am_id <= OGS_MAX_POOL_ID);

                    /*
                     * The AM policy FSM expects a stream ID in e->h.sbi.data,
                     * but the SBI client event initially carries a UDR
                     * transaction ID. Without a valid association, clear it
                     * to prevent an unrelated stream from being selected.
                     */
                    if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                        sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(sbi_xact->assoc_stream_id);
                    else
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

                    /*
                     * [Issue #5318]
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
                    if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_UE_TYPE) {
                        ogs_error("[%s] Response for non-UE transaction "
                                "[xact:%d,type:%d]",
                                message.h.service.name,
                                sbi_xact_id, sbi_xact->sbi_object_type);
                        break;
                    }

                    pcf_ue_am = pcf_ue_am_find_by_id(pcf_ue_am_id);
                    if (!pcf_ue_am) {
                        ogs_error("UE(pcf_ue_am) Context "
                                    "has already been removed");
                        ogs_sbi_xact_free(sbi_xact);
                        break;
                    }
                    ogs_sbi_xact_remove(sbi_xact);

                    e->pcf_ue_am_id = pcf_ue_am->id;
                    e->h.sbi.message = &message;

                    ogs_fsm_dispatch(&pcf_ue_am->sm, e);
                    if (OGS_FSM_CHECK(&pcf_ue_am->sm, pcf_am_state_exception)) {
                        ogs_error("[%s] State machine exception",
                                pcf_ue_am->supi);
                        pcf_ue_am_remove(pcf_ue_am);
                    }
                    break;

                CASE(OGS_SBI_RESOURCE_NAME_SM_DATA)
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
                     * The SM policy FSM also interprets this field as a
                     * stream ID. Do not leave the UDR transaction ID when
                     * there is no valid stream association.
                     */
                    if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                        sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(sbi_xact->assoc_stream_id);
                    else
                        e->h.sbi.data =
                            OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

                    /* [Issue #5318] See the owner type check for AM_DATA. */
                    if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_SESS_TYPE) {
                        ogs_error("[%s] Response for non-session transaction "
                                "[xact:%d,type:%d]",
                                message.h.service.name,
                                sbi_xact_id, sbi_xact->sbi_object_type);
                        break;
                    }

                    sess = pcf_sess_find_by_id(sess_id);
                    if (!sess) {
                        ogs_error("Session has already been removed");
                        ogs_sbi_xact_free(sbi_xact);
                        break;
                    }
                    ogs_sbi_xact_remove(sbi_xact);

                    pcf_ue_sm = pcf_ue_sm_find_by_id(sess->pcf_ue_sm_id);
                    ogs_assert(pcf_ue_sm);

                    e->sess_id = sess->id;
                    e->h.sbi.message = &message;

                    ogs_fsm_dispatch(&sess->sm, e);
                    if (OGS_FSM_CHECK(&sess->sm, pcf_sm_state_exception)) {
                        ogs_error("[%s:%d] State machine exception",
                                    pcf_ue_sm->supi, sess->psi);
                        PCF_SESS_CLEAR(sess);
                    }
                    break;

                DEFAULT
                    ogs_error("Invalid resource name [%s]",
                            message.h.resource.component[3]);
                    ogs_assert_if_reached();
                END
                break;

            DEFAULT
                ogs_error("Invalid resource name [%s]",
                        message.h.resource.component[0]);
                ogs_assert_if_reached();
            END
            break;

        case OpenAPI_service_name_nbsf_management:

            SWITCH(message.h.resource.component[0])
            CASE(OGS_SBI_RESOURCE_NAME_PCF_BINDINGS)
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

                sess_id = sbi_xact->sbi_object_id;
                ogs_assert(sess_id >= OGS_MIN_POOL_ID &&
                        sess_id <= OGS_MAX_POOL_ID);

                /*
                 * The BSF response also arrives with a transaction ID.
                 * Clear the event data if no originating stream is
                 * associated, so the policy FSM cannot use that ID
                 * to look up an unrelated stream.
                 */
                if (sbi_xact->assoc_stream_id >= OGS_MIN_POOL_ID &&
                    sbi_xact->assoc_stream_id <= OGS_MAX_POOL_ID)
                    e->h.sbi.data = OGS_UINT_TO_POINTER(
                            sbi_xact->assoc_stream_id);
                else
                    e->h.sbi.data =
                        OGS_UINT_TO_POINTER(OGS_INVALID_POOL_ID);

                /* [Issue #5318] See the owner type check for AM_DATA. */
                if (sbi_xact->sbi_object_type != OGS_SBI_OBJ_SESS_TYPE) {
                    ogs_error("[%s] Response for non-session transaction "
                            "[xact:%d,type:%d]",
                            message.h.service.name,
                            sbi_xact_id, sbi_xact->sbi_object_type);
                    break;
                }

                sess = pcf_sess_find_by_id(sess_id);
                if (!sess) {
                    ogs_error("Session has already been removed");
                    ogs_sbi_xact_free(sbi_xact);
                    break;
                }
                ogs_sbi_xact_remove(sbi_xact);

                pcf_ue_sm = pcf_ue_sm_find_by_id(sess->pcf_ue_sm_id);
                ogs_assert(pcf_ue_sm);

                e->sess_id = sess->id;
                e->h.sbi.message = &message;

                ogs_fsm_dispatch(&sess->sm, e);
                if (OGS_FSM_CHECK(&sess->sm, pcf_sm_state_exception)) {
                    ogs_error("[%s:%d] State machine exception",
                                pcf_ue_sm->supi, sess->psi);
                    PCF_SESS_CLEAR(sess);
                } else if (OGS_FSM_CHECK(&sess->sm, pcf_sm_state_deleted)) {
                    ogs_debug("[%s:%d] PCF session removed",
                                pcf_ue_sm->supi, sess->psi);
                    PCF_SESS_CLEAR(sess);
                }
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

            ogs_sbi_self()->nf_instance->load = pcf_instance_get_load();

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

            service_name = sbi_xact->service_name;

            switch (sbi_xact->sbi_object_type) {
            case OGS_SBI_OBJ_UE_TYPE:
                pcf_ue_am_id = sbi_xact->sbi_object_id;
                ogs_assert(pcf_ue_am_id >= OGS_MIN_POOL_ID &&
                        pcf_ue_am_id <= OGS_MAX_POOL_ID);

                pcf_ue_am = pcf_ue_am_find_by_id(pcf_ue_am_id);
                if (!pcf_ue_am) {
                    ogs_error("UE context [%d] has already been removed",
                            pcf_ue_am_id);
                    ogs_sbi_xact_free(sbi_xact);
                    break;
                }
                ogs_sbi_xact_remove(sbi_xact);
                ogs_error("[%s] Cannot receive SBI message", pcf_ue_am->supi);
                break;

            case OGS_SBI_OBJ_SESS_TYPE:
                sess_id = sbi_xact->sbi_object_id;
                ogs_assert(sess_id >= OGS_MIN_POOL_ID &&
                        sess_id <= OGS_MAX_POOL_ID);

                sess = pcf_sess_find_by_id(sess_id);
                if (!sess) {
                    ogs_error("Session [%d] has already been removed", sess_id);
                    ogs_sbi_xact_free(sbi_xact);
                    break;
                }
                ogs_sbi_xact_remove(sbi_xact);
                ogs_error("[%d] Cannot receive SBI message", sess->psi);
                break;

            default:
                ogs_fatal("Not implemented [%s:%d]",
                    OpenAPI_service_name_ToString(service_name),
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
        ogs_error("No handler for event %s", pcf_event_get_name(e));
        break;
    }
}
