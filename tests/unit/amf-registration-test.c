/*
 * Copyright (C) 2026 by Sukchan Lee <acetcom@gmail.com>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* Exercise the production GMM FSM, NAS handlers and SM-context completion
 * without NF startup. Pool lookup, fixed serving-area/RAT/slice policy and
 * outbound messages are substituted. NG release completion is not simulated.
 * SBI responses model removal of their completed transaction,
 * as amf-sm.c does before calling the Nsmf completion handler. */
#include "amf/event.h"
#include "amf/timer.h"
#include "amf/gmm-handler.h"
#include "amf/gmm-build.h"
#include "amf/nas-path.h"
#include "amf/ngap-path.h"
#include "amf/nausf-handler.h"
#include "amf/nsmf-handler.h"
#include "amf/nudm-handler.h"
#include "amf/npcf-handler.h"
#include "amf/n5geir-handler.h"
#include "amf/nnrf-handler.h"
#include "amf/sbi-path.h"
#include "amf/amf-sm.h"
#include "amf/metrics.h"
#include "core/abts.h"

static struct {
    amf_ue_t ue;
    ogs_hash_t *saved_suci_hash, *saved_supi_hash;
    ran_ue_t ran;
    amf_sess_t sess[2];
    ogs_sbi_xact_t xact[2];
    ogs_sbi_xact_t unrelated_xact;
    ogs_sbi_xact_t confirmation_xact;
    int null_confirmations, sbi_reject_status;
    int local_sbi_error, session_nas_replies;
    uint8_t retry_auts[OGS_AUTS_LEN];
    amf_sbi_xact_ctx_t xact_context[2];
    ogs_timer_mgr_t *timers;
    amf_m_tmsi_t m_tmsi;
    int auth, releases, continuation, eir, rejects, smc, ran_releases;
    int service_accepts, deregistration_accepts;
    int sdm_requests, sdm_state;
    uint8_t auth_tsc, auth_ksi;
    ogs_sbi_client_t ausf_client;
    int auth_packets, auth_decode_result;
    ogs_nas_key_set_identifier_t auth_ngksi;
    int eir_result;
    ogs_nas_5gmm_cause_t reject_cause;
    ogs_fsm_handler_t state_at_reject;
    int num_of_integrity_order;
    uint8_t integrity_order;
    bool eir_enabled;
    ogs_eir_action_e unknown_action, failure_action, missing_pei_action;
    bool ran_removed;
    NGAP_ProcedureCode_t ngap_code; /* Carries the NAS message in dispatch() */
} *f;

static amf_ue_t *registration_ue(ogs_pool_id_t id)
{ return id == f->ue.id ? &f->ue : NULL; }
static ran_ue_t *registration_ran(ogs_pool_id_t id)
{ return !f->ran_removed && id == f->ran.id ? &f->ran : NULL; }
static amf_sess_t *registration_sess(ogs_pool_id_t id)
{
    amf_sess_t *sess;
    ogs_list_for_each(&f->ue.sess_list, sess)
        if (sess->id == id) return sess;
    return NULL;
}
static void registration_remove(amf_sess_t *sess)
{ ogs_list_remove(&f->ue.sess_list, sess); }
static void registration_guti(amf_ue_t *ue)
{ ue->next.m_tmsi = &f->m_tmsi; }
static int registration_tai(ogs_5gs_tai_t *tai)
{ return 0; }
static bool registration_rat(amf_ue_t *ue)
{ return false; }
static bool registration_nssai(amf_ue_t *ue)
{ return true; }
static int registration_send(OpenAPI_service_name_e service,
        ogs_sbi_discovery_option_t *option,
        ogs_sbi_request_t *(*build)(amf_ue_t *, void *),
        amf_ue_t *ue, int state, void *data)
{
    if (service == OpenAPI_service_name_nausf_auth) {
        if (build == amf_nausf_auth_build_authenticate_confirmation) {
            ogs_sbi_request_t *request;
            ogs_time_t duration = ogs_local_conf()->time.message.duration;
            cJSON *json;

            ogs_local_conf()->time.message.duration = ogs_time_from_sec(10);
            request = build(ue, data);
            ogs_local_conf()->time.message.duration = duration;
            ogs_assert(request);
            json = cJSON_Parse(request->http.content);
            ogs_assert(json);
            if (cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(json, "resStar")))
                f->null_confirmations++;
            cJSON_Delete(json);

            ue->confirmation_for_5g_aka.xact_id = f->confirmation_xact.id = 1;
            f->confirmation_xact.service_name = service;
            f->confirmation_xact.sbi_object = &ue->sbi;
            f->confirmation_xact.sbi_object_type = OGS_SBI_OBJ_UE_TYPE;
            f->confirmation_xact.sbi_object_id = ue->id;
            f->confirmation_xact.requester_nf_type = OpenAPI_nf_type_AMF;
            f->confirmation_xact.state = state;
            f->confirmation_xact.request = request;
            ogs_list_add(&ue->sbi.xact_list, &f->confirmation_xact);
            return OGS_OK;
        }
        if (data)
            memcpy(f->retry_auts, data, OGS_AUTS_LEN);
        f->auth++;
        f->auth_tsc = ue->nas.amf.tsc;
        f->auth_ksi = ue->nas.amf.ksi;
        /* Model a subsequent AUSF vector response without changing
         * the ngKSI declared in the initial request. */
        CLEAR_SECURITY_CONTEXT(ue);
        ue->nas.amf.ksi = 3;
        ue->nas.amf.tsc = 0;
    } else if (service == OpenAPI_service_name_nudm_uecm)
        f->continuation++;
    else if (service == OpenAPI_service_name_nudm_sdm) {
        f->sdm_requests++;
        f->sdm_state = state;
    }
    return OGS_OK;
}
static int registration_eir(amf_ue_t *ue)
{ f->eir++; return f->eir_result; }
static int registration_release(ran_ue_t *ran, amf_ue_t *ue,
        int state, void *data)
{
    int i;
    amf_sess_t *sess;
    f->releases++;
    ogs_list_for_each(&ue->sess_list, sess) {
        i = sess->id - 3;
        if (i == 0 && f->local_sbi_error)
            continue;
        f->xact[i].state = state;
        f->xact[i].service_name = OpenAPI_service_name_nsmf_pdusession;
        f->xact[i].requester_nf_type = OpenAPI_nf_type_AMF;
        f->xact[i].sbi_object = &sess->sbi;
        f->xact[i].sbi_object_type = OGS_SBI_OBJ_SESS_TYPE;
        f->xact[i].sbi_object_id = sess->id;
        f->xact_context[i].ran_ue_id = ran ? ran->id : OGS_INVALID_POOL_ID;
        f->xact[i].user_data = &f->xact_context[i];
        ogs_list_add(&sess->sbi.xact_list, &f->xact[i]);
    }
    return f->local_sbi_error;
}
/*
 * Test copies of the de-registration cleanup helpers of sbi-path.c,
 * used by gmm-handler.c, gmm-sm.c and nsmf-handler.c in this test. They
 * check the same state in the same order, but send through
 * registration_send() like the code they replaced. The real helpers are
 * compiled below as registration_real_cleanup() and
 * registration_real_policy_delete(), like the other sbi-path.c functions,
 * so that they are not defined both here and in libamf.
 */
static int registration_policy_delete(amf_ue_t *ue, int state)
{
    if (!PCF_AM_POLICY_ASSOCIATED(ue))
        return OGS_DONE;
    return registration_send(OpenAPI_service_name_npcf_am_policy_control,
            NULL, amf_npcf_am_policy_control_build_delete, ue, state, NULL);
}
static int registration_cleanup(amf_ue_t *ue, int state)
{
    if (!UDM_SDM_SUBSCRIBED(ue))
        return registration_policy_delete(ue, state);
    return registration_send(OpenAPI_service_name_nudm_sdm,
            NULL, amf_nudm_sdm_build_subscription_delete, ue, state, NULL);
}
static int registration_reject(amf_ue_t *ue)
{ f->rejects++; return OGS_OK; }
static int registration_gmm_reject(ran_ue_t *ran, amf_ue_t *ue,
        ogs_nas_5gmm_cause_t cause)
{
    f->rejects++;
    f->reject_cause = cause;
    f->state_at_reject = OGS_FSM_STATE(&ue->sm);
    return OGS_OK;
}
static int registration_smc(amf_ue_t *ue)
{
    f->smc++;
    ue->security_context_available = 1;
    return OGS_OK;
}
static ogs_sbi_xact_t *registration_xact_add(ogs_pool_id_t id,
        ogs_sbi_object_t *object, OpenAPI_service_name_e service,
        ogs_sbi_discovery_option_t *option, ogs_sbi_build_f build,
        void *context, void *data)
{
    if (!f->local_sbi_error)
        return ogs_sbi_xact_add(id, object, service, option, build, context, data);
    if (f->local_sbi_error == OGS_ERROR)
        return NULL;

    f->xact[0].sbi_object = object;
    f->xact[0].sbi_object_type = object->type;
    ogs_list_add(&object->xact_list, &f->xact[0]);
    return &f->xact[0];
}
static int registration_discover_and_send(ogs_sbi_xact_t *xact)
{
    if (f->local_sbi_error)
        return f->local_sbi_error;
    return ogs_sbi_discover_and_send(xact);
}
static int registration_send_back_gsm_message(ran_ue_t *ran, amf_sess_t *sess,
        ogs_nas_5gmm_cause_t cause, uint8_t backoff_time)
{
    if (!f->local_sbi_error)
        return nas_5gs_send_back_gsm_message(ran, sess, cause, backoff_time);
    f->session_nas_replies++;
    return OGS_OK;
}
static void registration_xact_remove(ogs_sbi_xact_t *xact)
{
    if (xact->user_data_free)
        xact->user_data_free(xact->user_data);
    ogs_list_remove(&xact->sbi_object->xact_list, xact);
}
static int registration_ran_release(ran_ue_t *ran,
        NGAP_Cause_PR group, long cause, uint8_t action, ogs_time_t duration)
{
    f->ran_releases++;
    ran->ue_ctx_rel_action = action;
    return OGS_OK;
}
static int registration_sbi_reject(amf_ue_t *ue, int status)
{ f->rejects++; f->sbi_reject_status = status; return OGS_OK; }
static int registration_service_accept(amf_ue_t *ue)
{ f->service_accepts++; return OGS_OK; }
static int registration_deregistration_accept(amf_ue_t *ue)
{ f->deregistration_accepts++; return OGS_OK; }
static void registration_metric(amf_metric_type_global_t metric) { }
static void registration_cause(uint8_t cause,
        amf_metric_type_by_cause_t metric, int value) { }

