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
#include "n5geir-build.h"

int amf_sbi_open(void)
{
    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_nf_service_t *service = NULL;

    /* Initialize SELF NF instance */
    nf_instance = ogs_sbi_self()->nf_instance;
    ogs_assert(nf_instance);
    ogs_sbi_nf_fsm_init(nf_instance);

    /* Build NF instance information. It will be transmitted to NRF. */
    ogs_sbi_nf_instance_build_default(nf_instance);
    ogs_sbi_nf_instance_add_allowed_nf_type(nf_instance, OpenAPI_nf_type_SCP);
    ogs_sbi_nf_instance_add_allowed_nf_type(nf_instance, OpenAPI_nf_type_SMF);
    ogs_sbi_nf_instance_add_allowed_nf_type(nf_instance, OpenAPI_nf_type_AMF);

    /* Build NF service information. It will be transmitted to NRF. */
    if (ogs_sbi_nf_service_is_available(OpenAPI_service_name_namf_comm)) {
        service = ogs_sbi_nf_service_build_default(
                    nf_instance, OpenAPI_service_name_namf_comm);
        ogs_assert(service);
        ogs_sbi_nf_service_add_version(
                    service, OGS_SBI_API_V1, OGS_SBI_API_V1_0_0, NULL);
        ogs_sbi_nf_service_add_allowed_nf_type(service, OpenAPI_nf_type_SMF);
        ogs_sbi_nf_service_add_allowed_nf_type(service, OpenAPI_nf_type_AMF);
    }

    /* Initialize NRF NF Instance */
    nf_instance = ogs_sbi_self()->nrf_instance;
    if (nf_instance)
        ogs_sbi_nf_fsm_init(nf_instance);

    /* Setup Subscription-Data */
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_SEPP, OpenAPI_service_name_NULL);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_nausf_auth);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_nudm_uecm);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_nudm_sdm);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_npcf_am_policy_control);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_nsmf_pdusession);
    ogs_sbi_subscription_spec_add(
            OpenAPI_nf_type_NULL, OpenAPI_service_name_nnssf_nsselection);
    if (amf_self()->eir.enabled)
        ogs_sbi_subscription_spec_add(
                OpenAPI_nf_type_NULL, OpenAPI_service_name_n5g_eir_eic);

    if (ogs_sbi_server_start_all(ogs_sbi_server_handler) != OGS_OK)
        return OGS_ERROR;

    return OGS_OK;
}

void amf_sbi_close(void)
{
    ogs_sbi_client_stop_all();
    ogs_sbi_server_stop_all();
}

bool amf_sbi_send_request(
        ogs_sbi_nf_instance_t *nf_instance, ogs_sbi_xact_t *xact)
{
    ogs_assert(nf_instance);
    ogs_assert(xact);
    return ogs_sbi_send_request_to_nf_instance(nf_instance, xact);
}

/* Only the current vector request or confirmation belongs to this AKA. */
void amf_ue_cancel_auth_xact(amf_ue_t *amf_ue)
{
    ogs_sbi_xact_t *xact;
    ogs_pool_id_t id;

    ogs_assert(amf_ue);
    id = amf_ue->confirmation_for_5g_aka.xact_id;
    if (id != OGS_INVALID_POOL_ID) {
        xact = ogs_sbi_xact_find_by_id(id);
        if (xact)
            ogs_sbi_xact_remove(xact);
        amf_ue->confirmation_for_5g_aka.xact_id = OGS_INVALID_POOL_ID;
    }
}

int amf_ue_sbi_discover_and_send(
        OpenAPI_service_name_e service_name,
        ogs_sbi_discovery_option_t *discovery_option,
        ogs_sbi_request_t *(*build)(amf_ue_t *amf_ue, void *data),
        amf_ue_t *amf_ue, int state, void *data)
{
    int r, rv;
    ogs_sbi_xact_t *xact = NULL;
    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;

    ogs_assert(service_name);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_name);
    ogs_assert(target_nf_type);
    ogs_assert(amf_ue);
    ogs_assert(build);

    if ((target_nf_type == OpenAPI_nf_type_AUSF ||
        target_nf_type == OpenAPI_nf_type_UDM) &&
        ogs_sbi_plmn_id_in_vplmn(&amf_ue->home_plmn_id) == true) {
        int i;

        if (!discovery_option) {
            discovery_option = ogs_sbi_discovery_option_new();
            ogs_assert(discovery_option);
        }

        ogs_sbi_discovery_option_add_target_plmn_list(
                discovery_option, &amf_ue->home_plmn_id);

        ogs_assert(ogs_local_conf()->num_of_serving_plmn_id);
        for (i = 0; i < ogs_local_conf()->num_of_serving_plmn_id; i++) {
            ogs_sbi_discovery_option_add_requester_plmn_list(
                    discovery_option, &ogs_local_conf()->serving_plmn_id[i]);
        }
    }

    if (build == amf_nausf_auth_build_authenticate) {
        /* A fresh vector request supersedes the previous challenge. */
        amf_ue_cancel_auth_xact(amf_ue);
        CLEAR_AMF_UE_TIMER(amf_ue->t3560);
        CLEAR_5G_AKA_PENDING(amf_ue);
        state = AMF_AUTH_VECTOR;
    } else if (build == amf_nausf_auth_build_authenticate_confirmation && !state)
        state = AMF_AUTH_CONFIRM;

    xact = ogs_sbi_xact_add(
            amf_ue->id, &amf_ue->sbi, service_name, discovery_option,
            (ogs_sbi_build_f)build, amf_ue, data);
    if (!xact) {
        ogs_error("[UE:%d] Cannot create %s transaction [state:%d]",
                amf_ue->id, OpenAPI_service_name_ToString(service_name), state);
        rv = OGS_ERROR;
        goto failure;
    }

    xact->state = state;
    rv = ogs_sbi_discover_and_send(xact);
    if (rv != OGS_OK) {
        ogs_error("[UE:%d] Cannot dispatch %s request [state:%d,rv:%d]",
                amf_ue->id, OpenAPI_service_name_ToString(service_name),
                state, rv);
        ogs_sbi_xact_remove(xact);
        goto failure;
    }

    if (AMF_AUTH_XACT_STATE(service_name, state))
        amf_ue->confirmation_for_5g_aka.xact_id = xact->id;
    else if (build == amf_nausf_auth_build_authenticate_delete &&
            state == AMF_UE_INITIATED_DE_REGISTERED)
        amf_ue->confirmation_for_5g_aka.delete_xact_id = xact->id;
    return OGS_OK;