#define amf_ue_find_by_id registration_ue
#define ran_ue_find_by_id registration_ran
#define amf_sess_find_by_id registration_sess
#define amf_sess_remove registration_remove
#define amf_ue_new_guti registration_guti
#define amf_find_served_tai registration_tai
#define amf_ue_is_rat_restricted registration_rat
#define amf_update_allowed_nssai registration_nssai
#define amf_ue_sbi_discover_and_send registration_send
#define amf_ue_sbi_discover_and_send_eir registration_eir
#define amf_sbi_send_release_all_sessions registration_release
#define amf_sbi_send_de_registration_cleanup registration_cleanup
#define amf_sbi_send_am_policy_delete registration_policy_delete
#define nas_5gs_send_authentication_reject registration_reject
#define nas_5gs_send_registration_reject registration_gmm_reject
#define nas_5gs_send_gmm_reject registration_gmm_reject
#define nas_5gs_send_security_mode_command registration_smc
#define nas_5gs_send_service_accept registration_service_accept
#define nas_5gs_send_service_reject registration_gmm_reject
#define nas_5gs_send_de_registration_accept registration_deregistration_accept
#define amf_metrics_inst_global_inc registration_metric
#define amf_metrics_inst_by_cause_add registration_cause
#define amf_sbi_cancel_registration_session_release registration_cancel
#define amf_sbi_fail_registration_session_release registration_failure
#define ngap_send_ran_ue_context_release_command registration_ran_release
#define nas_5gs_send_gmm_reject_from_sbi registration_sbi_reject

#define gmm_has_integrity_protection registration_has_integrity_protection
#define gmm_check_ngksi registration_check_ngksi
#define gmm_handle_registration_request registration_request
#define gmm_handle_registration_update registration_update
#define gmm_registration_request_from_old_amf registration_old_amf
#define gmm_handle_service_request registration_service_request
#define gmm_handle_service_update registration_service_update
#define gmm_handle_deregistration_request registration_deregistration
#define gmm_handle_authentication_response registration_auth_response
#define gmm_handle_identity_response registration_identity_response
#define gmm_handle_security_mode_complete registration_security_complete
#define gmm_handle_ul_nas_transport registration_ul_transport
#undef GMM_HANDLER_H
#include "amf/gmm-handler.h"
#include "../../src/amf/gmm-handler.c"

#define gmm_state_initial registration_state_initial
#define gmm_state_final registration_state_final
#define gmm_state_de_registered registration_state_de_registered
#define gmm_state_authentication registration_state_authentication
#define gmm_state_security_mode registration_state_security_mode
#define gmm_state_initial_context_setup registration_state_context_setup
#define gmm_state_registered registration_state_registered
#define gmm_state_ue_context_will_remove registration_state_will_remove
#define gmm_state_exception registration_state_exception
void gmm_state_initial(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_final(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_de_registered(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_authentication(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_security_mode(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_initial_context_setup(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_registered(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_ue_context_will_remove(ogs_fsm_t *s, amf_event_t *e);
void gmm_state_exception(ogs_fsm_t *s, amf_event_t *e);

#define amf_nsmf_pdusession_handle_create_sm_context registration_create_context
#define amf_nsmf_pdusession_handle_update_sm_context registration_update_context
#define amf_nsmf_pdusession_handle_release_sm_context registration_release_context
#undef AMF_NSMF_HANDLER_H
#include "amf/nsmf-handler.h"

/* Inject local creation and dispatch failures into the actual SBI helpers. */
#define ogs_sbi_xact_add registration_xact_add
#define ogs_sbi_discover_and_send registration_discover_and_send
#define nas_5gs_send_back_gsm_message registration_send_back_gsm_message
#define ogs_sbi_xact_remove registration_xact_remove
#define amf_ue_cancel_auth_xact registration_cancel_auth_xact
#define amf_sbi_open registration_sbi_open
#define amf_sbi_close registration_sbi_close
#define amf_sbi_send_request registration_sbi_send_request
#undef amf_ue_sbi_discover_and_send
#define amf_ue_sbi_discover_and_send registration_real_ue_send
#undef amf_ue_sbi_discover_and_send_eir
#define amf_ue_sbi_discover_and_send_eir registration_real_eir_send
#define amf_sess_sbi_discover_and_send registration_real_sess_send
#define amf_sess_sbi_discover_by_nsi registration_discover_nsi
#define amf_sbi_send_activating_session registration_activate
#define amf_sbi_send_deactivate_session registration_deactivate
#define amf_sbi_send_deactivate_all_sessions registration_deactivate_all
#define amf_enter_idle_and_send_release_command registration_send_release
#define amf_cleanup_lost_ng_connection registration_cleanup_lost
#define amf_sbi_send_deactivate_all_ue_in_gnb registration_deactivate_gnb
#define amf_sbi_send_deactivate_stale_user_plane registration_deactivate_stale
#define amf_sbi_send_release_session registration_real_release_session
#undef amf_sbi_send_release_all_sessions
#define amf_sbi_send_release_all_sessions registration_real_release_all
#undef amf_sbi_send_de_registration_cleanup
#define amf_sbi_send_de_registration_cleanup registration_real_cleanup
#undef amf_sbi_send_am_policy_delete
#define amf_sbi_send_am_policy_delete registration_real_policy_delete
#define amf_sbi_send_n1_n2_failure_notify registration_failure_notify
#define amf_ue_have_session_release_pending registration_ue_release_pending
#define amf_sess_have_session_release_pending registration_sess_release_pending
#define amf_sbi_xact_ctx_s registration_xact_ctx_s
#define amf_sbi_xact_ctx_t registration_xact_ctx_t
#undef AMF_SBI_PATH_H
#include "amf/sbi-path.h"
#include "../../src/amf/sbi-path.c"
#undef nas_5gs_send_back_gsm_message
#undef ogs_sbi_discover_and_send
#undef ogs_sbi_xact_add
#undef amf_ue_sbi_discover_and_send
/* Keep the FSM's real transaction cleanup on injected AUSF failures. */
static int registration_fsm_send(OpenAPI_service_name_e service,
        ogs_sbi_discovery_option_t *option,
        ogs_sbi_request_t *(*build)(amf_ue_t *, void *),
        amf_ue_t *ue, int state, void *data)
{
    if (service == OpenAPI_service_name_nausf_auth && f->local_sbi_error)
        return registration_real_ue_send(service, option, build, ue, state, data);
    return registration_send(service, option, build, ue, state, data);
}
#define amf_ue_sbi_discover_and_send registration_fsm_send
#undef amf_sbi_send_release_all_sessions
#define amf_sbi_send_release_all_sessions registration_release
#undef amf_sbi_send_de_registration_cleanup
#define amf_sbi_send_de_registration_cleanup registration_cleanup
#undef amf_sbi_send_am_policy_delete
#define amf_sbi_send_am_policy_delete registration_policy_delete
#undef amf_ue_sbi_discover_and_send_eir
#define amf_ue_sbi_discover_and_send_eir registration_eir
#define amf_nnrf_handle_nf_discover registration_nf_discover
#define amf_nnrf_handle_failed_amf_discovery registration_discovery_failure
#undef AMF_NNRF_HANDLER_H
#include "amf/nnrf-handler.h"
#include "../../src/amf/nnrf-handler.c"
#include "../../src/amf/nsmf-handler.c"
#include "../../src/amf/gmm-sm.c"

/* Exercise the real AUSF response handler and NAS encoder. Only the
 * client pool and outbound transport are substituted. */
static ogs_sbi_client_t *registration_client_find(
        OpenAPI_uri_scheme_e scheme, char *fqdn, uint16_t fqdn_port,
        ogs_sockaddr_t *addr, ogs_sockaddr_t *addr6)
{ return &f->ausf_client; }
static void registration_client_remove(ogs_sbi_client_t *client)
{
    ogs_assert(client == &f->ausf_client);
    ogs_assert(client->reference_count);
    client->reference_count--;
}
static int registration_authentication_request(amf_ue_t *ue)
{
    ogs_nas_5gs_message_t message = {0};
    ogs_pkbuf_t *pkbuf = gmm_build_authentication_request(ue);
    f->auth_packets++;
    f->auth_decode_result = pkbuf ?
        ogs_nas_5gmm_decode(&message, pkbuf) : OGS_ERROR;
    f->auth_ngksi = message.gmm.authentication_request.ngksi;
    if (pkbuf) ogs_pkbuf_free(pkbuf);
    return OGS_OK;
}
#define ogs_sbi_client_find registration_client_find
#define ogs_sbi_client_remove registration_client_remove
#define nas_5gs_send_authentication_request registration_authentication_request
#define amf_nausf_auth_handle_authenticate registration_ausf_authenticate
#define amf_nausf_auth_handle_authenticate_confirmation registration_ausf_confirmation
#undef AMF_NAUSF_HANDLER_H
#include "amf/nausf-handler.h"
#include "../../src/amf/nausf-handler.c"
#undef amf_nausf_auth_handle_authenticate_confirmation
#undef amf_nausf_auth_handle_authenticate
#undef nas_5gs_send_authentication_request
#undef ogs_sbi_client_remove
#undef ogs_sbi_client_find

static void timer_unused(void *data) { }

static void fixture_init(int sessions)
{
    int i;
    f = ogs_calloc(1, sizeof(*f));
    ogs_assert(f);
    f->num_of_integrity_order = amf_self()->num_of_integrity_order;
    f->integrity_order = amf_self()->integrity_order[0];
    f->eir_enabled = amf_self()->eir.enabled;
    f->unknown_action = amf_self()->eir.unknown_action;
    f->failure_action = amf_self()->eir.failure_action;
    f->missing_pei_action = amf_self()->eir.missing_pei_action;
    f->eir_result = OGS_OK;
    f->ngap_code = NGAP_ProcedureCode_id_InitialUEMessage;
    amf_self()->num_of_integrity_order = 1;
    amf_self()->integrity_order[0] = OGS_NAS_SECURITY_ALGORITHMS_128_NIA2;
    amf_self()->eir.enabled = false;
    f->ue.id = 1;
    f->ue.sbi.type = OGS_SBI_OBJ_UE_TYPE;
    f->ue.ran_ue_id = f->ran.id = 2;
    f->ran.amf_ue_id = f->ue.id;
    f->ran.ue_ctx_rel_action = NGAP_UE_CTX_REL_INVALID_ACTION;
    f->ue.suci = "suci-0-001-01-0-0-0-0000000001";
    f->ue.supi = "imsi-001010000000001";

    /* GMM consults both identities before accepting a new connection. */
    f->saved_suci_hash = amf_self()->suci_hash;
    f->saved_supi_hash = amf_self()->supi_hash;
    amf_self()->suci_hash = ogs_hash_make();
    amf_self()->supi_hash = ogs_hash_make();
    ogs_assert(amf_self()->suci_hash && amf_self()->supi_hash);
    ogs_hash_set(amf_self()->suci_hash, f->ue.suci, strlen(f->ue.suci), &f->ue);
    ogs_hash_set(amf_self()->supi_hash, f->ue.supi, strlen(f->ue.supi), &f->ue);

    f->ue.pei = "imeisv-4901542032375186";
    f->ue.nas.access_type = OGS_ACCESS_TYPE_3GPP;
    f->ue.nas.message_type = OGS_NAS_5GS_REGISTRATION_REQUEST;
    f->ue.nas.ue.ksi = f->ue.nas.amf.ksi = 2;
    f->ue.nas.ue.tsc = f->ue.nas.amf.tsc = 1;
    f->ue.security_context_available = 1;
    f->ue.ue_security_capability.length = 2;
    f->ue.ue_security_capability.nr_ia = 0x20;
    f->ue.selected_int_algorithm = OGS_NAS_SECURITY_ALGORITHMS_128_NIA2;
    f->ue.ul_count.i32 = 41;
    f->ue.ul_count_accepted = true;
    f->ue.dl_count = 37;
    memset(f->ue.kamf, 0x11, sizeof(f->ue.kamf));
    memset(f->ue.knas_int, 0x22, sizeof(f->ue.knas_int));
    f->timers = ogs_timer_mgr_create(8);
#define TIMER(name) f->ue.name.timer = ogs_timer_add(f->timers, timer_unused, NULL)
    TIMER(t3513); TIMER(t3522); TIMER(t3550); TIMER(t3555);
    TIMER(t3560); TIMER(t3570); TIMER(mobile_reachable);
    TIMER(implicit_deregistration);
#undef TIMER
    for (i = 0; i < sessions; i++) {
        f->sess[i].id = 3 + i;
        f->sess[i].psi = 5 + i;
        f->sess[i].amf_ue_id = f->ue.id;
        f->sess[i].ran_ue_id = f->ran.id;
        f->sess[i].sbi.type = OGS_SBI_OBJ_SESS_TYPE;
        f->sess[i].sm_context_ref = "registered-sm-context";
        ogs_list_add(&f->ue.sess_list, &f->sess[i]);
    }
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_registered);
}

static void fixture_final(void)
{
    CLEAR_5G_AKA_CONFIRMATION(&f->ue);
    CLEAR_5G_AKA_PENDING(&f->ue);
    if (f->ue.confirmation_for_5g_aka.confirmed_client)
        registration_client_remove(f->ue.confirmation_for_5g_aka.confirmed_client);
    if (f->ue.confirmation_for_5g_aka.client)
        registration_client_remove(f->ue.confirmation_for_5g_aka.client);
#define TIMER(name) ogs_timer_delete(f->ue.name.timer)
    TIMER(t3513); TIMER(t3522); TIMER(t3550); TIMER(t3555);
    TIMER(t3560); TIMER(t3570); TIMER(mobile_reachable);
    TIMER(implicit_deregistration);
#undef TIMER
    ogs_timer_mgr_destroy(f->timers);
    ogs_hash_destroy(amf_self()->suci_hash);
    ogs_hash_destroy(amf_self()->supi_hash);
    amf_self()->suci_hash = f->saved_suci_hash;
    amf_self()->supi_hash = f->saved_supi_hash;
    amf_self()->num_of_integrity_order = f->num_of_integrity_order;
    amf_self()->integrity_order[0] = f->integrity_order;
    amf_self()->eir.enabled = f->eir_enabled;
    amf_self()->eir.unknown_action = f->unknown_action;
    amf_self()->eir.failure_action = f->failure_action;
    amf_self()->eir.missing_pei_action = f->missing_pei_action;
    ogs_free(f);
    f = NULL;
}

static void dispatch_ngksi(uint8_t type, bool protected, bool invalid,
        uint8_t tsc, uint8_t ksi)
{
    amf_event_t event = {0};
    ogs_nas_5gs_message_t message = {0}, inner = {0};
    ogs_nas_5gs_mobile_identity_guti_t guti = {0};
    ogs_nas_security_header_type_t h = {0};
    ogs_pkbuf_t *container = NULL;
    /* Only compared with the previous request, so it need not be decodable */
    uint8_t nas[] = { type, tsc, ksi };
    ogs_pkbuf_t *pkbuf = ogs_pkbuf_alloc(NULL, sizeof(nas));
    ogs_assert(pkbuf);
    ogs_pkbuf_put_data(pkbuf, nas, sizeof(nas));
    event.pkbuf = pkbuf;
    event.h.id = AMF_EVENT_5GMM_MESSAGE;
    event.amf_ue_id = f->ue.id;
    event.ran_ue_id = f->ran.id;
    event.ngap.code = f->ngap_code;
    event.nas.message = &message;
    h.integrity_protected = protected;
    h.ciphered = protected;
    event.nas.type = h.type;
    message.gmm.h.message_type = type;
    if (type == OGS_NAS_5GS_REGISTRATION_REQUEST) {
        message.gmm.registration_request.registration_type.value =
            OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL;
        message.gmm.registration_request.registration_type.tsc = tsc;
        message.gmm.registration_request.registration_type.ksi = ksi;
        guti.h.type = OGS_NAS_5GS_MOBILE_IDENTITY_GUTI;
        message.gmm.registration_request.mobile_identity.length = sizeof(guti);
        message.gmm.registration_request.mobile_identity.buffer = &guti;
    } else if (type == OGS_NAS_5GS_SERVICE_REQUEST) {
        message.gmm.service_request.ngksi.type = OGS_NAS_SERVICE_TYPE_DATA;
        message.gmm.service_request.ngksi.tsc = tsc;
        message.gmm.service_request.ngksi.value = ksi;
    } else if (type == OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE) {
        message.gmm.deregistration_request_from_ue.de_registration_type.tsc = tsc;
        message.gmm.deregistration_request_from_ue.de_registration_type.ksi = ksi;
        message.gmm.deregistration_request_from_ue.de_registration_type.access_type =
            OGS_ACCESS_TYPE_3GPP;
    } else if (type == OGS_NAS_5GS_AUTHENTICATION_RESPONSE) {
        ogs_nas_authentication_response_parameter_t *res =
            &message.gmm.authentication_response.authentication_response_parameter;
        res->length = OGS_MAX_RES_LEN;
        memset(res->res, 0xff, OGS_MAX_RES_LEN);
        if (!invalid)
            ogs_kdf_hxres_star(f->ue.rand, res->res, f->ue.hxres_star);
    } else if (type == OGS_NAS_5GS_AUTHENTICATION_FAILURE)
        message.gmm.authentication_failure.gmm_cause = OGS_5GMM_CAUSE_MAC_FAILURE;
    else if (type == OGS_NAS_5GS_SECURITY_MODE_COMPLETE && !invalid) {
        inner.gmm.h.extended_protocol_discriminator = OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GMM;
        inner.gmm.h.message_type = OGS_NAS_5GS_REGISTRATION_REQUEST;
        inner.gmm.registration_request.registration_type = f->ue.nas.registration;
        guti.h.type = OGS_NAS_5GS_MOBILE_IDENTITY_GUTI;
        inner.gmm.registration_request.mobile_identity.length = sizeof(guti);
        inner.gmm.registration_request.mobile_identity.buffer = &guti;
        container = ogs_nas_5gs_plain_encode(&inner);
        ogs_assert(container);
        message.gmm.security_mode_complete.presencemask =
            OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NAS_MESSAGE_CONTAINER_PRESENT;
        message.gmm.security_mode_complete.nas_message_container.length = container->len;
        message.gmm.security_mode_complete.nas_message_container.buffer = container->data;
    }
    ogs_fsm_dispatch(&f->ue.sm, &event);
    if (container) ogs_pkbuf_free(container);
    ogs_pkbuf_free(pkbuf);
}

static void dispatch(uint8_t type, bool protected, bool invalid)
{
    dispatch_ngksi(type, protected, invalid,
            protected ? f->ue.nas.amf.tsc : 0,
            protected ? f->ue.nas.amf.ksi : 7);
}

static void registration_checks_ngksi(abts_case *tc, void *data)
{
    int tsc, ksi, matches, sessions = *(int *)data;

    for (tsc = 0; tsc < 2; tsc++) {
        for (ksi = 0; ksi <= OGS_NAS_KSI_NO_KEY_IS_AVAILABLE; ksi++) {
            fixture_init(sessions);
            f->ue.nas.ue.tsc = f->ue.nas.amf.tsc = 0;
            f->ue.nas.ue.ksi = f->ue.nas.amf.ksi = 5;
            matches = tsc == 0 && ksi == 5;

            dispatch_ngksi(OGS_NAS_5GS_REGISTRATION_REQUEST,
                    true, false, tsc, ksi);
            ABTS_INT_EQUAL(tc, !matches, f->auth);
            if (!matches) {
                ABTS_INT_EQUAL(tc, 0, f->auth_tsc);
                ABTS_INT_EQUAL(tc, 5, f->auth_ksi);
            }
            ABTS_INT_EQUAL(tc, tsc, f->ue.nas.ue.tsc);
            ABTS_INT_EQUAL(tc, ksi, f->ue.nas.ue.ksi);
            ABTS_INT_EQUAL(tc, matches, f->continuation);
            ABTS_INT_EQUAL(tc, 0, f->releases);
            ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, (matches ?
                        gmm_state_initial_context_setup : gmm_state_authentication)));
            fixture_final();
        }
    }
}

static void assert_preserved(abts_case *tc, int sessions)
{
    ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
    ABTS_INT_EQUAL(tc, 0, f->releases);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
}

static void assert_restored(abts_case *tc, int sessions)
{
    assert_preserved(tc, sessions);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_registered));
    ABTS_INT_EQUAL(tc, 2, f->ue.nas.ue.ksi);
    ABTS_INT_EQUAL(tc, 2, f->ue.nas.amf.ksi);
    ABTS_INT_EQUAL(tc, 1, f->ue.nas.ue.tsc);
    ABTS_INT_EQUAL(tc, 1, f->ue.nas.amf.tsc);
    ABTS_INT_EQUAL(tc, 41, f->ue.ul_count.i32);
    ABTS_TRUE(tc, f->ue.ul_count_accepted);
    ABTS_INT_EQUAL(tc, 37, f->ue.dl_count);
    ABTS_INT_EQUAL(tc, 0x11, f->ue.kamf[0]);
    ABTS_INT_EQUAL(tc, 0x22, f->ue.knas_int[0]);
    ABTS_TRUE(tc, !memcmp(f->ue.kamf, f->ue.memento.kamf, sizeof(f->ue.kamf)));
    ABTS_TRUE(tc, !memcmp(f->ue.knas_int, f->ue.memento.knas_int,
                sizeof(f->ue.knas_int)));
    ABTS_TRUE(tc, SECURITY_CONTEXT_IS_VALID(&f->ue));
    ABTS_TRUE(tc, !f->ue.registration_session_release_after_authentication);
}

static void provide_confirmation_uri(void)
{
    f->ue.confirmation_for_5g_aka.pending_uri = ogs_strdup(
            "http://127.0.0.1/ue-authentications/test/5g-aka-confirmation");
}

static void simulate_discovery_failure(ogs_sbi_xact_t *xact)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
    registration_discovery_failure(xact);
    ogs_log_set_domain_level(__gmm_log_domain, level);
}

static void failure_confirmation_response(int status)
{
    amf_event_t event = {0};
    ogs_sbi_message_t message = {0};
    OpenAPI_confirmation_data_response_t response = {0};

    if (!status) {
        /* Exercise the same discovery/timeout handler as a real SBI expiry. */
        simulate_discovery_failure(&f->confirmation_xact);
        ogs_sbi_request_free(f->confirmation_xact.request);
        f->confirmation_xact.request = NULL;
        return;
    }
    event.h.id = OGS_EVENT_SBI_CLIENT;
    event.amf_ue_id = f->ue.id;
    event.h.sbi.state = f->confirmation_xact.state;
    event.h.sbi.message = &message;
    message.h.service.name = "nausf-auth";
    message.h.method = OGS_SBI_HTTP_METHOD_PUT;
    message.h.resource.component[0] = OGS_SBI_RESOURCE_NAME_UE_AUTHENTICATIONS;
    message.h.resource.component[2] = OGS_SBI_RESOURCE_NAME_5G_AKA_CONFIRMATION;
    message.res_status = status;
    response.auth_result = OpenAPI_auth_result_AUTHENTICATION_FAILURE;
    message.ConfirmationDataResponse = &response;

    f->ue.confirmation_for_5g_aka.xact_id = OGS_INVALID_POOL_ID;
    ogs_list_remove(&f->ue.sbi.xact_list, &f->confirmation_xact);
    ogs_sbi_request_free(f->confirmation_xact.request);
    f->confirmation_xact.request = NULL;
    ogs_fsm_dispatch(&f->ue.sm, &event);
}

static void failures_preserve_sessions(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int sessions = *(int *)data;
    int i;
    uint8_t failures[] = {
        OGS_NAS_5GS_AUTHENTICATION_RESPONSE,
        OGS_NAS_5GS_AUTHENTICATION_FAILURE,
        OGS_NAS_5GS_SECURITY_MODE_REJECT,
        OGS_NAS_5GS_SECURITY_MODE_COMPLETE,
    };
    for (i = 0; i < OGS_ARRAY_SIZE(failures); i++) {
        fixture_init(sessions);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
        ABTS_INT_EQUAL(tc, 1, f->auth);
        ABTS_TRUE(tc, f->ue.registration_session_release_after_authentication);
        assert_preserved(tc, sessions);
        memset(f->ue.kamf, 0x55, sizeof(f->ue.kamf));
        memset(f->ue.knas_int, 0x55, sizeof(f->ue.knas_int));
        f->ue.ul_count.i32 = f->ue.dl_count = 0;
        f->ue.ul_count_accepted = false;
        if (i < 2)
            provide_confirmation_uri();
        if (i >= 2) {
            OGS_FSM_TRAN(&f->ue.sm, gmm_state_security_mode);
            f->ue.security_context_available = 1;
        }
        if (failures[i] == OGS_NAS_5GS_SECURITY_MODE_COMPLETE &&
                level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        dispatch(failures[i], i >= 2, true);
        if (i < 2) {
            ABTS_INT_EQUAL(tc, 1, f->null_confirmations);
            ABTS_INT_EQUAL(tc, AMF_AUTH_FAILURE_REJECT,
                    f->confirmation_xact.state);
            ABTS_INT_EQUAL(tc, 0, f->rejects);
            failure_confirmation_response(OGS_SBI_HTTP_STATUS_OK);
            ABTS_INT_EQUAL(tc, 1, f->rejects);
        }
        ogs_log_set_domain_level(__gmm_log_domain, level);
        assert_restored(tc, sessions);
        fixture_final();
    }
}

static void exhausted_challenge_reports_failure(abts_case *tc, void *data)
{
    amf_event_t event = {0};

    fixture_init(1);
    dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
    provide_confirmation_uri();
    f->ue.t3560.pkbuf = ogs_pkbuf_alloc(NULL, 1);
    f->ue.t3560.retry_count = amf_timer_cfg(AMF_TIMER_T3560)->max_count;
    event.h.id = AMF_EVENT_5GMM_TIMER;
    event.h.timer_id = AMF_TIMER_T3560;
    event.amf_ue_id = f->ue.id;
    ogs_fsm_dispatch(&f->ue.sm, &event);
    ABTS_INT_EQUAL(tc, 1, f->null_confirmations);
    ABTS_INT_EQUAL(tc, AMF_AUTH_FAILURE_REJECT, f->confirmation_xact.state);
    ABTS_INT_EQUAL(tc, 0, f->rejects);

    failure_confirmation_response(0);
    ABTS_INT_EQUAL(tc, 1, f->rejects);
    assert_restored(tc, 1);
    fixture_final();
}

static void retry_after_failure_confirmation(abts_case *tc, void *data)
{
    const uint8_t causes[] = {
        OGS_5GMM_CAUSE_SYNCH_FAILURE, OGS_5GMM_CAUSE_NGKSI_ALREADY_IN_USE };
    int status = *(int *)data;
    int i;

    for (i = 0; i < OGS_ARRAY_SIZE(causes); i++) {
        amf_event_t event = {0};
        ogs_nas_5gs_message_t nas = {0};
        ogs_nas_authentication_failure_parameter_t *parameter =
            &nas.gmm.authentication_failure.authentication_failure_parameter;

        fixture_init(0);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        provide_confirmation_uri();

        event.h.id = AMF_EVENT_5GMM_MESSAGE;
        event.amf_ue_id = f->ue.id;
        event.ran_ue_id = f->ran.id;
        event.nas.message = &nas;
        nas.gmm.h.message_type = OGS_NAS_5GS_AUTHENTICATION_FAILURE;
        nas.gmm.authentication_failure.gmm_cause = causes[i];
        parameter->length = OGS_AUTS_LEN;
        memset(parameter->auts, 0x5a, OGS_AUTS_LEN);
        nas.gmm.authentication_failure.presencemask =
            OGS_NAS_5GS_AUTHENTICATION_FAILURE_AUTHENTICATION_FAILURE_PARAMETER_PRESENT;
        ogs_fsm_dispatch(&f->ue.sm, &event);

        /* [Issue #5373] A repeated request is ignored while the failure is
         * reported. It must not turn the resynchronization into a retry. */
        f->ngap_code = NGAP_ProcedureCode_id_UplinkNASTransport;
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);

        ABTS_INT_EQUAL(tc, 1, f->auth);
        ABTS_INT_EQUAL(tc, 1, f->null_confirmations);
        ABTS_INT_EQUAL(tc, i == 0 ? AMF_AUTH_FAILURE_RESYNC :
                AMF_AUTH_FAILURE_RETRY, f->confirmation_xact.state);

        /* A queued expiry cannot start another confirmation or reject. */
        event.h.id = AMF_EVENT_5GMM_TIMER;
        event.h.timer_id = AMF_TIMER_T3560;
        ogs_fsm_dispatch(&f->ue.sm, &event);
        ABTS_INT_EQUAL(tc, 1, f->null_confirmations);
        ABTS_INT_EQUAL(tc, 0, f->rejects);

        failure_confirmation_response(status);
        ABTS_INT_EQUAL(tc, 2, f->auth);
        ABTS_INT_EQUAL(tc, 0, f->rejects);
        if (!i)
            ABTS_TRUE(tc, !memcmp(f->retry_auts, parameter->auts, OGS_AUTS_LEN));
        fixture_final();
    }
}

static void local_ausf_failure_rejects_before_restore(abts_case *tc, void *data)
{
    const int states[] = {
        AMF_AUTH_CONFIRM, AMF_AUTH_FAILURE_RESYNC, AMF_AUTH_FAILURE_RETRY
    };
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int i;

    for (i = 0; i < OGS_ARRAY_SIZE(states); i++) {
        fixture_init(1);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        provide_confirmation_uri();
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);

        if (states[i] == AMF_AUTH_CONFIRM) {
            /* The UE supplied a valid RES*, but the PUT cannot be created. */
            f->local_sbi_error = OGS_ERROR;
            dispatch(OGS_NAS_5GS_AUTHENTICATION_RESPONSE, false, false);
        } else if (states[i] == AMF_AUTH_FAILURE_RESYNC) {
            /* The old challenge was reported. Fail the next vector POST
             * after its transaction has been added to the UE. */
            report_authentication_failure(&f->ue.sm, &f->ue, states[i]);
            ABTS_INT_EQUAL(tc, 1, f->null_confirmations);
            f->local_sbi_error = OGS_NOTFOUND;
            failure_confirmation_response(OGS_SBI_HTTP_STATUS_OK);
        } else {
            /* Both the null PUT and the retry POST fail. Only the POST
             * should reject the pending Registration Request. */
            f->local_sbi_error = OGS_NOTFOUND;
            report_authentication_failure(&f->ue.sm, &f->ue, states[i]);
        }
        ogs_log_set_domain_level(__gmm_log_domain, level);

        ABTS_INT_EQUAL(tc, 1, f->rejects);
        ABTS_INT_EQUAL(tc, OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                f->reject_cause);
        ABTS_TRUE(tc, f->state_at_reject ==
                (ogs_fsm_handler_t)gmm_state_authentication);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sbi.xact_list));
        assert_restored(tc, 1);
        fixture_final();
    }
}