failure:
    if (AMF_AUTH_XACT_STATE(service_name, state)) {
        amf_ue->confirmation_for_5g_aka.xact_id = OGS_INVALID_POOL_ID;
        if (state != AMF_AUTH_VECTOR)
            CLEAR_5G_AKA_PENDING(amf_ue);
        /* The authentication FSM handles a failed null PUT itself. */
        if (AMF_AUTH_FAILURE_REPORT(state))
            return rv;
    }

    /* Discovery or dispatch failed locally. Return the existing NAS cause
     * to the UE without assuming an HTTP response from the peer. */
    r = nas_5gs_send_gmm_reject(ran_ue_find_by_id(amf_ue->ran_ue_id),
            amf_ue, OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED);
    if (r != OGS_OK)
        ogs_error("[UE:%d] Cannot send NAS reject after %s request failed [%d]",
                amf_ue->id, OpenAPI_service_name_ToString(service_name), r);
    return rv;
}

/* The UE FSM applies failure_action instead of the generic SBI reject. */
int amf_ue_sbi_discover_and_send_eir(amf_ue_t *amf_ue)
{
    int rv;
    ogs_sbi_xact_t *xact = NULL;

    ogs_assert(amf_ue);

    xact = ogs_sbi_xact_add(
            amf_ue->id, &amf_ue->sbi,
            OpenAPI_service_name_n5g_eir_eic, NULL,
            (ogs_sbi_build_f)amf_n5geir_eic_build_equipment_status,
            amf_ue, NULL);
    if (!xact) {
        ogs_error("[%s] Cannot create 5G-EIR transaction", amf_ue->supi);
        return OGS_ERROR;
    }

    rv = ogs_sbi_discover_and_send(xact);
    if (rv != OGS_OK) {
        ogs_error("[%s] Cannot send 5G-EIR request [error:%d]",
                amf_ue->supi, rv);
        ogs_sbi_xact_remove(xact);
    }
    return rv;
}

static void amf_sbi_xact_ctx_free(void *data)
{
    ogs_free(data);
}

int amf_sess_sbi_discover_and_send(
        OpenAPI_service_name_e service_name,
        ogs_sbi_discovery_option_t *discovery_option,
        ogs_sbi_request_t *(*build)(amf_sess_t *sess, void *data),
        ran_ue_t *ran_ue, amf_sess_t *sess, int state, void *data)
{
    int rv;
    ogs_sbi_xact_t *xact = NULL;

    ogs_assert(service_name);
    ogs_assert(sess);
    ogs_assert(build);

/*
 * RAN-UE identifier currently associated with this session.
 *
 * NOTE:
 * This field represents the latest RAN UE NGAP ID known for the session.
 * It may change during procedures such as NG context release and
 * re-establishment.
 *
 * IMPORTANT:
 * - During SBI Client operations (e.g., AMF sending requests to SMF/PCF),
 *   the RAN-UE may change before the asynchronous SBI response arrives.
 *   To avoid using a stale or incorrect RAN-UE, the SBI transaction
 *   (ogs_sbi_xact_t) stores a snapshot in xact->user_data.
 *
 *   When handling SBI Client responses, the AMF MUST use the snapshot
 *   stored in the SBI transaction instead of this session field.
 *
 * - For SBI Server operations (e.g., Namf callbacks where the AMF
 *   receives requests from SMF), there is no transaction-specific
 *   snapshot. In such cases, the current session value (sess->ran_ue_id)
 *   is used.
 *
 * This design helps prevent RAN-UE mismatches observed in Issue #2839,
 * where concurrent UE procedures could result in NAS being sent to the
 * wrong RAN UE.
 */
    if (ran_ue) {
        sess->ran_ue_id = ran_ue->id;
    } else
        sess->ran_ue_id = OGS_INVALID_POOL_ID;

    xact = ogs_sbi_xact_add(
            sess->id, &sess->sbi, service_name, discovery_option,
            (ogs_sbi_build_f)build, sess, data);
    if (!xact) {
        /* The caller knows whether the failed request carried UE NAS or N2. */
        ogs_error("[UE:%d PSI:%d] Cannot create %s transaction [state:%d]",
                sess->amf_ue_id, sess->psi,
                OpenAPI_service_name_ToString(service_name), state);
        return OGS_ERROR;
    }

    /* Bind per-xact AMF context */
    if (ran_ue) {
        amf_sbi_xact_ctx_t *ctx = NULL;

        ctx = ogs_calloc(1, sizeof(*ctx));
        if (!ctx) {
            /* Without this snapshot, a reply could be routed to a later
             * RAN connection. Discard the unsent transaction and its timer. */
            ogs_error("[UE:%d PSI:%d] Cannot save RAN context for %s "
                    "transaction [state:%d]", sess->amf_ue_id, sess->psi,
                    OpenAPI_service_name_ToString(service_name), state);
            ogs_sbi_xact_remove(xact);
            return OGS_ERROR;
        }

        ctx->ran_ue_id = ran_ue->id;
        ctx->target_ue_id = ran_ue->target_ue_id;

        xact->user_data = ctx;
        xact->user_data_free = amf_sbi_xact_ctx_free;
    }

    xact->state = state;

    rv = ogs_sbi_discover_and_send(xact);
    if (rv != OGS_OK) {
        /* No reply will complete this transaction. Removing it also stops
         * the response timer and unlinks it from the session's pending list. */
        ogs_error("[UE:%d PSI:%d] Cannot dispatch %s request [state:%d,rv:%d]",
                sess->amf_ue_id, sess->psi,
                OpenAPI_service_name_ToString(service_name), state, rv);
        ogs_sbi_xact_remove(xact);
    }

    return rv;
}