static void initial_vector_not_found_rejects_registration(
        abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);

    fixture_init(0);
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_de_registered);
    f->local_sbi_error = OGS_NOTFOUND;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
    dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
    ogs_log_set_domain_level(__gmm_log_domain, level);

    ABTS_INT_EQUAL(tc, 1, f->rejects);
    ABTS_INT_EQUAL(tc, OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, f->reject_cause);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_de_registered));
    ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sbi.xact_list));
    fixture_final();
}

static void ausf_transport_failure_rejects_with_gateway_timeout(
        abts_case *tc, void *data)
{
    const int states[] = { AMF_AUTH_VECTOR, AMF_AUTH_CONFIRM };
    int i;

    for (i = 0; i < OGS_ARRAY_SIZE(states); i++) {
        ogs_sbi_xact_t xact = {0};

        fixture_init(1);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        f->ue.confirmation_for_5g_aka.xact_id = xact.id = 1;
        xact.sbi_object = &f->ue.sbi;
        xact.sbi_object_type = OGS_SBI_OBJ_UE_TYPE;
        xact.sbi_object_id = f->ue.id;
        xact.requester_nf_type = OpenAPI_nf_type_AMF;
        xact.service_name = OpenAPI_service_name_nausf_auth;
        xact.state = states[i];
        ogs_list_add(&f->ue.sbi.xact_list, &xact);
        /* The challenge stays pending until the AUSF confirms it. */
        if (states[i] == AMF_AUTH_CONFIRM)
            provide_confirmation_uri();
        simulate_discovery_failure(&xact);
        ABTS_INT_EQUAL(tc, 1, f->rejects);
        ABTS_INT_EQUAL(tc, OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT,
                f->sbi_reject_status);

        /* [Issue #5373] The UE was rejected but is still in the same state.
         * Its retry with the same request must start authentication. */
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
        ABTS_INT_EQUAL(tc, OGS_INVALID_POOL_ID,
                f->ue.confirmation_for_5g_aka.xact_id);
        ABTS_PTR_EQUAL(tc, NULL, f->ue.confirmation_for_5g_aka.pending_uri);
        ABTS_INT_EQUAL(tc, 1, f->auth);
        f->ngap_code = NGAP_ProcedureCode_id_UplinkNASTransport;
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        ABTS_INT_EQUAL(tc, 2, f->auth);
        fixture_final();
    }
}

static void namf_transfer_update_ignores_auth_tag(abts_case *tc, void *data)
{
    ogs_sbi_xact_t xact = {0};
    ogs_sbi_discovery_option_t option = {0};

    fixture_init(0);
    f->ue.nas.registration.value = OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL;
    f->ue.amf_ue_context_transfer_state = REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE;
    option.guami_presence = true;

    /* A transfer-status update can inherit the triggering event's SBI state.
     * Discovery must still take the old-AMF fallback for the Namf service. */
    xact.id = 1;
    xact.sbi_object = &f->ue.sbi;
    xact.sbi_object_type = OGS_SBI_OBJ_UE_TYPE;
    xact.sbi_object_id = f->ue.id;
    xact.requester_nf_type = OpenAPI_nf_type_AMF;
    xact.service_name = OpenAPI_service_name_namf_comm;
    xact.state = AMF_AUTH_FAILURE_REJECT;
    xact.discovery_option = &option;
    ogs_list_add(&f->ue.sbi.xact_list, &xact);

    simulate_discovery_failure(&xact);
    ABTS_INT_EQUAL(tc, UE_CONTEXT_INITIAL_STATE, f->ue.amf_ue_context_transfer_state);
    ABTS_INT_EQUAL(tc, OGS_SBI_HTTP_STATUS_GATEWAY_TIMEOUT, f->sbi_reject_status);
    fixture_final();
}

static void not_transferred_response_releases_ran(abts_case *tc, void *data)
{
    amf_event_t event = {0};
    ogs_sbi_message_t message = {0};
    OpenAPI_ue_reg_status_update_rsp_data_t response = {0};

    fixture_init(0);
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_exception);
    f->ue.amf_ue_context_transfer_state = REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE;
    event.h.id = OGS_EVENT_SBI_CLIENT;
    event.amf_ue_id = f->ue.id;
    event.h.sbi.state = AMF_AUTH_FAILURE_REJECT;
    event.h.sbi.message = &message;
    message.h.service.name = "namf-comm";
    message.h.method = OGS_SBI_HTTP_METHOD_POST;
    message.h.resource.component[0] = OGS_SBI_RESOURCE_NAME_UE_CONTEXTS;
    message.h.resource.component[2] = OGS_SBI_RESOURCE_NAME_TRANSFER_UPDATE;
    message.res_status = OGS_SBI_HTTP_STATUS_OK;
    response.reg_status_transfer_complete = false;
    message.UeRegStatusUpdateRspData = &response;

    ogs_fsm_dispatch(&f->ue.sm, &event);
    ABTS_INT_EQUAL(tc, UE_CONTEXT_INITIAL_STATE, f->ue.amf_ue_context_transfer_state);
    ABTS_INT_EQUAL(tc, 1, f->ran_releases);
    ABTS_INT_EQUAL(tc, NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE, f->ran.ue_ctx_rel_action);
    fixture_final();
}

static void unverified_nas_is_discarded(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int i, sessions = *(int *)data;
    for (i = 0; i < 2; i++) {
        fixture_init(sessions);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        if (i) {
            OGS_FSM_TRAN(&f->ue.sm, gmm_state_security_mode);
            f->ue.security_context_available = 1;
            ogs_timer_start(f->ue.t3560.timer, ogs_time_from_sec(1));
            if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
            dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, false, false);
            ogs_log_set_domain_level(__gmm_log_domain, level);
            ABTS_TRUE(tc, f->ue.t3560.timer->running);
            f->ue.mac_failed = 1;
            if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
            dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
            ogs_log_set_domain_level(__gmm_log_domain, level);
            ABTS_TRUE(tc, f->ue.t3560.timer->running);
            f->ue.mac_failed = 0;
        }
        dispatch(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE, false, false);
        assert_preserved(tc, sessions);
        ABTS_INT_EQUAL(tc, OGS_NAS_5GS_REGISTRATION_REQUEST, f->ue.nas.message_type);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm,
                    (i ? gmm_state_security_mode : gmm_state_authentication)));
        fixture_final();
    }
}

static void release_response(int i)
{
    ogs_sbi_xact_t *xact;
    amf_sess_t *sess = registration_sess(f->sess[i].id);
    if (sess) {
        ogs_list_for_each(&sess->sbi.xact_list, xact) {
            if (xact == &f->xact[i]) {
                ogs_list_remove(&sess->sbi.xact_list, xact);
                break;
            }
        }
    }
    amf_nsmf_pdusession_handle_release_sm_context(&f->ue, &f->ran, sess,
            f->xact[i].state);
}

static void start_security_mode(void)
{
    dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_security_mode);
    f->ue.security_context_available = 1;
}

static void equipment_response(int http_status, const char *problem_cause,
        OpenAPI_equipment_status_e status)
{
    amf_event_t event = {0};
    ogs_sbi_message_t message = {0};
    OpenAPI_eir_response_data_t response = {0};
    OpenAPI_problem_details_t problem = {0};
    event.h.id = OGS_EVENT_SBI_CLIENT;
    event.h.sbi.message = &message;
    event.amf_ue_id = f->ue.id;
    message.h.service.name = "n5g-eir-eic";
    message.h.resource.component[0] = OGS_SBI_RESOURCE_NAME_EQUIPMENT_STATUS;
    message.res_status = http_status;
    response.status = status;
    if (http_status == OGS_SBI_HTTP_STATUS_OK)
        message.EirResponseData = &response;
    if (problem_cause) {
        problem.cause = (char *)problem_cause;
        message.ProblemDetails = &problem;
    }
    ogs_fsm_dispatch(&f->ue.sm, &event);
}

static void equipment_status(OpenAPI_equipment_status_e status)
{
    equipment_response(OGS_SBI_HTTP_STATUS_OK, NULL, status);
}

static void eir_policy_completes_registration(abts_case *tc, void *data)
{
    enum { UNKNOWN, HTTP_FAILURE, SEND_FAILURE, ASYNC_FAILURE, MISSING_PEI };
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int scenario, reject, i, sessions = *(int *)data;

    for (scenario = UNKNOWN; scenario <= MISSING_PEI; scenario++) {
        for (reject = 0; reject < 2; reject++) {
            amf_event_t event = {0};
            ogs_eir_action_e action = reject ?
                OGS_EIR_ACTION_REJECT : OGS_EIR_ACTION_ALLOW;

            fixture_init(sessions);
            start_security_mode();
            amf_self()->eir.enabled = true;
            amf_self()->eir.unknown_action = action;
            amf_self()->eir.failure_action = action;
            amf_self()->eir.missing_pei_action = action;
            if (scenario == SEND_FAILURE)
                f->eir_result = OGS_ERROR;
            else if (scenario == MISSING_PEI)
                f->ue.pei = NULL;

            assert_preserved(tc, sessions);
            ABTS_TRUE(tc, f->ue.registration_session_release_after_authentication);
            if (scenario == MISSING_PEI &&
                    level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
            dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
            ogs_log_set_domain_level(__gmm_log_domain, level);
            ABTS_INT_EQUAL(tc, scenario != MISSING_PEI, f->eir);
            ABTS_TRUE(tc, !f->ue.can_restore_context);

            if (scenario == UNKNOWN || scenario == HTTP_FAILURE ||
                    scenario == ASYNC_FAILURE) {
                assert_preserved(tc, sessions);
                ABTS_TRUE(tc, f->ue.eir_check_pending);
                ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_security_mode));
                if (scenario == UNKNOWN)
                    equipment_response(OGS_SBI_HTTP_STATUS_NOT_FOUND,
                            "ERROR_EQUIPMENT_UNKNOWN", OpenAPI_equipment_status_NULL);
                else if (scenario == HTTP_FAILURE)
                    equipment_response(OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                            NULL, OpenAPI_equipment_status_NULL);
                else {
                    /* The timeout/discovery-failure event enters the real FSM;
                     * transport and wall-clock timers remain outside this fixture. */
                    event.h.id = AMF_EVENT_5GMM_EIR_FAILURE;
                    event.amf_ue_id = f->ue.id;
                    ogs_fsm_dispatch(&f->ue.sm, &event);
                }
            }

            ABTS_TRUE(tc, !f->ue.eir_check_pending);
            ABTS_INT_EQUAL(tc, 1, f->releases);
            ABTS_INT_EQUAL(tc, 0, f->continuation);
            ABTS_INT_EQUAL(tc, reject, f->rejects);
            ABTS_INT_EQUAL(tc, !reject, f->ue.registration_session_release_pending);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, (reject ?
                        gmm_state_exception : gmm_state_initial_context_setup)));
            if (reject)
                ABTS_INT_EQUAL(tc, scenario == UNKNOWN || scenario == MISSING_PEI ?
                        OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED :
                        OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, f->reject_cause);

            for (i = sessions - 1; i >= 0; i--) {
                ABTS_INT_EQUAL(tc, reject ? AMF_RELEASE_SM_CONTEXT_NO_STATE :
                        AMF_RELEASE_SM_CONTEXT_AUTHENTICATED_REGISTRATION,
                        f->xact[i].state);
                release_response(i);
                ABTS_INT_EQUAL(tc, i, ogs_list_count(&f->ue.sess_list));
                ABTS_INT_EQUAL(tc, i, amf_sess_xact_count(&f->ue));
                ABTS_INT_EQUAL(tc, !reject && i == 0, f->continuation);
            }
            ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
            ABTS_INT_EQUAL(tc, reject, f->ran_releases);
            ABTS_INT_EQUAL(tc, 1, f->auth);
            if (reject)
                ABTS_INT_EQUAL(tc, NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE,
                        f->ran.ue_ctx_rel_action);
            fixture_final();
        }
    }
}