static int client_discover_cb(
        int status, ogs_sbi_response_t *response, void *data)
{
    int r, i, rv;
    ogs_sbi_message_t message;

    ogs_sbi_nf_instance_t *nf_instance = NULL;

    ogs_sbi_xact_t *xact = NULL;
    ogs_pool_id_t xact_id = OGS_INVALID_POOL_ID;
    OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;
    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;
    ogs_sbi_discovery_option_t *discovery_option = NULL;
    amf_ue_t *amf_ue = NULL;
    ran_ue_t *ran_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_pool_id_t ran_ue_id = OGS_INVALID_POOL_ID;

    ogs_sbi_discovery_option_t *v_discovery_option = NULL;

    int current_state, next_state = AMF_CREATE_SM_CONTEXT_NO_STATE;

    xact_id = OGS_POINTER_TO_UINT(data);
    ogs_assert(xact_id >= OGS_MIN_POOL_ID && xact_id <= OGS_MAX_POOL_ID);

    xact = ogs_sbi_xact_find_by_id(xact_id);
    if (!xact) {
        ogs_error("SBI transaction has already been removed");
        if (response)
            ogs_sbi_response_free(response);
        return OGS_ERROR;
    }

    if (xact->user_data) {
        amf_sbi_xact_ctx_t *ctx = xact->user_data;

        if (ctx->ran_ue_id != OGS_INVALID_POOL_ID)
            ran_ue_id = ctx->ran_ue_id;
    }

    if (ran_ue_id >= OGS_MIN_POOL_ID && ran_ue_id <= OGS_MAX_POOL_ID)
        ran_ue = ran_ue_find_by_id(ran_ue_id);

    service_name = xact->service_name;
    ogs_assert(service_name);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_name);
    ogs_assert(target_nf_type);
    requester_nf_type = xact->requester_nf_type;
    ogs_assert(requester_nf_type);
    discovery_option = xact->discovery_option;

    current_state = xact->state;
    ogs_assert(current_state);

    sess = amf_sess_find_by_id(xact->sbi_object_id);
    if (!sess) {
        ogs_error("Session has already been removed");
        ogs_sbi_xact_remove(xact);
        if (response)
            ogs_sbi_response_free(response);
        return OGS_ERROR;
    }

    ogs_assert(sess->sbi.type == OGS_SBI_OBJ_SESS_TYPE);
    amf_ue = amf_ue_find_by_id(sess->amf_ue_id);
    if (!amf_ue) {
        ogs_error("UE(amf-ue) context has already been removed");
        ogs_sbi_xact_remove(xact);
        if (response)
            ogs_sbi_response_free(response);
        return OGS_ERROR;
    }
    if (!ran_ue) {
        ogs_error("[%s] NG context has already been removed", amf_ue->supi);
        ogs_sbi_xact_remove(xact);
        if (response)
            ogs_sbi_response_free(response);
        return OGS_ERROR;
    }

    if (status != OGS_OK) {
        ogs_log_message(
                status == OGS_DONE ? OGS_LOG_DEBUG : OGS_LOG_WARN, 0,
                "client_discover_cb() failed [%d]", status);
        ogs_sbi_xact_remove(xact);
        if (response)
            ogs_sbi_response_free(response);
        return OGS_ERROR;
    }

    ogs_assert(response);

    rv = ogs_sbi_parse_response(&message, response);
    if (rv != OGS_OK) {
        ogs_error("cannot parse HTTP response");
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }

    if (message.res_status != OGS_SBI_HTTP_STATUS_OK) {
        ogs_error("NF-Discover failed [%d]", message.res_status);
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }

    if (!message.SearchResult) {
        ogs_error("No SearchResult");
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }
    if (!message.SearchResult->validity_period) {
        ogs_error("No SearchResult->validity_period");
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }
    if (!message.SearchResult->nf_instances) {
        ogs_error("No SearchResult->nf_instances");
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }

    ogs_nnrf_disc_handle_nf_discover_search_result(message.SearchResult);

    nf_instance = ogs_sbi_nf_instance_find_by_discovery_param(
                    target_nf_type, requester_nf_type, discovery_option);
    if (!nf_instance) {
        ogs_error("[%s:%d] (NF discover) No [%s]",
                    amf_ue->supi, sess->psi,
                    OpenAPI_service_name_ToString(service_name));
        r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                AMF_NAS_BACKOFF_TIME);
        if (r != OGS_OK)
            ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);

        goto cleanup;
    }

    v_discovery_option = ogs_sbi_discovery_option_new();
    ogs_assert(v_discovery_option);

    ogs_sbi_discovery_option_add_snssais(v_discovery_option, &sess->s_nssai);
    ogs_sbi_discovery_option_set_dnn(v_discovery_option, sess->dnn);
    ogs_sbi_discovery_option_set_tai(v_discovery_option, &amf_ue->nr_tai);

    if (current_state == AMF_SMF_SELECTION_IN_VPLMN_IN_NON_ROAMING_OR_LBO) {
        OGS_SBI_SETUP_NF_INSTANCE(
                sess->sbi.service_name_array[service_name], nf_instance);

    } else if (current_state == AMF_SMF_SELECTION_IN_VPLMN_IN_HOME_ROUTED) {
        /* Home-Routed roaming */
        ogs_sbi_nf_instance_t *h_smf_instance = NULL;

        ogs_info("Home-Routed Roaming(VPLMN)");

        OGS_SBI_SETUP_NF_INSTANCE(
                sess->sbi.service_name_array[service_name], nf_instance);

        h_smf_instance = OGS_SBI_GET_NF_INSTANCE(
                sess->sbi.home_nsmf_pdusession);

        if (!h_smf_instance) {
            ogs_sbi_discovery_option_t *h_discovery_option =
                ogs_sbi_discovery_option_new();
            ogs_assert(h_discovery_option);

            ogs_sbi_discovery_option_add_snssais(
                    h_discovery_option, &sess->s_nssai);
            ogs_sbi_discovery_option_set_dnn(
                    h_discovery_option, sess->dnn);
            ogs_sbi_discovery_option_set_tai(
                    h_discovery_option, &amf_ue->nr_tai);

            ogs_sbi_discovery_option_add_target_plmn_list(
                    h_discovery_option, &amf_ue->home_plmn_id);

            ogs_assert(ogs_local_conf()->num_of_serving_plmn_id);
            for (i = 0; i < ogs_local_conf()->num_of_serving_plmn_id; i++) {
                ogs_sbi_discovery_option_add_requester_plmn_list(
                        h_discovery_option,
                        &ogs_local_conf()->serving_plmn_id[i]);
            }

            h_smf_instance = ogs_sbi_nf_instance_find_by_discovery_param(
                        target_nf_type, requester_nf_type, h_discovery_option);
            if (h_smf_instance) {
                ogs_info("H-SMF Instance [%s](LIST)", h_smf_instance->id);
                OGS_SBI_SETUP_NF_INSTANCE(
                        sess->sbi.home_nsmf_pdusession, h_smf_instance);
            } else
                ogs_info("No H-SMF Instance");

            ogs_sbi_discovery_option_free(h_discovery_option);
        } else
            ogs_info("H-SMF Instance [%s](SESSION)", h_smf_instance->id);

        if (h_smf_instance) {
            /* Both V-SMF and H-SMF Discovered */
            ogs_info("H-SMF Instance [%s]", h_smf_instance->id);
        } else {
            ogs_info("H-SMF not discovered");
            next_state = AMF_SMF_SELECTION_IN_HPLMN_IN_HOME_ROUTED;
        }
    } else if (current_state == AMF_SMF_SELECTION_IN_HPLMN_IN_HOME_ROUTED) {
        ogs_info("Home-Routed Roaming(HPLMN)");

        OGS_SBI_SETUP_NF_INSTANCE(sess->sbi.home_nsmf_pdusession, nf_instance);
    } else {
        ogs_fatal("Invalid current_state = %d", current_state);
        ogs_assert_if_reached();
    }

    if (next_state == AMF_SMF_SELECTION_IN_HPLMN_IN_HOME_ROUTED) {

        amf_nnssf_nsselection_param_t param;

        memset(&param, 0, sizeof(param));
        param.slice_info_for_pdu_session.presence = true;
        param.slice_info_for_pdu_session.snssai = &sess->s_nssai;
        param.slice_info_for_pdu_session.roaming_indication =
            OpenAPI_roaming_indication_HOME_ROUTED_ROAMING;
        param.slice_info_for_pdu_session.home_snssai = &sess->s_nssai;
        param.home_plmn_id = &amf_ue->home_plmn_id;
        param.tai = &amf_ue->nr_tai;

        /* No H-SMF Instance */
        ogs_info("H-SMF not discovered");
        r = amf_sess_sbi_discover_and_send(
                OpenAPI_service_name_nnssf_nsselection, NULL,
                amf_nnssf_nsselection_build_get, ran_ue, sess,
                AMF_SMF_SELECTION_IN_HPLMN_IN_HOME_ROUTED, &param);

        ogs_sbi_discovery_option_free(v_discovery_option);
        if (r != OGS_OK) {
            ogs_error("[%s:%d] Cannot request HPLMN slice selection "
                    "from NSSF [%d]", amf_ue->supi, sess->psi, r);
            goto payload_not_forwarded;
        }

    } else if (next_state == AMF_CREATE_SM_CONTEXT_NO_STATE) {

        r = amf_sess_sbi_discover_and_send(
                service_name, v_discovery_option,
                amf_nsmf_pdusession_build_create_sm_context,
                ran_ue, sess, next_state, NULL);
        if (r != OGS_OK) {
            ogs_error("[%s:%d] Cannot send Create SM Context after "
                    "SMF discovery [%d]", amf_ue->supi, sess->psi, r);
            goto payload_not_forwarded;
        }

    } else {
        ogs_error("Invalid NEXT state [%d]", next_state);
        ogs_assert_if_reached();
    }

    ogs_sbi_xact_remove(xact);

    ogs_sbi_message_free(&message);
    ogs_sbi_response_free(response);

    return OGS_OK;