static void eir_and_last_release(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int enabled, sessions = *(int *)data;
    for (enabled = 0; enabled < 2; enabled++) {
        fixture_init(sessions);
        start_security_mode();
        amf_self()->eir.enabled = enabled;
        dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
        ABTS_TRUE(tc, !f->ue.can_restore_context);
        if (enabled) {
            assert_preserved(tc, sessions);
            ABTS_INT_EQUAL(tc, 1, f->eir);
            ABTS_TRUE(tc, f->ue.eir_check_pending);

            /* A matching ngKSI cannot replace integrity during the 5G-EIR check. */
            dispatch_ngksi(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE,
                    false, false, f->ue.nas.amf.tsc, f->ue.nas.amf.ksi);
            ABTS_TRUE(tc, f->ue.eir_check_pending);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_security_mode));
            assert_preserved(tc, sessions);
            equipment_status(OpenAPI_equipment_status_WHITELISTED);
        }
        ABTS_INT_EQUAL(tc, 1, f->releases);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        ABTS_TRUE(tc, f->ue.registration_session_release_pending);
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_initial_context_setup));
        ABTS_TRUE(tc, f->ue.registration_session_release_pending);
        ABTS_INT_EQUAL(tc, 1, f->auth);
        ABTS_INT_EQUAL(tc, 1, f->releases);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, sessions, amf_sess_xact_count(&f->ue));
        if (sessions == 2) {
            release_response(1);
            ABTS_INT_EQUAL(tc, 0, f->continuation);
            ABTS_INT_EQUAL(tc, 1, ogs_list_count(&f->ue.sess_list));
        }
        release_response(0);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, 1, f->continuation);
        ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_initial_context_setup));
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        release_response(0);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, 1, f->continuation);
        fixture_final();
    }
}

static void cancelled_release_does_not_resume(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int sessions = *(int *)data, reason, i;
    for (reason = 0; reason < 4; reason++) {
        fixture_init(sessions);
        start_security_mode();
        dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
        if (reason == 0)
            f->ue.registration_session_release_pending = false;
        else if (reason == 1)
            f->ran.ue_ctx_rel_action = NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE;
        else if (reason == 2)
            f->ue.ran_ue_id = OGS_INVALID_POOL_ID;
        else
            OGS_FSM_TRAN(&f->ue.sm, gmm_state_authentication);
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        for (i = sessions - 1; i >= 0; i--)
            release_response(i);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
        fixture_final();
    }
}

static void other_procedures_keep_sessions(abts_case *tc, void *data)
{
    int service, sessions = *(int *)data;
    for (service = 0; service < 2; service++) {
        fixture_init(sessions);
        /* Model completion of a transferred Registration or a Service
         * Request. Neither procedure selected same-AMF re-registration
         * deletion, so passing SMC must preserve the existing sessions. */
        f->ue.nas.message_type = service ? OGS_NAS_5GS_SERVICE_REQUEST :
            OGS_NAS_5GS_REGISTRATION_REQUEST;
        f->ue.can_restore_context = false;
        f->ue.registration_session_release_after_authentication = false;
        OGS_FSM_TRAN(&f->ue.sm, gmm_state_security_mode);
        gmm_security_mode_completed(&f->ue.sm, &f->ue);
        ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, 0, f->releases);
        ABTS_INT_EQUAL(tc, 1, f->continuation);
        ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
        fixture_final();
    }
}

static void eir_rejection_releases_sessions(abts_case *tc, void *data)
{
    int sessions = *(int *)data;
    fixture_init(sessions);
    start_security_mode();
    amf_self()->eir.enabled = true;
    dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
    assert_preserved(tc, sessions);
    equipment_status(OpenAPI_equipment_status_BLACKLISTED);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_exception));
    ABTS_TRUE(tc, !f->ue.can_restore_context);
    ABTS_INT_EQUAL(tc, 1, f->releases);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    ABTS_INT_EQUAL(tc, 1, f->rejects);
    fixture_final();
}

static void cancel_removes_only_registration_transactions(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int i, sessions = *(int *)data;
    fixture_init(sessions);
    start_security_mode();
    dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
    f->unrelated_xact.state = AMF_UPDATE_SM_CONTEXT_MODIFIED;
    f->unrelated_xact.sbi_object = &f->sess[0].sbi;
    f->unrelated_xact.sbi_object_type = OGS_SBI_OBJ_SESS_TYPE;
    ogs_list_add(&f->sess[0].sbi.xact_list, &f->unrelated_xact);
    amf_sbi_cancel_registration_session_release(&f->ue);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_initial_context_setup));
    ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
    ABTS_TRUE(tc, !f->ue.registration_session_release_after_authentication);
    ABTS_INT_EQUAL(tc, 1, amf_sess_xact_count(&f->ue));
    ABTS_PTR_EQUAL(tc, &f->unrelated_xact,
            ogs_list_first(&f->sess[0].sbi.xact_list));
    ogs_list_remove(&f->sess[0].sbi.xact_list, &f->unrelated_xact);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
    for (i = sessions - 1; i >= 0; i--)
        release_response(i);
    ogs_log_set_domain_level(__gmm_log_domain, level);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
    fixture_final();
}

static void release_timeout_cancels_registration(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int present, i, sessions = *(int *)data;
    for (present = 0; present < 3; present++) {
        fixture_init(sessions);
        start_security_mode();
        dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
        if (!present)
            f->ran_removed = true;
        else if (present == 2)
            f->ue.ran_ue_id = OGS_INVALID_POOL_ID;
        /* This is the production timeout/discovery failure handler invoked
         * synchronously; no peer timeout or artificial timer ENTRY is used. */
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        amf_nnrf_handle_failed_amf_discovery(&f->xact[0]);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_initial_context_setup));
        ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, present == 1, f->ran_releases);
        ABTS_INT_EQUAL(tc, present == 1, f->rejects);
        ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
        ABTS_INT_EQUAL(tc, 0, amf_sess_xact_count(&f->ue));
        if (present == 1) {
            ABTS_INT_EQUAL(tc, NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE,
                    f->ran.ue_ctx_rel_action);
        }
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        for (i = sessions - 1; i >= 0; i--)
            release_response(i);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        fixture_final();
    }
}

static void restarted_registration_retains_deferred_release(abts_case *tc, void *data)
{
    int sessions = *(int *)data;
    fixture_init(sessions);
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_initial_context_setup);
    dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
    ABTS_TRUE(tc, f->ue.registration_session_release_after_authentication);
    assert_preserved(tc, sessions);
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_security_mode);
    f->ue.security_context_available = 1;
    dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
    ABTS_INT_EQUAL(tc, 1, f->releases);
    ABTS_TRUE(tc, f->ue.registration_session_release_pending);
    fixture_final();
}

static void pending_activation_allows_registration(abts_case *tc, void *data)
{
    int initial_context_setup, sessions = *(int *)data;
    for (initial_context_setup = 0; initial_context_setup < 2;
            initial_context_setup++) {
        fixture_init(sessions);
        if (initial_context_setup)
            OGS_FSM_TRAN(&f->ue.sm, gmm_state_initial_context_setup);
        /* The N3 path can be usable before the final ACTIVATED response
         * arrives. This unrelated transaction must not discard a new
         * Registration Request or release the established sessions. */
        f->unrelated_xact.state = AMF_UPDATE_SM_CONTEXT_ACTIVATED;
        f->unrelated_xact.sbi_object = &f->sess[0].sbi;
        f->unrelated_xact.sbi_object_type = OGS_SBI_OBJ_SESS_TYPE;
        ogs_list_add(&f->sess[0].sbi.xact_list, &f->unrelated_xact);
        dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
        ABTS_INT_EQUAL(tc, 1, f->auth);
        assert_preserved(tc, sessions);
        ABTS_TRUE(tc, f->ue.registration_session_release_after_authentication);
        ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
        ABTS_INT_EQUAL(tc, 1, amf_sess_xact_count(&f->ue));
        ABTS_PTR_EQUAL(tc, &f->unrelated_xact,
                ogs_list_first(&f->sess[0].sbi.xact_list));
        ABTS_INT_EQUAL(tc, AMF_UPDATE_SM_CONTEXT_ACTIVATED,
                f->unrelated_xact.state);
        fixture_final();
    }

    fixture_init(sessions);
    f->unrelated_xact.state = AMF_UPDATE_SM_CONTEXT_ACTIVATED;
    f->unrelated_xact.sbi_object = &f->sess[0].sbi;
    f->unrelated_xact.sbi_object_type = OGS_SBI_OBJ_SESS_TYPE;
    ogs_list_add(&f->sess[0].sbi.xact_list, &f->unrelated_xact);
    dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, true, false);
    ABTS_INT_EQUAL(tc, 0, f->auth);
    ABTS_INT_EQUAL(tc, 0, f->releases);
    ABTS_INT_EQUAL(tc, 1, f->continuation);
    ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
    ABTS_TRUE(tc, !f->ue.registration_session_release_after_authentication);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_initial_context_setup));
    ABTS_INT_EQUAL(tc, 1, amf_sess_xact_count(&f->ue));
    ABTS_PTR_EQUAL(tc, &f->unrelated_xact,
            ogs_list_first(&f->sess[0].sbi.xact_list));
    fixture_final();
}

static void late_release_does_not_restart_authentication(abts_case *tc, void *data)
{
    int started, i, sessions = *(int *)data;
    for (started = 0; started < 2; started++) {
        fixture_init(sessions);
        for (i = 0; i < sessions; i++) {
            f->xact[i].state = AMF_RELEASE_SM_CONTEXT_NO_STATE;
            f->xact[i].sbi_object = &f->sess[i].sbi;
            f->xact[i].sbi_object_type = OGS_SBI_OBJ_SESS_TYPE;
            ogs_list_add(&f->sess[i].sbi.xact_list, &f->xact[i]);
        }
        if (started) {
            dispatch(OGS_NAS_5GS_REGISTRATION_REQUEST, false, false);
            assert_preserved(tc, sessions);
        } else {
            /* Existing release-driven authentication starts only after
             * the last release response. No AKA has been requested yet. */
            OGS_FSM_TRAN(&f->ue.sm, gmm_state_authentication);
        }
        ABTS_INT_EQUAL(tc, started, f->auth);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
        ABTS_INT_EQUAL(tc, started,
                f->ue.registration_session_release_after_authentication);

        for (i = 0; i < sessions; i++) {
            /* amf-sm.c removes the completed SBI transaction before
             * delivering its response to the production Nsmf handler. */
            ogs_list_remove(&f->sess[i].sbi.xact_list, &f->xact[i]);
            amf_nsmf_pdusession_handle_release_sm_context(
                    &f->ue, &f->ran, &f->sess[i], AMF_RELEASE_SM_CONTEXT_NO_STATE);
            ABTS_INT_EQUAL(tc, started || i == sessions - 1, f->auth);
            ABTS_INT_EQUAL(tc, sessions - i - 1,
                    ogs_list_count(&f->ue.sess_list));
            ABTS_INT_EQUAL(tc, sessions - i - 1, amf_sess_xact_count(&f->ue));
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_authentication));
            ABTS_INT_EQUAL(tc, 0, f->releases);
            ABTS_INT_EQUAL(tc, 0, f->continuation);
        }
        fixture_final();
    }
}