payload_not_forwarded:
    /* The failed follow-up request was needed to forward the saved N1 SM. */
    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
    if (r != OGS_OK)
        ogs_error("[%s:%d] Cannot return N1 SM after SMF discovery [%d]",
                amf_ue->supi, sess->psi, r);

cleanup:
    ogs_sbi_xact_remove(xact);

    ogs_sbi_message_free(&message);
    ogs_sbi_response_free(response);

    return OGS_ERROR;
}

int amf_sess_sbi_discover_by_nsi(
        ran_ue_t *ran_ue, amf_sess_t *sess,
        OpenAPI_service_name_e service_name,
        ogs_sbi_discovery_option_t *discovery_option, int state)
{
    ogs_sbi_xact_t *xact = NULL;
    ogs_sbi_client_t *client = NULL;

    ogs_assert(sess);
    client = sess->nssf.nrf.client;
    ogs_assert(client);
    ogs_assert(service_name);
    ogs_assert(state);

    ogs_warn("Try to discover by NsiInformation [%s]",
            OpenAPI_service_name_ToString(service_name));

    if (ran_ue) {
        sess->ran_ue_id = ran_ue->id;
    } else
        sess->ran_ue_id = OGS_INVALID_POOL_ID;

    xact = ogs_sbi_xact_add(
            sess->id, &sess->sbi,
            service_name, discovery_option, NULL, NULL, NULL);
    if (!xact) {
        ogs_error("ogs_sbi_xact_add() failed");
        return OGS_ERROR;
    }

    xact->request = amf_nnrf_disc_build_discover(
                sess->nssf.nrf_uri, xact->service_name, xact->discovery_option);
    if (!xact->request) {
        ogs_error("amf_nnrf_disc_build_discover() failed");
        ogs_sbi_xact_remove(xact);
        return OGS_ERROR;
    }

    /* Bind per-xact AMF context */
    if (ran_ue) {
        amf_sbi_xact_ctx_t *ctx = NULL;

        ctx = ogs_calloc(1, sizeof(*ctx));
        ogs_assert(ctx);

        ctx->ran_ue_id = ran_ue->id;
        xact->user_data = ctx;
        xact->user_data_free = amf_sbi_xact_ctx_free;
    }

    xact->state = state;

    return ogs_sbi_client_send_request(
            client, client_discover_cb, xact->request,
            OGS_UINT_TO_POINTER(xact->id)) == true ? OGS_OK : OGS_ERROR;
}

void amf_sbi_send_activating_session(
        ran_ue_t *ran_ue, amf_sess_t *sess, int state)
{
    amf_nsmf_pdusession_sm_context_param_t param;
    int r;

    ogs_assert(sess);

    memset(&param, 0, sizeof(param));
    param.upCnxState = OpenAPI_up_cnx_state_ACTIVATING;

    r = amf_sess_sbi_discover_and_send(
            OpenAPI_service_name_nsmf_pdusession, NULL,
            amf_nsmf_pdusession_build_update_sm_context,
            ran_ue, sess, state, &param);
    if (r != OGS_OK)
        ogs_error("[UE:%d PSI:%d] Cannot activate user plane [state:%d,rv:%d]",
                sess->amf_ue_id, sess->psi, state, r);
}

void amf_sbi_send_deactivate_session(
        ran_ue_t *ran_ue, amf_sess_t *sess, int state, int group, int cause)
{
    amf_nsmf_pdusession_sm_context_param_t param;
    int r;

    ogs_assert(sess);

    memset(&param, 0, sizeof(param));
    param.upCnxState = OpenAPI_up_cnx_state_DEACTIVATED;
    param.ngApCause.group = group;
    param.ngApCause.value = cause;
    param.ue_location = true;
    param.ue_timezone = true;

    r = amf_sess_sbi_discover_and_send(
            OpenAPI_service_name_nsmf_pdusession, NULL,
            amf_nsmf_pdusession_build_update_sm_context,
            ran_ue, sess, state, &param);
    if (r != OGS_OK)
        ogs_error("[UE:%d PSI:%d] Cannot deactivate user plane [state:%d,rv:%d]",
                sess->amf_ue_id, sess->psi, state, r);
}

void amf_sbi_send_deactivate_all_sessions(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue, int state, int group, int cause)
{
    amf_sess_t *sess = NULL;

    ogs_assert(amf_ue);

    ogs_list_for_each(&amf_ue->sess_list, sess) {
        if (SESSION_CONTEXT_IN_SMF(sess))
            amf_sbi_send_deactivate_session(ran_ue, sess, state, group, cause);
    }
}

/*
 * Is another user-plane procedure for this session already running on some
 * other NG context?
 *
 * amf_sess_sbi_discover_and_send() records the RAN-UE each transaction was
 * issued on, which is what tells a procedure belonging to the context being
 * removed from one belonging to the connection the UE uses now.
 *
 * This deliberately counts every kind of Update SM Context, unlike
 * update_sm_context_supersedes_stale_user_plane(), because the two answer
 * different questions. A completed procedure must have moved the user
 * plane for its answer to spend the note, but a procedure still in flight
 * only has to be ABLE to - racing a handover preparation or an activation
 * with DEACTIVATED could tear down the user plane it is setting up, and
 * when in doubt the sweep steps aside. A release never reaches this test:
 * amf_sbi_send_release_session() consumes the note as it dispatches.
 */
static bool newer_procedure_in_progress(amf_sess_t *sess, ran_ue_t *ran_ue)
{
    ogs_sbi_xact_t *xact = NULL;

    ogs_assert(sess);
    ogs_assert(ran_ue);

    ogs_list_for_each(&sess->sbi.xact_list, xact) {
        amf_sbi_xact_ctx_t *ctx = xact->user_data;

        if (xact->service_name != OpenAPI_service_name_nsmf_pdusession)
            continue;
        if (!ctx)
            continue;
        if (ctx->ran_ue_id == ran_ue->id)
            continue;

        return true;
    }

    return false;
}

/*
 * Deactivate the user plane a held NG context left behind.
 *
 * Call this immediately before removing a held NG context. It is a no-op
 * for a context that was never held.
 *
 * The deactivation is sent on behalf of the NG context the UE is using
 * now, because amf_sess_sbi_discover_and_send() records the RAN-UE in
 * sess->ran_ue_id and the Namf callbacks reach the UE through it.
 */