static void mismatched_registration_failure_restores_context(
        abts_case *tc, void *data)
{
    int tsc, sessions = *(int *)data;
    for (tsc = 0; tsc < 2; tsc++) {
        fixture_init(sessions);
        /* The fixture's original context is mapped 1/2. */
        dispatch_ngksi(OGS_NAS_5GS_REGISTRATION_REQUEST,
                true, false, tsc, 4);
        ABTS_INT_EQUAL(tc, 1, f->auth);
        ABTS_INT_EQUAL(tc, 1, f->auth_tsc);
        ABTS_INT_EQUAL(tc, 2, f->auth_ksi);
        provide_confirmation_uri();
        dispatch(OGS_NAS_5GS_AUTHENTICATION_FAILURE, false, false);
        failure_confirmation_response(OGS_SBI_HTTP_STATUS_OK);
        assert_restored(tc, sessions);
        fixture_final();
    }
}

static void service_checks_received_ngksi(abts_case *tc, void *data)
{
    const struct {
        uint8_t tsc, ksi;
        bool protected, mac_failed, accepted;
    } cases[] = {
        { 0, 5, true, false, true },
        { 0, 4, true, false, false },
        { 1, 5, true, false, false },
        { 0, 7, true, false, false },
        { 0, 5, false, false, false },
        { 0, 5, true, true, false },
    };
    int i, sessions = *(int *)data;
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        fixture_init(sessions);
        f->ue.nas.amf.tsc = f->ue.nas.ue.tsc = 0;
        f->ue.nas.amf.ksi = f->ue.nas.ue.ksi = 5;
        f->ue.mac_failed = cases[i].mac_failed;
        f->ue.gnb_ostream_id = 1;
        f->ran.gnb_ostream_id = 2;
        f->ue.nr_tai.tac.v = 1;
        f->ran.saved.nr_tai.tac.v = 2;
        f->ue.t3513.pkbuf = ogs_pkbuf_alloc(NULL, 8);
        ogs_assert(f->ue.t3513.pkbuf);
        f->ue.t3513.retry_count = 2;
        ogs_timer_start(f->ue.t3513.timer, ogs_time_from_sec(1));
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        dispatch_ngksi(OGS_NAS_5GS_SERVICE_REQUEST,
                cases[i].protected, false, cases[i].tsc, cases[i].ksi);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_TRUE(tc, !f->ue.t3513.timer->running);
        ABTS_INT_EQUAL(tc, 0, f->ue.t3513.retry_count);
        ABTS_PTR_EQUAL(tc, NULL, f->ue.t3513.pkbuf);
        ABTS_INT_EQUAL(tc, cases[i].accepted, f->service_accepts);
        ABTS_INT_EQUAL(tc, !cases[i].accepted, f->rejects);
        if (!cases[i].accepted)
            ABTS_INT_EQUAL(tc,
                OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK,
                f->reject_cause);
        ABTS_INT_EQUAL(tc, 0, f->auth);
        ABTS_INT_EQUAL(tc, 0, f->ue.nas.amf.tsc);
        ABTS_INT_EQUAL(tc, 5, f->ue.nas.amf.ksi);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_registered));
        assert_preserved(tc, sessions);

        /* A rejected Service Request must not relabel the context used
         * to check a subsequent Registration Request. */
        if (!cases[i].accepted && cases[i].protected && !cases[i].mac_failed) {
            ABTS_INT_EQUAL(tc, 1, f->ue.gnb_ostream_id);
            ABTS_INT_EQUAL(tc, 1, f->ue.nr_tai.tac.v);
            dispatch_ngksi(OGS_NAS_5GS_REGISTRATION_REQUEST,
                    true, false, cases[i].tsc, cases[i].ksi);
            ABTS_INT_EQUAL(tc, 1, f->auth);
            ABTS_INT_EQUAL(tc, 0, f->auth_tsc);
            ABTS_INT_EQUAL(tc, 5, f->auth_ksi);
            assert_preserved(tc, sessions);
        }
        CLEAR_AMF_UE_TIMER(f->ue.t3513);
        fixture_final();
    }
}

static void deregistration_checks_current_message(abts_case *tc, void *data)
{
    const struct { uint8_t tsc, ksi; bool accepted; } cases[] = {
        { 0, 5, true }, { 0, 4, false },
        { 1, 5, false }, { 0, 7, false },
    };
    const struct {
        void (*handler)(ogs_fsm_t *, amf_event_t *);
        bool restore;
    } states[] = {
        { gmm_state_registered, true },
        { gmm_state_authentication, true },
        { gmm_state_authentication, false },
        { gmm_state_security_mode, true },
        { gmm_state_security_mode, false },
        { gmm_state_initial_context_setup, false },
    };
    int state, i, sessions = *(int *)data;
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    for (state = 0; state < OGS_ARRAY_SIZE(states); state++) {
        for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
            fixture_init(sessions);
            f->ue.nas.amf.tsc = 0;
            f->ue.nas.amf.ksi = 5;
            /* Check the current message, not a matching/stale previous one. */
            f->ue.nas.ue.tsc = cases[i].accepted ? 1 : 0;
            f->ue.nas.ue.ksi = cases[i].accepted ? 7 : 5;
            f->ue.can_restore_context = states[state].restore;
            OGS_FSM_TRAN(&f->ue.sm, states[state].handler);
            if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
            dispatch_ngksi(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE,
                    true, false, cases[i].tsc, cases[i].ksi);
            ogs_log_set_domain_level(__gmm_log_domain, level);
            ABTS_INT_EQUAL(tc, cases[i].accepted, f->releases);
            ABTS_INT_EQUAL(tc, sessions, ogs_list_count(&f->ue.sess_list));
            ABTS_INT_EQUAL(tc, 0, f->ue.nas.amf.tsc);
            ABTS_INT_EQUAL(tc, 5, f->ue.nas.amf.ksi);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, (cases[i].accepted ?
                        gmm_state_de_registered : states[state].handler)));
            fixture_final();
        }
    }

    for (state = 0; state < OGS_ARRAY_SIZE(states); state++) {
        if (states[state].restore ||
            states[state].handler == gmm_state_initial_context_setup)
            continue;

        fixture_init(sessions);
        OGS_FSM_TRAN(&f->ue.sm, states[state].handler);

        /* A failed MAC is not a plain cancellation on a first registration. */
        f->ue.mac_failed = 1;
        dispatch(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE, true, false);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, states[state].handler));
        assert_preserved(tc, sessions);

        /* A new challenge does not undo an established secure exchange. */
        CLEAR_SECURITY_CONTEXT(&f->ue);
        f->ue.integrity_verified = true;
        dispatch(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE, false, false);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, states[state].handler));
        assert_preserved(tc, sessions);

        /* Preserve cancellation before a protected transaction exists. */
        f->ue.integrity_verified = false;
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        dispatch_ngksi(OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE,
                false, false, 0, 7);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, 1, f->releases);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_de_registered));
        fixture_final();
    }
}

static void aka_allocates_native_ngksi(abts_case *tc, void *data)
{
    const struct {
        uint8_t amf_tsc, amf_ksi, ue_tsc, ue_ksi, expected[3];
    } cases[] = {
        { 0, 5, 0, 4, { 6, 0, 1 } },
        { 0, 5, 0, 6, { 0, 1, 2 } },
        { 0, 7, 0, 0, { 1, 2, 3 } },
        { 1, 5, 1, 0, { 6, 1, 2 } },
        { 0, 6, 0, 1, { 0, 2, 3 } },
    };
    ogs_sbi_message_t message = {0};
    OpenAPI_ue_authentication_ctx_t context = {0};
    OpenAPI_ue_authentication_ctx_5g_auth_data_t auth_data = {0};
    OpenAPI_av5g_aka_t vector = {0};
    OpenAPI_links_value_schema_t link = {0};
    OpenAPI_map_t map = {0};
    OpenAPI_lnode_t node = {0};
    OpenAPI_list_t links = {0};
    OpenAPI_confirmation_data_response_t failure = {
        .auth_result = OpenAPI_auth_result_AUTHENTICATION_FAILURE
    };
    ogs_sbi_message_t response = { .ConfirmationDataResponse = &failure };
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    amf_ue_t serving = {0};
    const struct { bool separate_ue, reused_uri; } resources[] = {
        { false, false }, { false, true },
        { true, false }, { true, true },
    };
    int i, attempt;

    message.http.location = "http://127.0.0.1:7777/nausf-auth/v1/ue-authentications/test";
    message.UeAuthenticationCtx = &context;
    context.auth_type = OpenAPI_auth_type_5G_AKA;
    context._5g_auth_data = &auth_data;
    context._links = &links;
    auth_data.av5g_aka = &vector;
    vector.rand = "00112233445566778899aabbccddeeff";
    vector.hxres_star = "ffeeddccbbaa99887766554433221100";
    vector.autn = "0123456789abcdef0123456789abcdef";
    link.href = "http://127.0.0.1:7777/nausf-auth/v1/ue-authentications/test/5g-aka-confirmation";
    map.key = OGS_SBI_RESOURCE_NAME_5G_AKA;
    map.value = &link;
    node.data = &map;
    links.first = links.last = &node;
    links.count = 1;

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        fixture_init(0);
        f->ue.abba_len = 2;
        f->ue.nas.amf.tsc = cases[i].amf_tsc;
        f->ue.nas.amf.ksi = cases[i].amf_ksi;
        f->ue.nas.ue.tsc = cases[i].ue_tsc;
        f->ue.nas.ue.ksi = cases[i].ue_ksi;
        for (attempt = 0; attempt < 3; attempt++) {
            ABTS_INT_EQUAL(tc, OGS_OK,
                    registration_ausf_authenticate(&f->ue, &message));
            ABTS_INT_EQUAL(tc, 0, f->ue.security_context_available);
            ABTS_INT_EQUAL(tc, 0, f->ue.nas.amf.tsc);
            ABTS_INT_EQUAL(tc, cases[i].expected[attempt], f->ue.nas.amf.ksi);
            ABTS_INT_EQUAL(tc, cases[i].ue_tsc, f->ue.nas.ue.tsc);
            ABTS_INT_EQUAL(tc, cases[i].ue_ksi, f->ue.nas.ue.ksi);
            ABTS_INT_EQUAL(tc, attempt + 1, f->auth_packets);
            ABTS_INT_EQUAL(tc, OGS_OK, f->auth_decode_result);
            ABTS_INT_EQUAL(tc, 0, f->auth_ngksi.tsc);
            ABTS_INT_EQUAL(tc, f->ue.nas.amf.ksi, f->auth_ngksi.value);
        }
        fixture_final();
    }
    /* A failed challenge retires a reused resource. A distinct previously
     * confirmed resource must remain available for deregistration. */
    for (i = 0; i < OGS_ARRAY_SIZE(resources); i++) {
        amf_ue_t *owner;
        const char *confirmed = resources[i].reused_uri ?
            link.href : "http://127.0.0.1/previous";
        int rv;

        fixture_init(0);
        /* The SUCI may belong to the same UE or a separate serving UE. */
        owner = resources[i].separate_ue ? &serving : &f->ue;
        ogs_hash_set(amf_self()->suci_hash,
                f->ue.suci, strlen(f->ue.suci), owner);
        owner->confirmation_for_5g_aka.resource_uri = ogs_strdup(confirmed);
        ABTS_INT_EQUAL(tc, OGS_OK,
                registration_ausf_authenticate(&f->ue, &message));
        ABTS_STR_EQUAL(tc, link.href, f->ue.confirmation_for_5g_aka.pending_uri);
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
        rv = registration_ausf_confirmation(&f->ue, &response);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, OGS_ERROR, rv);
        ABTS_TRUE(tc, !f->ue.confirmation_for_5g_aka.pending_uri);
        if (resources[i].reused_uri) {
            ABTS_TRUE(tc, !CHECK_5G_AKA_CONFIRMATION(owner));
        } else {
            ABTS_STR_EQUAL(tc, confirmed,
                    owner->confirmation_for_5g_aka.resource_uri);
        }
        if (owner == &serving)
            CLEAR_5G_AKA_CONFIRMATION(owner);
        fixture_final();
    }
}