void amf_sbi_send_deactivate_stale_user_plane(ran_ue_t *ran_ue)
{
    amf_ue_t *amf_ue = NULL;
    ran_ue_t *current_ue = NULL;
    amf_sess_t *sess = NULL;

    ogs_assert(ran_ue);

    if (ran_ue->holding_amf_ue_id == OGS_INVALID_POOL_ID)
        return;

    amf_ue = amf_ue_find_by_id(ran_ue->holding_amf_ue_id);
    ran_ue->holding_amf_ue_id = OGS_INVALID_POOL_ID;
    if (!amf_ue) {
        ogs_warn("UE(amf_ue) Context has already been removed "
                "[RAN_UE_NGAP_ID:%lld]",
                (long long)ran_ue->ran_ue_ngap_id);
        return;
    }

    /*
     * Normally the UE has the newer NG context that caused this one to be
     * held. If even that is gone, current_ue is NULL, sess->ran_ue_id ends
     * up invalid, and the cleanup stays best-effort: the SBI path is not
     * guaranteed to carry a transaction without a RAN-UE to completion.
     */
    current_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    if (!current_ue)
        ogs_warn("[%s] No serving NG context for the stale user plane",
                amf_ue->supi ? amf_ue->supi : "Unknown");

    /*
     * Drop the holder's reference before the context is freed. Pool ids are
     * reused, so a reference left behind can later resolve to an unrelated
     * NG context and have a UEContextReleaseCommand sent to it.
     */
    if (amf_ue->ran_ue_holding_id == ran_ue->id)
        amf_ue->ran_ue_holding_id = OGS_INVALID_POOL_ID;

    ogs_list_for_each(&amf_ue->sess_list, sess) {
        if (sess->stale_ran_ue_id != ran_ue->id)
            continue;

        /*
         * The context the note is about is going away, and with it the
         * last chance to act on the note, so it is consumed no matter
         * which way the decision below goes. What must not stay behind
         * is the pool id of a freed context, which a later holding
         * could be assigned.
         */
        sess->stale_ran_ue_id = OGS_INVALID_POOL_ID;

        if (!SESSION_CONTEXT_IN_SMF(sess)) {
            ogs_warn("[%s:%d] SM context has already been released "
                    "[RAN_UE_NGAP_ID:%lld]",
                    amf_ue->supi ? amf_ue->supi : "Unknown", sess->psi,
                    (long long)ran_ue->ran_ue_ngap_id);
            continue;
        }

        /*
         * An Update SM Context issued on a DIFFERENT NG context is a newer
         * procedure, and it owns where this user plane ends up. Sending
         * DEACTIVATED now would race it, and if that procedure is the UE
         * re-activating the session, the loser would be the user plane
         * that was just set up.
         *
         * A transaction issued on the context being removed is the
         * opposite: it belongs to the user plane that is going stale, and
         * must not stop the cleanup. An ACTIVATED still in flight for it
         * would otherwise leave the SMF pointing at a GTP-U endpoint that
         * is gone, which is the very thing being fixed here.
         *
         * Stepping aside moves the responsibility to that procedure.
         * Should it then fail, the cleanup is not retried: that is the
         * limit the commit message states.
         */
        if (newer_procedure_in_progress(sess, ran_ue)) {
            ogs_debug("[%s:%d] Stale user plane left to the procedure "
                    "in progress [RAN_UE_NGAP_ID:%lld]",
                    amf_ue->supi ? amf_ue->supi : "Unknown", sess->psi,
                    (long long)ran_ue->ran_ue_ngap_id);
            continue;
        }

        ogs_warn("[%s:%d] Deactivating the stale user plane "
                "[RAN_UE_NGAP_ID:%lld]",
                amf_ue->supi ? amf_ue->supi : "Unknown", sess->psi,
                (long long)ran_ue->ran_ue_ngap_id);

        amf_sbi_send_deactivate_session(
                current_ue, sess, AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE,
                NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release);
    }
}

/*
 * Take the UE off its serving NG connection. The UE is in CM-IDLE when this
 * function returns, and the caller decides when to remove the RAN UE.
 *
 * All of this is done in one event, so the UE is already in CM-IDLE when the
 * SMF deactivates the user plane. Downlink data that arrives from then on
 * pages the UE, instead of being sent to a gNB that is releasing it.
 *
 * The SMF answer is only logged (AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE).
 *
 * Every session is deactivated. A session that is still being activated can
 * be missing from the list of the gNB, and the SMF ignores downlink data for
 * it until it is deactivated.
 */
static void enter_cm_idle(
        amf_ue_t *amf_ue, ran_ue_t *ran_ue, int group, int cause)
{
    ogs_assert(amf_ue);
    ogs_assert(ran_ue);

    amf_sbi_send_deactivate_all_sessions(ran_ue, amf_ue,
            AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE, group, cause);

    amf_ue_deassociate_ran_ue(amf_ue, ran_ue);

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

/*
 * Release one NG connection with UEContextReleaseCommand.
 *
 * If this connection serves the UE, the UE leaves it at once. The RAN UE
 * stays only for its NGAP IDs, until UEContextReleaseComplete or the NG
 * holding timer removes it.
 *
 * TS 23.502 4.2.6 completes the SMF update before UEContextReleaseCommand if
 * the gNB listed PDU sessions in its request. The AMF sends the SMF update
 * first but does not wait for the answer, so an SMF that does not answer
 * cannot keep the NG connection.
 */
void amf_enter_idle_and_send_release_command(
        ran_ue_t *ran_ue, int group, int cause)
{
    int r;
    amf_ue_t *amf_ue = NULL;

    ogs_assert(ran_ue);

    /*
     * One command is enough. The gNB answers it with UEContextReleaseComplete
     * even if its own message crossed the command. A second command would
     * also replace the release action. A held NG context has not been sent
     * a command yet.
     */
    if (ran_ue->ue_ctx_rel_action != NGAP_UE_CTX_REL_INVALID_ACTION &&
        ran_ue->ue_ctx_rel_action != NGAP_UE_CTX_REL_NG_HOLDING) {
        ogs_warn("NG context is already being released "
                "RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]",
                (long long)ran_ue->ran_ue_ngap_id,
                (long long)ran_ue->amf_ue_ngap_id);
        return;
    }

    /*
     * A held NG context has no AMF UE, and a prepared handover target can
     * reference a UE that is still on the source. Leave the UE alone then.
     */
    amf_ue = amf_ue_find_by_id(ran_ue->amf_ue_id);
    if (amf_ue && amf_ue->ran_ue_id == ran_ue->id) {
        /* This also stops the mobile reachable timer. Start it afterwards. */
        CLEAR_AMF_UE_ALL_TIMERS(amf_ue);
        enter_cm_idle(amf_ue, ran_ue, group, cause);
    }

    r = ngap_send_ran_ue_context_release_command(ran_ue,
            group, cause, NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0);
    if (r != OGS_OK)
        /* The NG holding timer removes the RAN UE. */
        ogs_error("Cannot send UEContextReleaseCommand [%d] "
                "RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]", r,
                (long long)ran_ue->ran_ue_ngap_id,
                (long long)ran_ue->amf_ue_ngap_id);
}

/*
 * Clean up one NG connection that the gNB no longer has: the association
 * was lost, the gNB reset it, or the gNB reported an error on it.
 *
 * UEContextReleaseCommand is not sent, and the RAN UE is removed without
 * waiting for the SMF. Whatever the SMF answers, this connection cannot be
 * used again, and the gNB may reuse its NGAP IDs. The answer is only logged
 * (AMF_UPDATE_SM_CONTEXT_STALE_USER_PLANE).
 *
 * The AMF UE is never removed here: a deregistration may still be waiting
 * for the SMF or the UDM. 'ran_ue' is freed when this function returns.
 */
void amf_cleanup_lost_ng_connection(ran_ue_t *ran_ue, int group, int cause)
{
    amf_ue_t *amf_ue = NULL;

    ogs_assert(ran_ue);

    /*
     * The UE enters CM-IDLE only if this connection serves it. Otherwise
     * its sessions must stay active:
     *
     * - A held NG context has no AMF UE. The UE has a new NG connection.
     * - During an N2 handover, the source and the target share one AMF UE,
     *   and the other one serves it.
     *
     * A RAN UE waiting for UEContextReleaseComplete has no AMF UE either.
     * amf_enter_idle_and_send_release_command() deactivated its sessions.
     */
    amf_ue = amf_ue_find_by_id(ran_ue->amf_ue_id);
    if (amf_ue && amf_ue->ran_ue_id == ran_ue->id)
        enter_cm_idle(amf_ue, ran_ue, group, cause);
    else
        ogs_warn("Remove NG context that does not serve a UE "
                "RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]",
                (long long)ran_ue->ran_ue_ngap_id,
                (long long)ran_ue->amf_ue_ngap_id);

    /*
     * [Issue #1928] For a held NG context, deactivate only the sessions
     * the UE did not take to its new NG connection.
     */
    amf_sbi_send_deactivate_stale_user_plane(ran_ue);

    source_ue_deassociate_target_ue(ran_ue);
    ran_ue_remove(ran_ue);
}

/*
 * Release all NG connections of a gNB. gnb->ran_ue_list is empty when this
 * function returns.
 */
void amf_sbi_send_deactivate_all_ue_in_gnb(amf_gnb_t *gnb)
{
    ran_ue_t *ran_ue = NULL, *next_ran_ue = NULL;

    ogs_assert(gnb);

    ogs_list_for_each_safe(&gnb->ran_ue_list, next_ran_ue, ran_ue) {
        amf_ue_t *amf_ue = amf_ue_find_by_id(ran_ue->amf_ue_id);
        int old_xact_count = amf_ue ? amf_sess_xact_count(amf_ue) : 0;

        amf_cleanup_lost_ng_connection(ran_ue, NGAP_Cause_PR_radioNetwork,
                NGAP_CauseRadioNetwork_failure_in_radio_interface_procedure);

        /*
         * If the UE is still in registration procedure, there is no valid
         * registered NAS context to keep. Remove the AMF UE unless another
         * NG connection serves it or a request was just sent to the SMF.
         */
        if (amf_ue && CM_IDLE(amf_ue) &&
            !OGS_FSM_CHECK(&amf_ue->sm, gmm_state_registered) &&
            amf_sess_xact_count(amf_ue) == old_xact_count)
            amf_ue_remove(amf_ue);
    }
}

int amf_sbi_send_release_session(
        ran_ue_t *ran_ue, amf_sess_t *sess, int state, void *data)
{
    int r;

    ogs_assert(sess);

    r = amf_sess_sbi_discover_and_send(
            OpenAPI_service_name_nsmf_pdusession, NULL,
            amf_nsmf_pdusession_build_release_sm_context,
            ran_ue, sess, state, data);
    if (r != OGS_OK) {
        /* The SMF still owns the context. Keep the reference for a later release. */
        ogs_error("[UE:%d PSI:%d] Cannot release SM context [state:%d,rv:%d]",
                sess->amf_ue_id, sess->psi, state, r);
        return r;
    }

    /* Prevent to invoke SMF for this session */
    CLEAR_SESSION_CONTEXT(sess);

    /* With no SM Context left there is nothing to reconcile either */
    if (sess->stale_ran_ue_id != OGS_INVALID_POOL_ID) {
        ogs_debug("[%d] Stale user plane dropped with the SM context",
                sess->psi);
        sess->stale_ran_ue_id = OGS_INVALID_POOL_ID;
    }

    return OGS_OK;
}

void amf_sbi_cancel_registration_session_release(amf_ue_t *amf_ue)
{
    amf_sess_t *sess = NULL;
    ogs_sbi_xact_t *xact = NULL, *next_xact = NULL;

    ogs_assert(amf_ue);

    amf_ue->registration_session_release_after_authentication = false;
    amf_ue->registration_session_release_pending = false;
    ogs_list_for_each(&amf_ue->sess_list, sess) {
        ogs_list_for_each_safe(&sess->sbi.xact_list, next_xact, xact) {
            if (xact->state ==
                    AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION)
                ogs_sbi_xact_remove(xact);
        }
    }
}

void amf_sbi_fail_registration_session_release(
        amf_ue_t *amf_ue, ran_ue_t *ran_ue, int status)
{
    int r;

    ogs_assert(amf_ue);

    if (!amf_ue->registration_session_release_pending ||
            amf_ue->nas.message_type != OGS_NAS_5GS_REGISTRATION_REQUEST ||
            !OGS_FSM_CHECK(&amf_ue->sm, gmm_state_initial_context_setup)) {
        ogs_error("[%s] Ignore stale registration session release failure",
                amf_ue->supi);
        return;
    }

    amf_sbi_cancel_registration_session_release(amf_ue);
    if (!ran_ue || !RAN_UE_IS_SERVING(amf_ue, ran_ue)) {
        ogs_error("[%s] No serving NG context after registration session "
                "release failure", amf_ue->supi);
        return;
    }

    r = nas_5gs_send_gmm_reject_from_sbi(amf_ue, status);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
    r = ngap_send_ran_ue_context_release_command(ran_ue,
            NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release,
            NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
}

/*
 * Delete the PCF AM policy association as a step of a de-registration.
 *
 * Returns OGS_OK if the DELETE was sent; its response, handled in
 * gmm-sm.c with the same 'state', continues the procedure.
 * Returns OGS_DONE if there is no association to delete; the caller then
 * finishes its own procedure (for example, sends Deregistration Accept).
 * Returns the error of amf_ue_sbi_discover_and_send() if the DELETE could
 * not be sent.
 */
int amf_sbi_send_am_policy_delete(amf_ue_t *amf_ue, int state)
{
    int r;

    ogs_assert(amf_ue);

    if (!PCF_AM_POLICY_ASSOCIATED(amf_ue))
        return OGS_DONE;

    ogs_debug("[%s] Delete PCF AM policy association [state:%d]",
            amf_ue->supi, state);
    r = amf_ue_sbi_discover_and_send(
            OpenAPI_service_name_npcf_am_policy_control, NULL,
            amf_npcf_am_policy_control_build_delete,
            amf_ue, state, NULL);
    if (r != OGS_OK)
        ogs_error("[%s] Cannot delete PCF AM policy association "
                "[state:%d] [%d]", amf_ue->supi, state, r);

    return r;
}

/*
 * Send the next request that removes what a de-registration must clean
 * up, in the order every de-registration procedure uses:
 *
 *   1. UDM SDM unsubscribe
 *   2. PCF AM policy association delete
 *
 * Only one request is sent per call. Its response, handled in gmm-sm.c
 * with the same 'state', clears what it removed and calls the next step.
 *
 * Returns OGS_OK if a request was sent.
 * Returns OGS_DONE if nothing is left; the caller then finishes its own
 * procedure (for example, sends Deregistration Accept for a UE-initiated
 * de-registration, or does nothing more for a network-initiated one).
 * Returns the error of amf_ue_sbi_discover_and_send() if a request could
 * not be sent.
 */
int amf_sbi_send_de_registration_cleanup(amf_ue_t *amf_ue, int state)
{
    int r;

    ogs_assert(amf_ue);

    if (!UDM_SDM_SUBSCRIBED(amf_ue))
        return amf_sbi_send_am_policy_delete(amf_ue, state);

    ogs_debug("[%s] Unsubscribe from UDM SDM [state:%d]",
            amf_ue->supi, state);
    r = amf_ue_sbi_discover_and_send(
            OpenAPI_service_name_nudm_sdm, NULL,
            amf_nudm_sdm_build_subscription_delete,
            amf_ue, state, NULL);
    if (r != OGS_OK)
        ogs_error("[%s] Cannot unsubscribe from UDM SDM [state:%d] [%d]",
                amf_ue->supi, state, r);

    return r;
}

int amf_sbi_send_release_all_sessions(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue, int state, void *data)
{
    int r, rv = OGS_OK;
    amf_sess_t *sess = NULL;

    ogs_assert(amf_ue);

    ogs_list_for_each(&amf_ue->sess_list, sess) {
        if (!SESSION_CONTEXT_IN_SMF(sess))
            continue;
        r = amf_sbi_send_release_session(ran_ue, sess, state, data);
        if (r != OGS_OK)
            rv = r;
    }

    return rv;
}

static int client_notify_cb(
        int status, ogs_sbi_response_t *response, void *data)
{
    int rv;
    ogs_sbi_message_t message;

    if (status != OGS_OK) {
        ogs_log_message(
                status == OGS_DONE ? OGS_LOG_DEBUG : OGS_LOG_WARN, 0,
                "client_notify_cb() failed [%d]", status);
        return OGS_ERROR;
    }

    ogs_assert(response);

    rv = ogs_sbi_parse_response(&message, response);
    if (rv != OGS_OK) {
        ogs_error("cannot parse HTTP response");
        ogs_sbi_message_free(&message);
        ogs_sbi_response_free(response);
        return OGS_ERROR;
    }

    if (message.res_status != OGS_SBI_HTTP_STATUS_NO_CONTENT)
        ogs_error("N1-N2-Message Transfer Failure Notification failed [%d]",
                message.res_status);

    ogs_sbi_message_free(&message);
    ogs_sbi_response_free(response);
    return OGS_OK;
}

bool amf_sbi_send_n1_n2_failure_notify(
        amf_sess_t *sess, OpenAPI_n1_n2_message_transfer_cause_e cause)
{
    bool rc;
    ogs_sbi_request_t *request = NULL;
    ogs_sbi_client_t *client = NULL;

    ogs_assert(cause);
    ogs_assert(sess);
    client = sess->paging.client;
    ogs_assert(client);

    request = amf_nsmf_callback_build_n1_n2_failure_notify(sess, cause);
    if (!request) {
        ogs_error("amf_nsmf_callback_build_n1_n2_failure_notify() failed");
        return false;
    }

    rc = ogs_sbi_send_request_to_client(
            client, client_notify_cb, request, NULL);
    ogs_expect(rc == true);

    ogs_sbi_request_free(request);

    return rc;
}

bool amf_ue_have_session_release_pending(amf_ue_t *amf_ue)
{
    amf_sess_t *sess = NULL;

    ogs_assert(amf_ue);

    ogs_list_for_each(&amf_ue->sess_list, sess) {
        if (amf_sess_have_session_release_pending(sess) == true)
            return true;
    }

    return false;
}

bool amf_sess_have_session_release_pending(amf_sess_t *sess)
{
    ogs_sbi_xact_t *xact = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->sbi.xact_list, xact) {
        if (xact->state == AMF_UPDATE_SM_CONTEXT_N1_RELEASED)
            return true;
        if (xact->state == AMF_UPDATE_SM_CONTEXT_N2_RELEASED)
            return true;
    }

    if (sess->n1_released == true)
        return true;
    if (sess->n2_released == true)
        return true;
    if (sess->resource_status == OpenAPI_resource_status_RELEASED)
        return true;

    return false;
}