static void partial_release_does_not_resume_registration(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);

    fixture_init(2);
    start_security_mode();
    /* The first release cannot start. The second can still complete. */
    f->local_sbi_error = OGS_ERROR;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);
    dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
    ABTS_TRUE(tc, !f->ue.registration_session_release_pending);
    ABTS_TRUE(tc, f->ue.registration_session_release_after_authentication);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    ABTS_INT_EQUAL(tc, 1, amf_sess_xact_count(&f->ue));
    release_response(1);
    ogs_log_set_domain_level(__gmm_log_domain, level);
    ABTS_INT_EQUAL(tc, 0, f->rejects);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&f->ue.sess_list));
    ABTS_PTR_EQUAL(tc, &f->sess[0], ogs_list_first(&f->ue.sess_list));

    /* Retry after the local failure. Only the remaining session needs release. */
    f->local_sbi_error = OGS_OK;
    dispatch(OGS_NAS_5GS_SECURITY_MODE_COMPLETE, true, false);
    ABTS_INT_EQUAL(tc, 1, amf_sess_xact_count(&f->ue));
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    release_response(0);
    ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
    ABTS_INT_EQUAL(tc, 1, f->continuation);
    fixture_final();
}

static void local_sbi_failures_return_to_caller(abts_case *tc, void *data)
{
    /* Transaction creation fails first, then discovery fails after linking. */
    const int errors[] = { OGS_ERROR, OGS_NOTFOUND };
    ogs_log_level_e level = ogs_log_get_domain_level(__gmm_log_domain);
    int i, rv;

    for (i = 0; i < OGS_ARRAY_SIZE(errors); i++) {
        fixture_init(1);
        f->local_sbi_error = errors[i];
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__gmm_log_domain, OGS_LOG_FATAL);

        rv = registration_real_ue_send(OpenAPI_service_name_npcf_am_policy_control,
                NULL, amf_npcf_am_policy_control_build_create, &f->ue, 0, NULL);
        ABTS_INT_EQUAL(tc, errors[i], rv);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sbi.xact_list));
        ABTS_INT_EQUAL(tc, 1, f->rejects);
        ABTS_INT_EQUAL(tc, OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED,
                f->reject_cause);

        /* N2 updates have no NAS payload to return to the UE. */
        rv = registration_real_sess_send(OpenAPI_service_name_nsmf_pdusession,
                NULL, amf_nsmf_pdusession_build_update_sm_context, &f->ran,
                &f->sess[0], AMF_UPDATE_SM_CONTEXT_ACTIVATED, NULL);
        ogs_log_set_domain_level(__gmm_log_domain, level);
        ABTS_INT_EQUAL(tc, errors[i], rv);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->sess[0].sbi.xact_list));
        ABTS_INT_EQUAL(tc, 0, f->session_nas_replies);
        fixture_final();
    }
}

static void late_sdm_delete_in_security_mode(abts_case *tc, void *data)
{
    amf_event_t event = {0};
    ogs_sbi_message_t message = {0};

    fixture_init(0);
    start_security_mode();
    f->ue.data_change_subscription.resource_uri =
        ogs_strdup("http://127.0.0.1/nudm-sdm/v2/test/sdm-subscriptions/1");
    f->ue.data_change_subscription.id = ogs_strdup("1");

    /* The SDM DELETE of a previous deregistration arrives late. */
    event.h.id = OGS_EVENT_SBI_CLIENT;
    event.amf_ue_id = f->ue.id;
    event.h.sbi.state = AMF_UE_INITIATED_DE_REGISTERED;
    event.h.sbi.message = &message;
    message.h.service.name = "nudm-sdm";
    message.h.method = OGS_SBI_HTTP_METHOD_DELETE;
    message.h.resource.component[1] = OGS_SBI_RESOURCE_NAME_SDM_SUBSCRIPTIONS;
    message.res_status = OGS_SBI_HTTP_STATUS_NO_CONTENT;
    ogs_fsm_dispatch(&f->ue.sm, &event);

    /* The new Registration must subscribe again. */
    ABTS_TRUE(tc, !UDM_SDM_SUBSCRIBED(&f->ue));
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_security_mode));
    ABTS_INT_EQUAL(tc, 0, f->rejects);
    fixture_final();
}

static void late_ausf_delete_timeout_keeps_registration(
        abts_case *tc, void *data)
{
    fixture_init(0);
    start_security_mode();

    f->confirmation_xact.id = 7;
    f->confirmation_xact.service_name = OpenAPI_service_name_nausf_auth;
    f->confirmation_xact.sbi_object = &f->ue.sbi;
    f->confirmation_xact.sbi_object_type = OGS_SBI_OBJ_UE_TYPE;
    f->confirmation_xact.sbi_object_id = f->ue.id;
    f->confirmation_xact.requester_nf_type = OpenAPI_nf_type_AMF;
    f->confirmation_xact.state = AMF_UE_INITIATED_DE_REGISTERED;
    ogs_list_add(&f->ue.sbi.xact_list, &f->confirmation_xact);
    f->ue.confirmation_for_5g_aka.delete_xact_id = 7;

    /* The AUSF DELETE of a previous deregistration times out. */
    simulate_discovery_failure(&f->confirmation_xact);

    ABTS_INT_EQUAL(tc, 0, f->rejects);
    ABTS_INT_EQUAL(tc, OGS_INVALID_POOL_ID,
            f->ue.confirmation_for_5g_aka.delete_xact_id);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, gmm_state_security_mode));
    fixture_final();
}

static void late_release_keeps_reestablished_session(
        abts_case *tc, void *data)
{
    fixture_init(1);

    /* Release cleared the reference when it was sent. The fixture's
     * reference stands for a new SM context with the same PSI. */
    f->xact[0].state = AMF_UE_INITIATED_DE_REGISTERED;
    release_response(0);

    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&f->ue.sess_list));
    ABTS_TRUE(tc, SESSION_CONTEXT_IN_SMF(&f->sess[0]));
    fixture_final();
}

static void session_release_continues_ue_deregistration(
        abts_case *tc, void *data)
{
    fixture_init(1);
    f->ue.data_change_subscription.resource_uri =
        ogs_strdup("http://127.0.0.1/nudm-sdm/v2/test/sdm-subscriptions/1");
    f->ue.data_change_subscription.id = ogs_strdup("1");

    /* The UE deregistered while its PDU session release was pending. */
    OGS_FSM_TRAN(&f->ue.sm, gmm_state_de_registered);
    f->xact[0].state = AMF_RELEASE_SM_CONTEXT_NO_STATE;
    release_response(0);

    /* The cleanup must carry the state of the deregistration, by which
     * a response that arrives after a new Registration is ignored. */
    ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
    ABTS_INT_EQUAL(tc, 1, f->sdm_requests);
    ABTS_INT_EQUAL(tc, AMF_UE_INITIATED_DE_REGISTERED, f->sdm_state);

    UDM_SDM_CLEAR(&f->ue);
    fixture_final();
}

abts_suite *test_amf_registration(abts_suite *suite)
{
    int sessions[] = { 1, 2 };
    int report_status[] = { OGS_SBI_HTTP_STATUS_OK, OGS_SBI_HTTP_STATUS_NOT_FOUND, 0 };
    int i;
    suite = ADD_SUITE(suite)
    abts_run_test(suite, initial_vector_not_found_rejects_registration, NULL);
    abts_run_test(suite, local_sbi_failures_return_to_caller, NULL);
    abts_run_test(suite, partial_release_does_not_resume_registration, NULL);
    abts_run_test(suite, aka_allocates_native_ngksi, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(report_status); i++)
        abts_run_test(suite, retry_after_failure_confirmation, &report_status[i]);
    abts_run_test(suite, ausf_transport_failure_rejects_with_gateway_timeout, NULL);
    abts_run_test(suite, local_ausf_failure_rejects_before_restore, NULL);
    abts_run_test(suite, namf_transfer_update_ignores_auth_tag, NULL);
    abts_run_test(suite, not_transferred_response_releases_ran, NULL);
    abts_run_test(suite, exhausted_challenge_reports_failure, NULL);
    abts_run_test(suite, late_sdm_delete_in_security_mode, NULL);
    abts_run_test(suite, late_ausf_delete_timeout_keeps_registration, NULL);
    abts_run_test(suite, late_release_keeps_reestablished_session, NULL);
    abts_run_test(suite, session_release_continues_ue_deregistration, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(sessions); i++) {
        abts_run_test(suite, mismatched_registration_failure_restores_context,
                &sessions[i]);
        abts_run_test(suite, service_checks_received_ngksi, &sessions[i]);
        abts_run_test(suite, deregistration_checks_current_message, &sessions[i]);
        abts_run_test(suite, registration_checks_ngksi, &sessions[i]);
        abts_run_test(suite, failures_preserve_sessions, &sessions[i]);
        abts_run_test(suite, unverified_nas_is_discarded, &sessions[i]);
        abts_run_test(suite, eir_and_last_release, &sessions[i]);
        abts_run_test(suite, eir_policy_completes_registration, &sessions[i]);
        abts_run_test(suite, cancelled_release_does_not_resume, &sessions[i]);
        abts_run_test(suite, other_procedures_keep_sessions, &sessions[i]);
        abts_run_test(suite, eir_rejection_releases_sessions, &sessions[i]);
        abts_run_test(suite, cancel_removes_only_registration_transactions, &sessions[i]);
        abts_run_test(suite, release_timeout_cancels_registration, &sessions[i]);
        abts_run_test(suite, restarted_registration_retains_deferred_release, &sessions[i]);
        abts_run_test(suite, pending_activation_allows_registration, &sessions[i]);
        abts_run_test(suite, late_release_does_not_restart_authentication, &sessions[i]);
    }
    return suite;
}
