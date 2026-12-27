/*
 * Copyright (C) 2026 by Open5GS contributors
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* Exercise the production EMM FSM without Diameter, GTP or S1 peers.
 * Only context lookup and outbound messages are substituted. Attach handling,
 * RES validation, security encoding, mementos and bearer state checks are real.
 * Include the FSM with private names so the normal libmme remains untouched. */
#include "mme/mme-event.h"
#include "mme/mme-timer.h"
#include "mme/s1ap-handler.h"
#include "mme/mme-gn-handler.h"
#include "mme/mme-fd-path.h"
#include "mme/mme-s6a-handler.h"
#include "mme/mme-s13-handler.h"
#include "mme/emm-handler.h"
#include "mme/emm-build.h"
#include "mme/esm-handler.h"
#include "mme/nas-path.h"
#include "mme/nas-security.h"
#include "mme/s1ap-path.h"
#include "mme/sgsap-types.h"
#include "mme/sgsap-path.h"
#include "mme/mme-gtp-path.h"
#include "mme/mme-path.h"
#include "mme/mme-sm.h"
#include "core/abts.h"

static struct {
    mme_ue_t ue;
    enb_ue_t enb;
    mme_sess_t sess[2];
    mme_bearer_t bearer[2];
    sgw_ue_t sgw;
    mme_csmap_t csmap;
    mme_vlr_t vlr;
    ogs_timer_mgr_t *timers;
    int air, deletes, continuation, eir, smc, rejects, delete_action, releases;
    int xacts;
    int pages, modifies;
    int setups, tau_accepts, csfb, sgs_detaches, detach_accepts;
    int detach_requests, pdn_requests;
    int confirms;
    uint8_t air_tsc, air_ksi;
    uint8_t reject_cause, reject_pti;
    uint32_t m_tmsi;
} *f;

static mme_ue_t *attach_ue(ogs_pool_id_t id)
{ return id == f->ue.id ? &f->ue : NULL; }
static mme_ue_t *attach_ue_by_imsi(const uint8_t *imsi, int imsi_len)
{ return &f->ue; }
/* The real one is covered by mme-imsi-test.c. */
static void attach_confirm_imsi(mme_ue_t *ue)
{ f->confirms++; }
static enb_ue_t *attach_enb(ogs_pool_id_t id)
{ return id == f->enb.id ? &f->enb : NULL; }
static void attach_air(enb_ue_t *enb, mme_ue_t *ue,
        ogs_nas_authentication_failure_parameter_t *auts)
{
    /* Model only the local effects of the outbound AIR boundary. */
    f->air_tsc = ue->nas_eps.mme.tsc;
    f->air_ksi = ue->nas_eps.mme.ksi;
    CLEAR_SECURITY_CONTEXT(ue);
    ue->xres_len = 0;
    f->air++;
}
static void attach_delete(enb_ue_t *enb, mme_ue_t *ue, int action)
{
    f->deletes++;
    f->delete_action = action;
    /* Sending Delete Session creates transactions, not a bearer transition. */
    f->xacts += mme_sess_count(ue);
}
static void attach_ulr(enb_ue_t *enb, mme_ue_t *ue, uint32_t flags)
{ f->continuation++; }
static void attach_eir(enb_ue_t *enb, mme_ue_t *ue)
{ f->eir++; }
static mme_sess_t *attach_sess(ogs_pool_id_t id)
{
    mme_sess_t *sess;
    ogs_list_for_each(&f->ue.sess_list, sess)
        if (sess->id == id) return sess;
    return NULL;
}
static sgw_ue_t *attach_sgw(ogs_pool_id_t id)
{ return &f->sgw; }
static mme_bearer_t *attach_bearer(ogs_pool_id_t id)
{
    int i;
    for (i = 0; i < 2; i++)
        if (f->bearer[i].id == id) return &f->bearer[i];
    return NULL;
}
static int attach_paging(mme_ue_t *ue, S1AP_CNDomain_t domain)
{ f->pages++; return OGS_OK; }
static int attach_modify_bearer(mme_bearer_t *bearer, ogs_gtp_xact_t *xact)
{ f->modifies++; return OGS_OK; }
static int attach_commit(ogs_gtp_xact_t *xact)
{
    if (f->xacts)
        f->xacts--;
    return OGS_OK;
}
static int attach_xact_count(mme_ue_t *ue, uint8_t originator)
{ return f->xacts; }
static void attach_remove(mme_sess_t *sess)
{ ogs_list_remove(&f->ue.sess_list, sess); }
static void attach_guti(mme_ue_t *ue)
{ ue->next.m_tmsi = &f->m_tmsi; }
static int attach_command(mme_ue_t *ue)
{
    ogs_pkbuf_t *pkbuf = emm_build_security_mode_command(ue);
    if (!pkbuf) return OGS_ERROR;
    pkbuf = nas_eps_security_protect(ue,
        OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_NEW_SECURITY_CONTEXT,
        pkbuf);
    if (!pkbuf) return OGS_ERROR;
    ogs_pkbuf_free(pkbuf);
    ogs_timer_start(ue->t3460.timer, ogs_time_from_sec(1));
    f->smc++;
    return OGS_OK;
}
static int attach_auth_request(mme_ue_t *ue)
{ return OGS_OK; }
static int attach_auth_reject(mme_ue_t *ue)
{ f->rejects++; return OGS_OK; }
static int attach_reject(enb_ue_t *enb, mme_ue_t *ue,
        uint8_t emm_cause, uint8_t esm_cause)
{ f->rejects++; f->reject_cause = emm_cause; return OGS_OK; }
static int attach_service_reject(enb_ue_t *enb, mme_ue_t *ue, uint8_t cause)
{ f->rejects++; f->reject_cause = cause; return OGS_OK; }
static int attach_modification_reject(mme_ue_t *ue, uint8_t pti,
        ogs_nas_esm_cause_t cause)
{
    f->rejects++;
    f->reject_pti = pti;
    f->reject_cause = cause;
    return OGS_OK;
}
static int attach_setup(mme_ue_t *ue)
{ f->setups++; return OGS_OK; }
static int attach_tau_send(mme_ue_t *ue, S1AP_ProcedureCode_t code)
{ f->tau_accepts++; return OGS_OK; }
static int attach_csfb(mme_ue_t *ue)
{ f->csfb++; return OGS_OK; }
static int attach_sgs_detach(mme_ue_t *ue)
{ f->sgs_detaches++; return OGS_OK; }
static int attach_detach_accept(mme_ue_t *ue)
{ f->detach_accepts++; return OGS_OK; }
static int attach_send_detach_request(mme_ue_t *ue)
{ f->detach_requests++; return OGS_OK; }
static int attach_pdn_request(mme_ue_t *ue,
        ogs_nas_esm_message_container_t *container)
{ f->pdn_requests++; return OGS_OK; }
static void attach_release_connection(
        enb_ue_t *enb, S1AP_Cause_PR group, long cause)
{ f->releases++; }
void attach_continue(enb_ue_t *, mme_ue_t *);
void attach_tau_accept(enb_ue_t *, mme_ue_t *);
void attach_delete_or_detach(enb_ue_t *, mme_ue_t *);
void attach_sgs_detach_ack(mme_ue_t *);

#define emm_state_initial attach_state_initial
#define emm_state_final attach_state_final
#define emm_state_de_registered attach_state_de_registered
#define emm_state_registered attach_state_registered
#define emm_state_authentication attach_state_authentication
#define emm_state_security_mode attach_state_security_mode
#define emm_state_initial_context_setup attach_state_initial_context_setup
#define emm_state_ue_context_will_remove attach_state_ue_context_will_remove
#define emm_state_exception attach_state_exception
#define mme_ue_find_by_id attach_ue
#define mme_ue_find_by_imsi attach_ue_by_imsi
#define mme_ue_confirm_imsi attach_confirm_imsi
#define enb_ue_find_by_id attach_enb
#define mme_s6a_send_air attach_air
#define mme_s6a_send_ulr attach_ulr
#define mme_s13_start_check attach_eir
#define mme_gtp_send_delete_all_sessions attach_delete
#define mme_enter_idle_and_send_release_command attach_release_connection
#define mme_ue_xact_count attach_xact_count
#define mme_send_delete_session_or_update_location_request attach_continue
#define mme_send_tau_accept_and_check_release attach_tau_accept
#define mme_ue_new_guti attach_guti
#define nas_eps_send_security_mode_command attach_command
#define nas_eps_send_authentication_request attach_auth_request
#define nas_eps_send_authentication_reject attach_auth_reject
#define nas_eps_send_attach_reject attach_reject
#define nas_eps_send_service_reject attach_service_reject
#define nas_eps_send_tau_reject attach_service_reject
#define nas_eps_send_tau_accept attach_tau_send
#define s1ap_send_initial_context_setup_request attach_setup
#define sgsap_send_mo_csfb_indication attach_csfb
#define sgsap_send_detach_indication attach_sgs_detach
#define nas_eps_send_detach_accept attach_detach_accept
#define sgw_ue_find_by_id attach_sgw
#define mme_send_delete_session_or_detach attach_delete_or_detach

/* Use the real receive handlers, including rejection and timer cleanup. */
#define emm_check_ksi attach_check_ksi
#define emm_handle_attach_request attach_request
#define emm_handle_attach_complete attach_complete
#define emm_handle_authentication_response attach_auth_response
#define emm_handle_identity_response attach_identity_response
#define emm_handle_detach_request attach_detach_request
#define emm_handle_service_request attach_service_request
#define emm_handle_tau_request attach_tau_request
#define emm_handle_extended_service_request attach_extended_service_request
#define emm_handle_security_mode_complete attach_security_complete
#define emm_tau_request_ue_comes_from_gb_or_iu attach_tau_from_sgsn
#undef EMM_HANDLER_H
#include "mme/emm-handler.h"
#include "../../src/mme/emm-handler.c"

void emm_state_initial(ogs_fsm_t *, mme_event_t *);
void emm_state_final(ogs_fsm_t *, mme_event_t *);
void emm_state_de_registered(ogs_fsm_t *, mme_event_t *);
void emm_state_registered(ogs_fsm_t *, mme_event_t *);
void emm_state_authentication(ogs_fsm_t *, mme_event_t *);
void emm_state_security_mode(ogs_fsm_t *, mme_event_t *);
void emm_state_initial_context_setup(ogs_fsm_t *, mme_event_t *);
void emm_state_ue_context_will_remove(ogs_fsm_t *, mme_event_t *);
void emm_state_exception(ogs_fsm_t *, mme_event_t *);
#include "../../src/mme/emm-sm.c"

/* Run the real EIR/ULR choice and asynchronous Delete Session Response path. */
#define mme_bearer_find_by_id attach_bearer
#define s1ap_send_paging attach_paging
#define nas_eps_send_modify_bearer_context_request attach_modify_bearer
#define mme_send_delete_session_or_mme_ue_context_release attach_delete_or_release
#define mme_send_after_paging attach_after_paging
#define mme_send_delete_session_or_tau_accept attach_delete_or_tau
#define mme_send_detach_accept_on_sgs_ack attach_sgs_detach_ack
#include "../../src/mme/mme-path.c"

/* Run the real Cancel Location handler with the same lookups and stubs. */
#define nas_eps_send_detach_request attach_send_detach_request
#define mme_s6a_handle_aia attach_aia
#define mme_s6a_handle_ula attach_ula
#define mme_s6a_handle_pua attach_pua
#define mme_s6a_handle_idr attach_idr
#define mme_s6a_handle_clr attach_clr
#undef MME_S6A_HANDLER_H
#include "mme/mme-s6a-handler.h"
#include "../../src/mme/mme-s6a-handler.c"
#undef nas_eps_send_detach_request

#define mme_sess_find_by_id attach_sess
#define sgw_ue_find_by_id attach_sgw
#define ogs_gtp_xact_commit attach_commit
#define mme_sess_remove attach_remove
#define mme_s11_handle_echo_request attach_echo_request
#define mme_s11_handle_echo_response attach_echo_response
#define mme_s11_handle_create_session_response attach_create_session_response
#define mme_s11_handle_modify_bearer_response attach_modify_bearer_response
#define mme_s11_handle_delete_session_response attach_delete_session_response
#define mme_s11_handle_create_bearer_request attach_create_bearer_request
#define mme_s11_handle_update_bearer_request attach_update_bearer_request
#define mme_s11_handle_delete_bearer_request attach_delete_bearer_request
#define mme_s11_handle_release_access_bearers_response attach_release_response
#define mme_s11_handle_downlink_data_notification attach_notification
#define mme_s11_handle_create_indirect_data_forwarding_tunnel_response attach_create_tunnel_response
#define mme_s11_handle_delete_indirect_data_forwarding_tunnel_response attach_delete_tunnel_response
#define mme_s11_handle_bearer_resource_failure_indication attach_bearer_failure
#define nas_eps_send_emm_to_esm attach_pdn_request
#define nas_eps_send_bearer_resource_modification_reject \
    attach_modification_reject
#include "../../src/mme/mme-s11-handler.c"
#undef nas_eps_send_emm_to_esm

/* Keep the EIR completion/reject decisions real, including retained-session
 * cleanup. The outbound ECR is still intercepted at the FSM boundary. */
#define mme_s13_check_wanted attach_check_wanted
#define mme_s13_imeisv_is_usable attach_imeisv_is_usable
#undef mme_s13_start_check
#define mme_s13_start_check attach_real_start_check
#define mme_s13_eca_is_current attach_eca_is_current
#define mme_s13_missing_pei_cause attach_missing_pei_cause
#define mme_s13_failure_cause attach_eir_failure_cause
#define mme_s13_equipment_status_cause attach_equipment_status_cause
#define mme_s13_message_cause attach_eir_message_cause
#define mme_s13_handle_eca attach_handle_eca
#define mme_s13_complete_check attach_complete_check
#define mme_s13_reject_ue attach_reject_ue
#undef MME_S13_HANDLER_H
#include "mme/mme-s13-handler.h"
#include "../../src/mme/mme-s13-handler.c"

/* Invoke the real GTP timeout callback without waiting for a peer. Keep its
 * public send functions private; only the S1 release send boundary is replaced. */
static int attach_release(enb_ue_t *enb, S1AP_Cause_PR group, long cause,
        uint8_t action, ogs_time_t duration)
{
    f->releases++;
    enb->ue_ctx_rel_action = action;
    return OGS_OK;
}
#undef mme_gtp_send_delete_all_sessions
#undef mme_enter_idle_and_send_release_command
#define mme_gtp_open attach_gtp_open
#define mme_gtp_close attach_gtp_close
#define mme_gtp_send_create_session_request attach_gtp_create_session
#define mme_gtp_send_modify_bearer_request attach_gtp_modify_bearer
#define mme_gtp_send_delete_session_request attach_gtp_delete_session
#define mme_gtp_send_delete_all_sessions attach_gtp_delete_all
#define mme_gtp_send_create_bearer_response attach_gtp_create_bearer
#define mme_gtp_send_update_bearer_response attach_gtp_update_bearer
#define mme_gtp_send_delete_bearer_response attach_gtp_delete_bearer
#define mme_gtp_send_release_access_bearers_request attach_gtp_release_access
#define mme_enter_idle_and_send_release_command attach_send_release
#define mme_cleanup_lost_s1_connection attach_cleanup_lost
#define mme_gtp_send_release_all_ue_in_enb attach_gtp_release_all
#define mme_gtp_send_downlink_data_notification_ack attach_gtp_notification_ack
#define mme_gtp_send_create_indirect_data_forwarding_tunnel_request attach_gtp_create_tunnel
#define mme_gtp_send_delete_indirect_data_forwarding_tunnel_request attach_gtp_delete_tunnel
#define mme_gtp_send_bearer_resource_command attach_gtp_bearer_resource
#define mme_gtp1_send_sgsn_context_request attach_gtp1_context_request
#define mme_gtp1_send_sgsn_context_response attach_gtp1_context_response
#define mme_gtp1_send_sgsn_context_ack attach_gtp1_context_ack
#define mme_gtp1_send_ran_information_relay attach_gtp1_information_relay
#undef MME_S11_PATH_H
#include "mme/mme-gtp-path.h"
#define s1ap_send_ue_context_release_command attach_release
#define timeout attach_gtp_timeout
#include "../../src/mme/mme-gtp-path.c"
#undef timeout
#undef s1ap_send_ue_context_release_command
#undef mme_gtp_open
#undef mme_gtp_close
#undef mme_gtp_send_create_session_request
#undef mme_gtp_send_modify_bearer_request
#undef mme_gtp_send_delete_session_request
#undef mme_gtp_send_delete_all_sessions
#define mme_gtp_send_delete_all_sessions attach_delete
#undef mme_gtp_send_create_bearer_response
#undef mme_gtp_send_update_bearer_response
#undef mme_gtp_send_delete_bearer_response
#undef mme_gtp_send_release_access_bearers_request
#undef mme_enter_idle_and_send_release_command
#undef mme_cleanup_lost_s1_connection
#undef mme_gtp_send_release_all_ue_in_enb
#undef mme_gtp_send_downlink_data_notification_ack
#undef mme_gtp_send_create_indirect_data_forwarding_tunnel_request
#undef mme_gtp_send_delete_indirect_data_forwarding_tunnel_request
#undef mme_gtp_send_bearer_resource_command
#undef mme_gtp1_send_sgsn_context_request
#undef mme_gtp1_send_sgsn_context_response
#undef mme_gtp1_send_sgsn_context_ack
#undef mme_gtp1_send_ran_information_relay

static void timer_unused(void *data) { }

static void fixture_init(bool sessions)
{
    int i;
    f = ogs_calloc(1, sizeof(*f));
    ogs_assert(f);
    f->ue.id = 1;
    f->enb.id = f->ue.enb_ue_id = 2;
    f->enb.mme_ue_id = f->ue.id;
    f->enb.ue_ctx_rel_action = S1AP_UE_CTX_REL_INVALID_ACTION;
    f->ue.imsi_len = 8;
    ogs_cpystrn(f->ue.imsi_bcd, "001010123456789", sizeof(f->ue.imsi_bcd));
    f->ue.nas_eps.ue.ksi = f->ue.nas_eps.mme.ksi = 2;
    f->ue.nas_eps.ue.tsc = f->ue.nas_eps.mme.tsc = 1;
    f->ue.security_context_available = 1;
    f->ue.selected_int_algorithm = OGS_NAS_SECURITY_ALGORITHMS_128_EIA2;
    f->ue.selected_enc_algorithm = OGS_NAS_SECURITY_ALGORITHMS_128_EEA2;
    f->ue.ue_network_capability.eia = f->ue.ue_network_capability.eea = 0x20;
    f->ue.ul_count.i32 = 41;
    f->ue.ul_count_accepted = true;
    f->ue.dl_count = 37;
    f->ue.xres_len = 8;
    memset(f->ue.xres, 0x33, f->ue.xres_len);
    memset(f->ue.kasme, 0x11, sizeof(f->ue.kasme));
    memset(f->ue.knas_int, 0x22, sizeof(f->ue.knas_int));
    f->timers = ogs_timer_mgr_create(9);
#define TIMER(name) f->ue.name.timer = ogs_timer_add(f->timers, timer_unused, NULL)
    TIMER(t3413); TIMER(t3422); TIMER(t3450); TIMER(t3460);
    TIMER(t3470); TIMER(t_mobile_reachable); TIMER(t_implicit_detach);
#undef TIMER
    for (i = 0; i < 2; i++) {
        f->sess[i].id = 3 + i;
        f->sess[i].mme_ue_id = f->ue.id;
        f->bearer[i].t3489.timer =
            ogs_timer_add(f->timers, timer_unused, NULL);
        OGS_FSM_TRAN(&f->bearer[i].sm, esm_state_active);
        if (sessions) {
            ogs_list_add(&f->ue.sess_list, &f->sess[i]);
            ogs_list_add(&f->sess[i].bearer_list, &f->bearer[i]);
        }
    }
    f->ue.ebi_bitmap = sessions ? 3 : 0;
    OGS_FSM_TRAN(&f->ue.sm, emm_state_registered);
}

static void fixture_final(void)
{
    int i;
    OGS_NAS_CLEAR_DATA(&f->ue.pdn_connectivity_request);
    OGS_ASN_CLEAR_DATA(&f->ue.ueRadioCapability);
#define TIMER(name) ogs_timer_delete(f->ue.name.timer)
    TIMER(t3413); TIMER(t3422); TIMER(t3450); TIMER(t3460);
    TIMER(t3470); TIMER(t_mobile_reachable); TIMER(t_implicit_detach);
#undef TIMER
    for (i = 0; i < 2; i++)
        ogs_timer_delete(f->bearer[i].t3489.timer);
    ogs_timer_mgr_destroy(f->timers);
    ogs_free(f);
    f = NULL;
}

/* The short Service Request has no EMM message type octet. */
#define SHORT_SERVICE_REQUEST 0
static void dispatch_ksi(uint8_t type, uint8_t security_type, bool invalid_mac,
        uint8_t tsc, uint8_t ksi)
{
    mme_event_t event = {0};
    ogs_nas_eps_message_t message = {0};
    ogs_nas_security_header_type_t header = {0};
    uint8_t esm[] = {0x02, 0x01, OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST};
    ogs_pkbuf_t *pkbuf = ogs_pkbuf_alloc(NULL, sizeof(esm));
    ogs_pkbuf_put_data(pkbuf, esm, sizeof(esm));
    event.id = MME_EVENT_EMM_MESSAGE;
    event.mme_ue_id = f->ue.id;
    event.enb_ue_id = f->enb.id;
    event.nas_message = &message;
    event.pkbuf = pkbuf;
    event.s1ap_code = S1AP_ProcedureCode_id_initialUEMessage;
    header.integrity_protected = security_type;
    header.ciphered = security_type;
    event.nas_type = header.type;
    message.emm.h.message_type = type;
    if (type == OGS_NAS_EPS_ATTACH_REQUEST) {
        message.emm.attach_request.eps_attach_type.value =
            OGS_NAS_ATTACH_TYPE_EPS_ATTACH;
        message.emm.attach_request.eps_attach_type.tsc = tsc;
        message.emm.attach_request.eps_attach_type.nas_key_set_identifier = ksi;
        message.emm.attach_request.eps_mobile_identity.guti.type =
            OGS_NAS_EPS_MOBILE_IDENTITY_GUTI;
        message.emm.attach_request.ue_network_capability.eia = 0x20;
        message.emm.attach_request.ue_network_capability.eea = 0x20;
        message.emm.attach_request.esm_message_container.length = sizeof(esm);
        message.emm.attach_request.esm_message_container.buffer = esm;
    } else if (type == OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST) {
        message.emm.tracking_area_update_request.eps_update_type.tsc = tsc;
        message.emm.tracking_area_update_request.eps_update_type
            .nas_key_set_identifier = ksi;
        message.emm.tracking_area_update_request.eps_update_type.active_flag = 1;
        message.emm.tracking_area_update_request.old_guti.guti.type =
            OGS_NAS_EPS_MOBILE_IDENTITY_GUTI;
    } else if (type == SHORT_SERVICE_REQUEST) {
        message.emm.h.security_header_type =
            OGS_NAS_SECURITY_HEADER_FOR_SERVICE_REQUEST_MESSAGE;
        message.emm.service_request.ksi_and_sequence_number.ksi = ksi;
    } else if (type == OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST) {
        message.emm.extended_service_request.service_type.tsc = tsc;
        message.emm.extended_service_request.service_type
            .nas_key_set_identifier = ksi;
        message.emm.extended_service_request.service_type.value =
            OGS_NAS_SERVICE_TYPE_CS_FALLBACK_FROM_UE;
        message.emm.extended_service_request.m_tmsi.tmsi.type =
            OGS_NAS_MOBILE_IDENTITY_TMSI;
    } else if (type == OGS_NAS_EPS_AUTHENTICATION_RESPONSE) {
        message.emm.authentication_response.authentication_response_parameter
            .length = 8;
        memset(message.emm.authentication_response.authentication_response_parameter
            .res, invalid_mac ? 0xff : 0x33, 8);
    } else if (type == OGS_NAS_EPS_AUTHENTICATION_FAILURE) {
        message.emm.authentication_failure.emm_cause = OGS_NAS_EMM_CAUSE_MAC_FAILURE;
    } else if (type == OGS_NAS_EPS_DETACH_REQUEST) {
        message.emm.detach_request_from_ue.detach_type.value =
            OGS_NAS_DETACH_TYPE_FROM_UE_EPS_DETACH;
        message.emm.detach_request_from_ue.detach_type.tsc = tsc;
        message.emm.detach_request_from_ue.detach_type.nas_key_set_identifier = ksi;
        message.emm.detach_request_from_ue.detach_type.switch_off = 1;
    }
    f->ue.mac_failed = invalid_mac;
    ogs_fsm_dispatch(&f->ue.sm, &event);
    ogs_pkbuf_free(pkbuf);
}

static void dispatch(uint8_t type, uint8_t security_type, bool invalid_mac)
{
    dispatch_ksi(type, security_type, invalid_mac, 1, security_type ? 2 : 7);
}

static uint8_t receive_aia(void)
{
    ogs_diam_s6a_message_t message = {0};
    ogs_diam_e_utran_vector_t *vector = &message.aia_message.e_utran_vector;
    message.result_code = ER_DIAMETER_SUCCESS;
    vector->xres_len = 8;
    memset(vector->xres, 0x33, vector->xres_len);
    memset(vector->kasme, 0x44, sizeof(vector->kasme));
    memset(vector->rand, 0x55, sizeof(vector->rand));
    memset(vector->autn, 0x66, sizeof(vector->autn));
    return mme_s6a_handle_aia(&f->ue, &message);
}

static void authenticate(void)
{
    ogs_assert(receive_aia() == OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED);
    dispatch(OGS_NAS_EPS_AUTHENTICATION_RESPONSE, 0, false);
}

static void assert_sessions(abts_case *tc)
{
    int i;
    ABTS_INT_EQUAL(tc, 0, f->deletes);
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&f->ue.sess_list));
    ABTS_INT_EQUAL(tc, 3, f->ue.ebi_bitmap);
    for (i = 0; i < 2; i++)
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->bearer[i].sm, esm_state_active));
    ABTS_INT_EQUAL(tc, 0, f->continuation);
}

static void attach_starts_authentication(abts_case *tc, void *data)
{
    int invalid_mac;
    for (invalid_mac = 0; invalid_mac < 2; invalid_mac++) {
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, invalid_mac ? 1 : 0, invalid_mac);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_authentication));
        ABTS_INT_EQUAL(tc, 1, f->air);
        assert_sessions(tc);
        fixture_final();
    }
}

static void repeated_attach(abts_case *tc, void *data)
{
    int security_mode;
    for (security_mode = 0; security_mode < 2; security_mode++) {
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
        if (security_mode) authenticate();
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_authentication));
        ABTS_INT_EQUAL(tc, 2, f->air);
        assert_sessions(tc);
        fixture_final();
    }
}

/* Bad RES, Authentication Failure, AKA timeout, SMC Reject, SMC timeout,
 * first-attach failure, and an old RES received before the fresh AIA. */
static void attach_failure(abts_case *tc, void *data)
{
    int failure = OGS_POINTER_TO_UINT(data);
    fixture_init(failure != 5);
    if (failure == 5)
        OGS_FSM_TRAN(&f->ue.sm, emm_state_de_registered);
    dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
    if (failure == 3 || failure == 4) authenticate();
    if (failure == 0 || failure == 5 || failure == 6) {
        if (failure != 6) {
            memset(f->ue.xres, 0x33, 8);
            f->ue.xres_len = 8;
        }
        dispatch(OGS_NAS_EPS_AUTHENTICATION_RESPONSE, 0, failure != 6);
    } else if (failure == 1) {
        dispatch(OGS_NAS_EPS_AUTHENTICATION_FAILURE, 0, false);
    } else if (failure == 3) {
        dispatch(OGS_NAS_EPS_SECURITY_MODE_REJECT, 1, false);
    } else {
        mme_event_t event = {0};
        event.id = MME_EVENT_EMM_TIMER;
        event.mme_ue_id = f->ue.id;
        event.timer_id = MME_TIMER_T3460;
        f->ue.t3460.retry_count = mme_timer_cfg(MME_TIMER_T3460)->max_count;
        ogs_fsm_dispatch(&f->ue.sm, &event);
    }
    ABTS_INT_EQUAL(tc, failure == 3 ? 0 : 1, f->rejects);
    if (failure == 5) {
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_exception));
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
        fixture_final();
        return;
    }
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_registered));
    assert_sessions(tc);
    ABTS_TRUE(tc, SECURITY_CONTEXT_IS_VALID(&f->ue));
    ABTS_INT_EQUAL(tc, 2, f->ue.nas_eps.ue.ksi);
    ABTS_INT_EQUAL(tc, 2, f->ue.nas_eps.mme.ksi);
    ABTS_INT_EQUAL(tc, 1, f->ue.nas_eps.ue.tsc);
    ABTS_INT_EQUAL(tc, 1, f->ue.nas_eps.mme.tsc);
    ABTS_INT_EQUAL(tc, 41, f->ue.ul_count.i32);
    ABTS_INT_EQUAL(tc, 37, f->ue.dl_count);
    ABTS_INT_EQUAL(tc, 0x11, f->ue.kasme[0]);
    ABTS_INT_EQUAL(tc, 0x22, f->ue.knas_int[0]);
    fixture_final();
}

static void invalid_security_complete(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    int invalid_mac;
    for (invalid_mac = 0; invalid_mac < 2; invalid_mac++) {
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
        authenticate();
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, invalid_mac ? 1 : 0,
                invalid_mac);
        ogs_log_set_domain_level(__emm_log_domain, level);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_security_mode));
        ABTS_TRUE(tc, f->ue.t3460.timer->running);
        assert_sessions(tc);
        fixture_final();
    }
}

static void authenticated_session_delete(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    int sessions;
    for (sessions = 0; sessions < 2; sessions++) {
        fixture_init(sessions);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
        authenticate();
        ABTS_INT_EQUAL(tc, 0, f->deletes);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        /* AKA alone must not replace the old UE context. */
        ABTS_INT_EQUAL(tc, 0, f->confirms);
        dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
        ABTS_INT_EQUAL(tc, 1, f->confirms);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_initial_context_setup));
        ABTS_INT_EQUAL(tc, sessions, f->deletes);
        if (sessions)
            ABTS_INT_EQUAL(tc, OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST,
                    f->delete_action);
        ABTS_INT_EQUAL(tc, !sessions, f->continuation);
        if (sessions) {
            /* Pending deletion must not allow another Attach to restart AKA. */
            if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
            dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
            ogs_log_set_domain_level(__emm_log_domain, level);
            ABTS_INT_EQUAL(tc, 1, f->air);
            ABTS_INT_EQUAL(tc, 1, f->deletes);
            ABTS_INT_EQUAL(tc, 0, f->continuation);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_initial_context_setup));
        }
        fixture_final();
    }
}

static void invalid_imeisv_clears_previous(abts_case *tc, void *data)
{
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    ogs_log_level_e nas_level = ogs_log_get_domain_level(__ogs_nas_domain);
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_nas_eps_security_mode_complete_t complete;
    ogs_nas_mobile_identity_imeisv_t *imeisv = &complete.imeisv.imeisv;

    fixture_init(false);
    memset(&complete, 0, sizeof(complete));
    complete.presencemask = OGS_NAS_EPS_SECURITY_MODE_COMPLETE_IMEISV_PRESENT;
    complete.imeisv.length = sizeof(*imeisv);
    imeisv->type = OGS_NAS_MOBILE_IDENTITY_IMEISV;
    imeisv->digit1 = 1;
    imeisv->digit17 = 0xf;
    ABTS_INT_EQUAL(tc, OGS_OK,
            attach_security_complete(&f->enb, &f->ue, &complete));
    ABTS_STR_EQUAL(tc, "1000000000000000", f->ue.imeisv_bcd);
    ABTS_INT_EQUAL(tc, OGS_MAX_IMEISV_LEN, f->ue.imeisv_len);

    /* The procedure goes on, but without the IMEISV stored above */
    imeisv->digit1 = 0xa;
    /* Suppress only the errors deliberately triggered by this test. The NAS
     * library reports the invalid digit, and ogs_log_hexdump() prints in the
     * core domain. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG) {
        ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        ogs_log_set_domain_level(__ogs_nas_domain, OGS_LOG_FATAL);
        ogs_log_set_domain_level(core, OGS_LOG_FATAL);
    }
    ABTS_INT_EQUAL(tc, OGS_OK,
            attach_security_complete(&f->enb, &f->ue, &complete));
    ogs_log_set_domain_level(core, core_level);
    ogs_log_set_domain_level(__ogs_nas_domain, nas_level);
    ogs_log_set_domain_level(__emm_log_domain, level);
    ABTS_STR_EQUAL(tc, "", f->ue.imeisv_bcd);
    ABTS_INT_EQUAL(tc, 0, f->ue.imeisv_len);
    ABTS_INT_EQUAL(tc, 0, f->ue.masked_imeisv_len);
    fixture_final();
}

static void invalid_imsi_is_not_set(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__mme_log_domain);
    char *invalid[] = { "", "00101012345678:", "0010101234567890" };
    size_t i;

    fixture_init(true);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__mme_log_domain, OGS_LOG_FATAL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        ABTS_INT_EQUAL(tc, OGS_ERROR,
                mme_ue_set_imsi(&f->ue, invalid[i]));
        ABTS_STR_EQUAL(tc, "001010123456789", f->ue.imsi_bcd);
        ABTS_INT_EQUAL(tc, 8, f->ue.imsi_len);
        assert_sessions(tc);
    }
    ogs_log_set_domain_level(__mme_log_domain, level);
    fixture_final();
}

static void verified_attach(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    ogs_gtp_xact_t xact = {0};

    fixture_init(true);
    dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 1, false);
    ABTS_INT_EQUAL(tc, 0, f->air);
    ABTS_INT_EQUAL(tc, 1, f->deletes);
    ABTS_INT_EQUAL(tc, OGS_GTP_DELETE_HANDLE_PDN_CONNECTIVITY_REQUEST,
            f->delete_action);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_initial_context_setup));

    /* A Detach Request must not delete the same sessions again (#5331). */
    ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
    dispatch(OGS_NAS_EPS_DETACH_REQUEST, 1, false);
    ogs_log_set_domain_level(__emm_log_domain, level);
    ABTS_INT_EQUAL(tc, 1, f->deletes);
    ABTS_TRUE(tc, !f->ue.detach_session_delete_pending);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_initial_context_setup));

    /* A timeout must not leave the Attach blocked. */
    xact.seq[0].type = OGS_GTP2_DELETE_SESSION_REQUEST_TYPE;
    xact.delete_action = OGS_GTP_DELETE_HANDLE_PDN_CONNECTIVITY_REQUEST;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
    attach_gtp_timeout(&xact, OGS_UINT_TO_POINTER(f->sess[0].id));
    ogs_log_set_domain_level(__emm_log_domain, level);
    ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
    fixture_final();
}

static void unverified_detach_during_attach(abts_case *tc, void *data)
{
    int security_mode, invalid_mac;
    for (security_mode = 0; security_mode < 2; security_mode++) {
        for (invalid_mac = 0; invalid_mac < 2; invalid_mac++) {
            ogs_fsm_handler_t state;
            fixture_init(true);
            dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
            if (security_mode) authenticate();
            state = OGS_FSM_STATE(&f->ue.sm);
            dispatch(OGS_NAS_EPS_DETACH_REQUEST, invalid_mac, invalid_mac);
            ABTS_TRUE(tc, state == OGS_FSM_STATE(&f->ue.sm));
            ABTS_INT_EQUAL(tc, 0, f->rejects);
            ABTS_INT_EQUAL(tc, MME_EPS_TYPE_ATTACH_REQUEST, f->ue.nas_eps.type);
            assert_sessions(tc);
            fixture_final();
        }

        fixture_init(true);
        f->ue.nas_eps.type = MME_EPS_TYPE_ATTACH_REQUEST;
        OGS_FSM_TRAN(&f->ue.sm, (security_mode ?
                    emm_state_security_mode : emm_state_authentication));

        /* A failed MAC is not a plain cancellation on a first Attach. */
        dispatch(OGS_NAS_EPS_DETACH_REQUEST, 1, true);
        ABTS_INT_EQUAL(tc, MME_EPS_TYPE_ATTACH_REQUEST, f->ue.nas_eps.type);
        ABTS_INT_EQUAL(tc, 0, f->rejects);
        assert_sessions(tc);

        /* A new challenge does not undo an established secure exchange. */
        CLEAR_SECURITY_CONTEXT(&f->ue);
        f->ue.integrity_verified = true;
        dispatch(OGS_NAS_EPS_DETACH_REQUEST, 0, false);
        ABTS_INT_EQUAL(tc, MME_EPS_TYPE_ATTACH_REQUEST, f->ue.nas_eps.type);
        ABTS_INT_EQUAL(tc, 0, f->rejects);
        assert_sessions(tc);
        fixture_final();
    }
}

static void delete_response_action(int session, int action)
{
    ogs_gtp_xact_t xact = {0};
    ogs_gtp2_delete_session_response_t response = {0};
    xact.data = OGS_UINT_TO_POINTER(f->sess[session].id);
    xact.enb_ue_id = f->enb.id;
    xact.delete_action = action;
    mme_s11_handle_delete_session_response(&xact, &f->ue, &response);
}

static void delete_response(int session)
{
    delete_response_action(session,
            OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST);
}

/*
 * A verified Attach resumes PDN connectivity on the last Delete Session
 * Response, but not once the eNB has released its S1 connection (#5334).
 */
static void last_delete_resumes_pdn(abts_case *tc, void *data)
{
    int released;

    for (released = 0; released < 2; released++) {
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 1, false);
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm,
                    emm_state_initial_context_setup));

        delete_response_action(1, f->delete_action);
        ABTS_INT_EQUAL(tc, 0, f->pdn_requests);
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
        if (released)
            f->enb.ue_ctx_rel_action = S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE;
        delete_response_action(0, f->delete_action);
        ABTS_INT_EQUAL(tc, 0, mme_sess_count(&f->ue));
        ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
        ABTS_INT_EQUAL(tc, !released, f->pdn_requests);
        fixture_final();
    }
}

/*
 * Subscription withdrawal while Attach deletes its old sessions (#5334).
 * Reuse the Attach requests and keep the flag until the last response,
 * so that no new Attach can delete the same sessions meanwhile. Neither
 * Update Location nor PDN connectivity may resume.
 */
static void withdrawal_during_attach(abts_case *tc, void *data)
{
    ogs_diam_s6a_message_t clr = {0};
    int verified;

    clr.clr_message.cancellation_type =
        OGS_DIAM_S6A_CT_SUBSCRIPTION_WITHDRAWAL;
    for (verified = 0; verified < 2; verified++) {
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, verified, false);
        if (!verified) {
            authenticate();
            dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
        }
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
        ABTS_INT_EQUAL(tc, 1, f->deletes);

        attach_clr(&f->ue, &clr);
        ABTS_INT_EQUAL(tc, 1, f->detach_requests);
        ABTS_INT_EQUAL(tc, 1, f->deletes);
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);

        delete_response_action(0, f->delete_action);
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
        delete_response_action(1, f->delete_action);
        ABTS_INT_EQUAL(tc, 0, mme_sess_count(&f->ue));
        ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        ABTS_INT_EQUAL(tc, 0, f->pdn_requests);
        fixture_final();
    }
}

static void sgs_detach_deletes_sessions_at_once(abts_case *tc, void *data)
{
    fixture_init(true);
    f->ue.current.p_tmsi = 1;
    f->ue.csmap = &f->csmap;
    f->csmap.vlr = &f->vlr;
    OGS_FSM_TRAN(&f->vlr.sm, sgsap_state_connected);
    f->ue.nas_eps.mme.tsc = 0;
    f->ue.nas_eps.mme.ksi = 5;
    f->ue.nas_eps.ue.tsc = 1;
    f->ue.nas_eps.ue.ksi = 7;
    mme_ue_save_memento(&f->ue, &f->ue.memento);
    OGS_FSM_TRAN(&f->ue.sm, emm_state_registered);
    dispatch_ksi(OGS_NAS_EPS_DETACH_REQUEST, 1, false, 0, 5);

    /* The VLR is informed, but the sessions are deleted without waiting
     * for its ACK. A late ACK cannot then start a second deletion while
     * a new Attach is in progress (#5331). */
    ABTS_INT_EQUAL(tc, 1, f->sgs_detaches);
    ABTS_INT_EQUAL(tc, 1, f->deletes);
    ABTS_INT_EQUAL(tc, OGS_GTP_DELETE_SEND_DETACH_ACCEPT, f->delete_action);
    ABTS_TRUE(tc, f->ue.detach_session_delete_pending);
    /* EPS detach due to switch off: Detach Accept does not wait. */
    ABTS_TRUE(tc, !f->ue.sgs_detach_ack_pending);
    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_de_registered));
    fixture_final();
}

static void combined_detach_waits_for_sgs_ack(abts_case *tc, void *data)
{
    enum { ACK_LAST, ACK_FIRST, ACK_AFTER_NEW_ATTACH };
    int order;

    for (order = ACK_LAST; order <= ACK_AFTER_NEW_ATTACH; order++) {
        fixture_init(true);
        f->ue.detach_type = MME_DETACH_TYPE_REQUEST_FROM_UE;
        f->ue.nas_eps.type = MME_EPS_TYPE_DETACH_REQUEST_FROM_UE;
        f->ue.nas_eps.detach.value =
            OGS_NAS_DETACH_TYPE_FROM_UE_COMBINED_EPS_IMSI_DETACH;
        f->ue.nas_eps.detach.switch_off = 0;
        /* EMM sets this after sending the SGs indication. */
        f->ue.sgs_detach_ack_pending =
            MME_DETACH_ACCEPT_WAITS_FOR_SGS_ACK(&f->ue);
        ABTS_TRUE(tc, f->ue.sgs_detach_ack_pending);

        mme_send_delete_session_or_detach(&f->enb, &f->ue);
        ABTS_INT_EQUAL(tc, 1, f->deletes);
        ABTS_TRUE(tc, f->ue.detach_session_delete_pending);

        if (order == ACK_FIRST)
            mme_send_detach_accept_on_sgs_ack(&f->ue);
        delete_response_action(0, OGS_GTP_DELETE_SEND_DETACH_ACCEPT);
        delete_response_action(1, OGS_GTP_DELETE_SEND_DETACH_ACCEPT);
        ABTS_TRUE(tc, !f->ue.detach_session_delete_pending);

        if (order == ACK_FIRST) {
            ABTS_INT_EQUAL(tc, 1, f->detach_accepts);
        } else {
            /* TS 29.118 5.5.2.2: Detach Accept waits for the ACK. */
            ABTS_INT_EQUAL(tc, 0, f->detach_accepts);

            /* A new Attach replaces the Detach. The late ACK must not
             * send Detach Accept on its connection (#5331). */
            if (order == ACK_AFTER_NEW_ATTACH)
                f->ue.nas_eps.type = MME_EPS_TYPE_ATTACH_REQUEST;
            mme_send_detach_accept_on_sgs_ack(&f->ue);
            ABTS_INT_EQUAL(tc, order == ACK_LAST, f->detach_accepts);
        }
        ABTS_TRUE(tc, !f->ue.sgs_detach_ack_pending);
        fixture_final();
    }
}

static void last_delete_continues_attach(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    int eir;
    for (eir = 0; eir < 2; eir++) {
        mme_self()->eir.enabled = eir;
        fixture_init(true);
        dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
        authenticate();
        dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
        ABTS_INT_EQUAL(tc, eir, f->eir);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        if (eir) {
            assert_sessions(tc);

            /* A matching KSI cannot replace integrity during the S13 check. */
            dispatch_ksi(OGS_NAS_EPS_DETACH_REQUEST, 0, false,
                    f->ue.nas_eps.mme.tsc, f->ue.nas_eps.mme.ksi);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm,
                        emm_state_initial_context_setup));
            ABTS_INT_EQUAL(tc, 0, f->rejects);
            assert_sessions(tc);
            mme_s13_complete_check(&f->enb, &f->ue,
                    OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED);
        }
        delete_response(1); /* Responses may arrive in either order. */
        ABTS_INT_EQUAL(tc, 1, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
        delete_response(0);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&f->ue.sess_list));
        ABTS_INT_EQUAL(tc, 1, f->continuation);
        ABTS_INT_EQUAL(tc, eir, f->eir);
        ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        delete_response(0); /* A duplicate response cannot resume twice. */
        ogs_log_set_domain_level(__emm_log_domain, level);
        ABTS_INT_EQUAL(tc, 1, f->continuation);
        fixture_final();
    }
    mme_self()->eir.enabled = false;
    fixture_init(true);
    dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
    authenticate();
    dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
    f->ue.attach_session_delete_pending = false; /* Procedure was cancelled. */
    delete_response(0);
    delete_response(1);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    fixture_final();
    fixture_init(true);
    dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
    authenticate();
    dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
    f->enb.ue_ctx_rel_action = S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE;
    delete_response(0);
    delete_response(1);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    fixture_final();
    mme_self()->eir.enabled = true;
    fixture_init(true);
    dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
    authenticate();
    dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
    assert_sessions(tc);
    mme_s13_complete_check(&f->enb, &f->ue, OGS_NAS_EMM_CAUSE_ILLEGAL_ME);
    ABTS_INT_EQUAL(tc, 1, f->rejects);
    ABTS_INT_EQUAL(tc, 1, f->deletes);
    ABTS_INT_EQUAL(tc, OGS_GTP_DELETE_SEND_RELEASE_WITH_UE_CONTEXT_REMOVE,
            f->delete_action);
    ABTS_INT_EQUAL(tc, 0, f->continuation);
    fixture_final();
    mme_self()->eir.enabled = false;
}

/* Exercise policy decisions after the real authenticated Attach/SMC path.
 * The ECA and missing-PEI handlers are real; Diameter delivery is not simulated.
 * In particular, UNABLE_TO_COMPLY is the result synthesized by the ECR timeout.
 */
static void eir_policy_completes_attach(abts_case *tc, void *data)
{
    enum { UNKNOWN, FAILURE, MALFORMED, MISSING_PEI, BLACKLIST } scenario;
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    mme_eir_t saved = mme_self()->eir;
    int reject;

    for (scenario = UNKNOWN; scenario <= BLACKLIST; scenario++) {
        for (reject = 0; reject < 2; reject++) {
            ogs_diam_s13_message_t answer = {0};
            ogs_eir_action_e action = reject ?
                OGS_EIR_ACTION_REJECT : OGS_EIR_ACTION_ALLOW;
            bool rejected = reject || scenario == BLACKLIST;
            ogs_nas_emm_cause_t expected = !rejected ?
                OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED :
                scenario == BLACKLIST ? OGS_NAS_EMM_CAUSE_ILLEGAL_ME :
                scenario == UNKNOWN || scenario == MISSING_PEI ?
                OGS_NAS_EMM_CAUSE_EPS_SERVICES_NOT_ALLOWED :
                OGS_NAS_EMM_CAUSE_NETWORK_FAILURE;

            /* Opposing settings catch use of the wrong policy field. */
            mme_self()->eir.enabled = true;
            mme_self()->eir.unknown_action =
                mme_self()->eir.failure_action =
                mme_self()->eir.missing_pei_action = reject ?
                    OGS_EIR_ACTION_ALLOW : OGS_EIR_ACTION_REJECT;
            if (scenario == UNKNOWN)
                mme_self()->eir.unknown_action = action;
            else if (scenario == MISSING_PEI)
                mme_self()->eir.missing_pei_action = action;
            else
                mme_self()->eir.failure_action = action;

            fixture_init(true);
            dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
            authenticate();
            dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm,
                        emm_state_initial_context_setup));
            ABTS_INT_EQUAL(tc, 1, f->eir);
            assert_sessions(tc);

            if (scenario == MISSING_PEI) {
                ABTS_TRUE(tc, !f->ue.imeisv_bcd[0]);
                if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                    ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
                mme_s13_start_check(&f->enb, &f->ue);
                ogs_log_set_domain_level(__emm_log_domain, level);
            } else {
                ogs_nas_emm_cause_t cause;

                answer.cmd_code = OGS_DIAM_S13_CMD_CODE_ME_IDENTITY_CHECK;
                answer.result_code = ER_DIAMETER_SUCCESS;
                if (scenario == UNKNOWN) {
                    answer.result_code = OGS_DIAM_S13_ERROR_EQUIPMENT_UNKNOWN;
                    answer.exp_err = &answer.result_code;
                } else if (scenario == FAILURE) {
                    answer.result_code = ER_DIAMETER_UNABLE_TO_COMPLY;
                    answer.err = &answer.result_code;
                } else {
                    answer.eca_message.equipment_status_code =
                        scenario == BLACKLIST ?
                        OGS_DIAM_S13_EQUIPMENT_BLACKLIST : 3;
                }
                if (scenario == MALFORMED &&
                        level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                    ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
                cause = mme_s13_handle_eca(&f->ue, &answer);
                ogs_log_set_domain_level(__emm_log_domain, level);
                ABTS_INT_EQUAL(tc, expected, cause);
                mme_s13_complete_check(&f->enb, &f->ue, cause);
            }

            ABTS_INT_EQUAL(tc, rejected, f->rejects);
            ABTS_INT_EQUAL(tc, rejected ? expected : 0, f->reject_cause);
            ABTS_INT_EQUAL(tc, 1, f->deletes);
            ABTS_INT_EQUAL(tc, rejected ?
                    OGS_GTP_DELETE_SEND_RELEASE_WITH_UE_CONTEXT_REMOVE :
                    OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST,
                    f->delete_action);
            ABTS_INT_EQUAL(tc, 0, f->continuation);
            ABTS_INT_EQUAL(tc, !rejected, f->ue.attach_session_delete_pending);
            if (!rejected) {
                delete_response(1);
                ABTS_INT_EQUAL(tc, 0, f->continuation);
                delete_response(0);
                ABTS_INT_EQUAL(tc, 1, f->continuation);
                ABTS_INT_EQUAL(tc, 0, mme_sess_count(&f->ue));
                ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
            }
            fixture_final();
        }
    }
    mme_self()->eir = saved;
}

/* Exercise timeout cancellation and the release send boundary. Release
 * Complete/S1 holding expiry and their UE removal/FSM fini are not simulated. */
static void delete_timeout_cancels_attach(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    int pdns, connected, update_location, i;

    for (pdns = 1; pdns <= 2; pdns++) {
        for (connected = 0; connected <= 1; connected++) {
            for (update_location = 0; update_location <= 1; update_location++) {
                ogs_gtp_xact_t xact = {0};

                fixture_init(true);
                if (pdns == 1)
                    ogs_list_remove(&f->ue.sess_list, &f->sess[1]);
                dispatch(OGS_NAS_EPS_ATTACH_REQUEST, 0, false);
                authenticate();
                dispatch(OGS_NAS_EPS_SECURITY_MODE_COMPLETE, 1, false);
                ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
                if (!connected)
                    f->ue.enb_ue_id = OGS_INVALID_POOL_ID;
                f->sgw.sgw_s11_teid = 0x1234;
                xact.seq[0].type = OGS_GTP2_DELETE_SESSION_REQUEST_TYPE;
                xact.delete_action = update_location ?
                    OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST :
                    OGS_GTP_DELETE_SEND_DETACH_ACCEPT;
                /* A late Detach timeout must clear only the Detach flags. */
                if (!update_location) {
                    f->ue.detach_session_delete_pending = true;
                    f->ue.sgs_detach_ack_pending = true;
                }
                if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                    ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
                attach_gtp_timeout(&xact, OGS_UINT_TO_POINTER(f->sess[0].id));
                ogs_log_set_domain_level(__emm_log_domain, level);

                ABTS_INT_EQUAL(tc, 0, f->sgw.sgw_s11_teid);
                ABTS_INT_EQUAL(tc, connected, f->releases);
                if (connected)
                    ABTS_INT_EQUAL(tc, S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE,
                            f->enb.ue_ctx_rel_action);
                ABTS_INT_EQUAL(tc, pdns, mme_sess_count(&f->ue));
                ABTS_INT_EQUAL(tc, 0, f->continuation);
                ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm,
                            emm_state_initial_context_setup));
                for (i = 0; i < pdns; i++)
                    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->bearer[i].sm,
                                esm_state_active));
                if (update_location) {
                    ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
                    for (i = 0; i < pdns; i++)
                        delete_response(i);
                    ABTS_INT_EQUAL(tc, 0, mme_sess_count(&f->ue));
                    ABTS_INT_EQUAL(tc, 0, f->continuation);
                } else {
                    /* Other actions do not cancel the Attach continuation. */
                    ABTS_TRUE(tc, f->ue.attach_session_delete_pending);
                    ABTS_TRUE(tc, !f->ue.detach_session_delete_pending);
                    /* A late SGs ACK must not replace UE_CONTEXT_REMOVE. */
                    ABTS_TRUE(tc, !f->ue.sgs_detach_ack_pending);
                    mme_send_detach_accept_on_sgs_ack(&f->ue);
                    ABTS_INT_EQUAL(tc, 0, f->detach_accepts);
                }
                fixture_final();
            }
        }
    }
    for (update_location = 0; update_location <= 1; update_location++) {
        ogs_gtp_xact_t xact = {0};

        fixture_init(true);
        /* An old timeout cancels continuation without changing the state of
         * an already cancelled Attach or a different procedure. */
        f->ue.attach_session_delete_pending = update_location;
        OGS_FSM_TRAN(&f->ue.sm, update_location ?
                emm_state_authentication : emm_state_initial_context_setup);
        xact.seq[0].type = OGS_GTP2_DELETE_SESSION_REQUEST_TYPE;
        xact.delete_action = OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST;
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        attach_gtp_timeout(&xact, OGS_UINT_TO_POINTER(f->sess[0].id));
        ogs_log_set_domain_level(__emm_log_domain, level);
        ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, (update_location ?
                    emm_state_authentication : emm_state_initial_context_setup)));
        ABTS_INT_EQUAL(tc, 1, f->releases);
        ABTS_INT_EQUAL(tc, 0, f->continuation);
        fixture_final();
    }
}

static void update_bearer_holding_expiry(abts_case *tc, void *data)
{
    ogs_timer_mgr_t *saved_timers = ogs_runtime()->timer_mgr;
    uint64_t saved_xacts = ogs_runtime()->pool.xact;
    ogs_local_conf_t saved_conf = *ogs_local_conf();
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);
    ogs_gtp_node_t node = {0};
    ogs_gtp2_header_t header = {0};
    ogs_gtp2_update_bearer_request_t request = {0};
    ogs_gtp_xact_t *xact = NULL;
    ogs_pool_id_t id;
    uint8_t qos[GTP2_BEARER_QOS_LEN] = {0};

    fixture_init(true);
    f->ue.enb_ue_id = OGS_INVALID_POOL_ID;
    f->bearer[0].id = 5;
    f->bearer[0].sess_id = f->sess[0].id;
    f->bearer[0].ebi = 5;
    node.addr.sin.sin_family = AF_INET;
    ogs_runtime()->pool.xact = 1;
    ogs_runtime()->timer_mgr = ogs_timer_mgr_create(3);
    ogs_local_conf()->time.message.gtp.t3_holding_duration =
        ogs_time_from_sec(60);
    ogs_local_conf()->time.message.gtp.t3_response_duration =
        ogs_time_from_sec(5);
    ogs_local_conf()->time.message.gtp.n3_holding_rcount = 1;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp_xact_init());

    header.type = OGS_GTP2_UPDATE_BEARER_REQUEST_TYPE;
    header.teid_presence = 1;
    header.sqn = OGS_GTP2_XID_TO_SQN(1);
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp_xact_receive(&node, &header, &xact));
    ogs_assert(xact);
    id = xact->id;
    request.bearer_contexts.presence = 1;
    request.bearer_contexts.eps_bearer_id.presence = 1;
    request.bearer_contexts.eps_bearer_id.u8 = f->bearer[0].ebi;
    qos[0] = 0x20;
    qos[1] = 9;
    request.bearer_contexts.bearer_level_qos.presence = 1;
    request.bearer_contexts.bearer_level_qos.len = sizeof(qos);
    request.bearer_contexts.bearer_level_qos.data = qos;

    mme_s11_handle_update_bearer_request(xact, &f->ue, &request);
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&f->bearer[0].update.xact_list));
    ABTS_INT_EQUAL(tc, MME_PAGING_TYPE_UPDATE_BEARER, f->ue.paging.type);
    ABTS_INT_EQUAL(tc, 1, f->pages);
    ABTS_INT_EQUAL(tc, 0, f->modifies);
    ABTS_TRUE(tc, xact->tm_holding->running);
    ABTS_TRUE(tc, !xact->tm_peer->running);

    /* The UE answers paging after the GTP holding timer has deleted xact. */
    ogs_timer_start(xact->tm_holding, -1);
    ogs_timer_mgr_expire(ogs_runtime()->timer_mgr);
    ABTS_PTR_EQUAL(tc, NULL, ogs_gtp_xact_find_by_id(id));
    ABTS_TRUE(tc, ogs_list_empty(&node.remote_list));
    ABTS_TRUE(tc, ogs_list_empty(&f->bearer[0].update.xact_list));

    f->ue.enb_ue_id = f->enb.id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
    mme_send_after_paging(&f->ue, false);
    ogs_log_set_domain_level(__emm_log_domain, level);
    ABTS_INT_EQUAL(tc, 0, f->modifies);
    ABTS_INT_EQUAL(tc, 0, f->ue.paging.type);
    ABTS_INT_EQUAL(tc, OGS_INFINITE_TIME,
            ogs_timer_mgr_next(ogs_runtime()->timer_mgr));

    ogs_gtp_xact_delete_all(&node);
    ogs_gtp_xact_final();
    ogs_timer_mgr_destroy(ogs_runtime()->timer_mgr);
    ogs_runtime()->timer_mgr = saved_timers;
    ogs_runtime()->pool.xact = saved_xacts;
    *ogs_local_conf() = saved_conf;
    fixture_final();
}

/*
 * Issue #5388
 *
 * A bearer procedure started by the network can clear the PTI of the session
 * before the SGW-C rejects the Bearer Resource Command. The reject to the UE
 * must have the PTI kept in the transaction.
 */
static void bearer_failure_uses_request_pti(abts_case *tc, void *data)
{
    ogs_gtp_xact_t xact = {0};
    ogs_gtp2_cause_t cause = {0};
    ogs_gtp2_bearer_resource_failure_indication_t ind = {0};

    fixture_init(true);
    f->bearer[0].id = 5;
    f->bearer[0].sess_id = f->sess[0].id;

    xact.data = OGS_UINT_TO_POINTER(f->bearer[0].id);
    xact.procedure_transaction_id.presence = 1;
    xact.procedure_transaction_id.u8 = 1;
    f->sess[0].pti = OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED;

    cause.value = OGS_GTP2_CAUSE_SERVICE_NOT_SUPPORTED;
    ind.cause.presence = 1;
    ind.cause.data = &cause;
    ind.cause.len = sizeof(cause);

    mme_s11_handle_bearer_resource_failure_indication(&xact, &f->ue, &ind);
    ABTS_INT_EQUAL(tc, 1, f->rejects);
    ABTS_INT_EQUAL(tc, 1, f->reject_pti);
    ABTS_INT_EQUAL(tc, OGS_NAS_ESM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED,
            f->reject_cause);

    fixture_final();
}

static void request_ksi_selects_authentication(abts_case *tc, void *data)
{
    static const struct {
        uint8_t stored_tsc, stored_ksi, tsc, ksi, protected, bad_mac, authenticate;
    } cases[] = {
        { 0, 5, 0, 5, 1, 0, 0 }, { 1, 5, 1, 5, 1, 0, 0 },
        { 0, 0, 0, 0, 1, 0, 0 }, { 0, 5, 0, 4, 1, 0, 1 },
        { 0, 5, 0, 6, 1, 0, 1 }, { 0, 5, 0, 7, 1, 0, 1 },
        { 0, 5, 1, 5, 1, 0, 1 }, { 1, 5, 0, 5, 1, 0, 1 },
        { 0, 5, 0, 5, 0, 0, 1 }, { 0, 5, 0, 5, 1, 1, 1 },
        { 0, 7, 0, 5, 1, 0, 1 }
    };
    int i;
    uint8_t type = OGS_POINTER_TO_UINT(data);
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        fixture_init(true);
        f->ue.sgw_ue_id = 6;
        f->sgw.sgw_s11_teid = 1;
        f->ue.nas_eps.mme.tsc = cases[i].stored_tsc;
        f->ue.nas_eps.mme.ksi = cases[i].stored_ksi;
        /* A previous received identifier is not the stored key's identity. */
        f->ue.nas_eps.ue.tsc = 1;
        f->ue.nas_eps.ue.ksi = 7;
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        dispatch_ksi(type, cases[i].protected, cases[i].bad_mac,
                cases[i].tsc, cases[i].ksi);
        ogs_log_set_domain_level(__emm_log_domain, level);
        ABTS_INT_EQUAL(tc, cases[i].authenticate, f->air);
        ABTS_INT_EQUAL(tc, cases[i].stored_tsc, f->ue.nas_eps.mme.tsc);
        ABTS_INT_EQUAL(tc, cases[i].stored_ksi, f->ue.nas_eps.mme.ksi);
        ABTS_INT_EQUAL(tc, cases[i].tsc, f->ue.nas_eps.ue.tsc);
        ABTS_INT_EQUAL(tc, cases[i].ksi, f->ue.nas_eps.ue.ksi);
        if (cases[i].authenticate) {
            ABTS_INT_EQUAL(tc, cases[i].stored_tsc, f->air_tsc);
            ABTS_INT_EQUAL(tc, cases[i].stored_ksi, f->air_ksi);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_authentication));
            assert_sessions(tc);
        } else if (type == OGS_NAS_EPS_ATTACH_REQUEST) {
            ABTS_INT_EQUAL(tc, 1, f->deletes);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_initial_context_setup));
        } else {
            ABTS_INT_EQUAL(tc, 1, f->tau_accepts);
            ABTS_INT_EQUAL(tc, 0, f->deletes);
            ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_registered));
        }
        fixture_final();
    }
}

static void service_ksi_and_paging_timer(abts_case *tc, void *data)
{
    static const struct { uint8_t stored_tsc, ksi, tsc, accepted; } cases[] = {
        { 0, 5, 0, 1 }, { 1, 5, 1, 1 },
        { 0, 4, 0, 0 }, { 1, 4, 1, 0 },
        { 0, 7, 0, 0 }, { 1, 7, 1, 0 },
        { 0, 5, 1, 0 }, { 1, 5, 0, 0 }
    };
    int i, accepted;
    uint8_t type = OGS_POINTER_TO_UINT(data);
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        fixture_init(true);
        f->ue.sgw_ue_id = 6;
        f->sgw.sgw_s11_teid = 1;
        f->ue.current.p_tmsi = 1;
        f->ue.csmap = &f->csmap;
        f->csmap.vlr = &f->vlr;
        OGS_FSM_TRAN(&f->vlr.sm, sgsap_state_connected);
        f->ue.nas_eps.mme.tsc = cases[i].stored_tsc;
        f->ue.nas_eps.mme.ksi = 5;
        f->ue.nas_eps.ue.tsc = !cases[i].stored_tsc;
        f->ue.nas_eps.ue.ksi = 7;
        f->ue.enb_ostream_id = 1;
        f->enb.enb_ostream_id = 2;
        f->ue.tai.tac = 99;
        f->ue.t3413.pkbuf = ogs_pkbuf_alloc(NULL, 8);
        ogs_assert(f->ue.t3413.pkbuf);
        f->ue.t3413.retry_count = 2;
        ogs_timer_start(f->ue.t3413.timer, ogs_time_from_sec(1));
        /* Short Service Requests do not transmit a TSC bit. */
        accepted = type == SHORT_SERVICE_REQUEST ?
            cases[i].ksi == 5 : cases[i].accepted;
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
        dispatch_ksi(type, 1, false, cases[i].tsc, cases[i].ksi);
        ogs_log_set_domain_level(__emm_log_domain, level);
        ABTS_INT_EQUAL(tc, accepted, f->setups);
        ABTS_INT_EQUAL(tc,
                accepted && type == OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST,
                f->csfb);
        ABTS_INT_EQUAL(tc, !accepted, f->rejects);
        if (!accepted) {
            ABTS_INT_EQUAL(tc,
                OGS_NAS_EMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK,
                f->reject_cause);
            ABTS_INT_EQUAL(tc, 1, f->ue.enb_ostream_id);
            ABTS_INT_EQUAL(tc, 99, f->ue.tai.tac);
        }
        ABTS_TRUE(tc, !f->ue.t3413.timer->running);
        ABTS_INT_EQUAL(tc, 0, f->ue.t3413.retry_count);
        ABTS_PTR_EQUAL(tc, NULL, f->ue.t3413.pkbuf);
        ABTS_INT_EQUAL(tc, cases[i].stored_tsc, f->ue.nas_eps.mme.tsc);
        ABTS_INT_EQUAL(tc, 5, f->ue.nas_eps.mme.ksi);
        ABTS_INT_EQUAL(tc, 0, f->air);
        ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_registered));
        assert_sessions(tc);
        CLEAR_MME_UE_TIMER(f->ue.t3413);
        fixture_final();
    }
}

static void detach_uses_current_ksi(abts_case *tc, void *data)
{
    static const struct { uint8_t tsc, ksi, accepted; } cases[] = {
        { 0, 5, 1 }, { 0, 4, 0 }, { 1, 5, 0 }, { 0, 7, 0 }
    };
    ogs_fsm_handler_t states[] = {
        emm_state_registered, emm_state_authentication,
        emm_state_security_mode, emm_state_initial_context_setup
    };
    int i, state, restore;
    ogs_log_level_e level = ogs_log_get_domain_level(__emm_log_domain);

    for (state = 0; state < OGS_ARRAY_SIZE(states); state++) {
        for (restore = 0; restore < 2; restore++) {
            for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
                uint8_t *capability;
                fixture_init(true);
                f->ue.nas_eps.mme.tsc = 0;
                f->ue.nas_eps.mme.ksi = 5;
                f->ue.nas_eps.ue.tsc = 1;
                f->ue.nas_eps.ue.ksi = 7;
                f->ue.nas_eps.type = MME_EPS_TYPE_ATTACH_REQUEST;
                f->ue.detach_type = MME_DETACH_TYPE_MME_IMPLICIT;
                f->ue.ueRadioCapability.size = 4;
                capability = f->ue.ueRadioCapability.buf = ogs_calloc(1, 4);
                ogs_assert(capability);
                f->ue.can_restore_context = restore;
                mme_ue_save_memento(&f->ue, &f->ue.memento);
                OGS_FSM_TRAN(&f->ue.sm, states[state]);
                if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
                    ogs_log_set_domain_level(__emm_log_domain, OGS_LOG_FATAL);
                dispatch_ksi(OGS_NAS_EPS_DETACH_REQUEST, 1, false,
                        cases[i].tsc, cases[i].ksi);
                ogs_log_set_domain_level(__emm_log_domain, level);
                ABTS_INT_EQUAL(tc, cases[i].accepted, f->deletes);
                /* Detach must stay pending across the state transition. */
                ABTS_INT_EQUAL(tc, cases[i].accepted,
                        f->ue.detach_session_delete_pending);
                ABTS_TRUE(tc, !f->ue.attach_session_delete_pending);
                ABTS_INT_EQUAL(tc, 0, f->rejects);
                ABTS_INT_EQUAL(tc, 0, f->ue.nas_eps.mme.tsc);
                ABTS_INT_EQUAL(tc, 5, f->ue.nas_eps.mme.ksi);
                if (cases[i].accepted) {
                    ABTS_TRUE(tc, OGS_FSM_CHECK(&f->ue.sm, emm_state_de_registered));
                } else {
                    ABTS_TRUE(tc, OGS_FSM_STATE(&f->ue.sm) == states[state]);
                    ABTS_INT_EQUAL(tc, MME_EPS_TYPE_ATTACH_REQUEST, f->ue.nas_eps.type);
                    ABTS_INT_EQUAL(tc, MME_DETACH_TYPE_MME_IMPLICIT, f->ue.detach_type);
                    ABTS_INT_EQUAL(tc, 1, f->ue.nas_eps.ue.tsc);
                    ABTS_INT_EQUAL(tc, 7, f->ue.nas_eps.ue.ksi);
                    ABTS_PTR_EQUAL(tc, capability, f->ue.ueRadioCapability.buf);
                    assert_sessions(tc);
                }
                fixture_final();
            }
        }
    }
}

static void aia_allocates_native_ksi(abts_case *tc, void *data)
{
    static const struct {
        uint8_t stored_ksi, received_ksi, expected[8];
    } cases[] = {
        { 5, 4, { 6, 0, 1, 2, 3, 5, 6, 0 } },
        { 5, 6, { 0, 1, 2, 3, 4, 5, 0, 1 } },
        { 6, 0, { 1, 2, 3, 4, 5, 6, 1, 2 } },
        { 7, 7, { 0, 1, 2, 3, 4, 5, 6, 0 } }
    };
    int i, attempt;

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        fixture_init(true);
        f->ue.nas_eps.mme.ksi = cases[i].stored_ksi;
        f->ue.nas_eps.ue.ksi = cases[i].received_ksi;
        for (attempt = 0; attempt < OGS_ARRAY_SIZE(cases[i].expected); attempt++) {
            ogs_nas_eps_message_t decoded;
            ogs_pkbuf_t *pkbuf;
            CLEAR_SECURITY_CONTEXT(&f->ue);
            ogs_timer_start(f->ue.t3460.timer, ogs_time_from_sec(1));
            ABTS_INT_EQUAL(tc, OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED, receive_aia());
            ABTS_TRUE(tc, !f->ue.t3460.timer->running);
            ABTS_INT_EQUAL(tc, 0, f->ue.nas_eps.mme.tsc);
            ABTS_INT_EQUAL(tc, cases[i].expected[attempt], f->ue.nas_eps.mme.ksi);
            ABTS_INT_EQUAL(tc, 1, f->ue.nas_eps.ue.tsc);
            ABTS_INT_EQUAL(tc, cases[i].received_ksi, f->ue.nas_eps.ue.ksi);
            pkbuf = emm_build_authentication_request(&f->ue);
            ogs_assert(pkbuf);
            ABTS_INT_EQUAL(tc, OGS_OK, ogs_nas_emm_decode(&decoded, pkbuf));
            ABTS_INT_EQUAL(tc, 0,
                decoded.emm.authentication_request.nas_key_set_identifierasme.tsc);
            ABTS_INT_EQUAL(tc, cases[i].expected[attempt],
                decoded.emm.authentication_request.nas_key_set_identifierasme.value);
            ogs_pkbuf_free(pkbuf);
            /* SMC installs a usable context even while the original UE KSI
             * remains 7 ("no key available"). */
            pkbuf = emm_build_security_mode_command(&f->ue);
            ogs_assert(pkbuf);
            pkbuf = nas_eps_security_protect(&f->ue,
                OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_NEW_SECURITY_CONTEXT,
                pkbuf);
            ogs_assert(pkbuf);
            ABTS_TRUE(tc, SECURITY_CONTEXT_IS_VALID(&f->ue));
            ogs_pkbuf_free(pkbuf);
        }
        fixture_final();
    }
}

abts_suite *test_mme_attach(abts_suite *suite)
{
    int i;
    mme_context_t *saved = ogs_memdup(mme_self(), sizeof(*saved));
    suite = ADD_SUITE(suite)
    mme_self()->num_of_integrity_order = 1;
    mme_self()->integrity_order[0] = OGS_NAS_SECURITY_ALGORITHMS_128_EIA2;
    mme_self()->num_of_ciphering_order = 1;
    mme_self()->ciphering_order[0] = OGS_NAS_SECURITY_ALGORITHMS_128_EEA2;
    mme_self()->num_of_served_tai = 1;
    memset(mme_self()->served_tai, 0, sizeof(mme_self()->served_tai));
    mme_self()->served_tai[0].list2.type = OGS_TAI2_TYPE;
    mme_self()->served_tai[0].list2.num = 1;
    mme_self()->eir.enabled = false;
    abts_run_test(suite, attach_starts_authentication, NULL);
    abts_run_test(suite, repeated_attach, NULL);
    for (i = 0; i < 7; i++)
        abts_run_test(suite, attach_failure, OGS_UINT_TO_POINTER(i));
    abts_run_test(suite, invalid_security_complete, NULL);
    abts_run_test(suite, authenticated_session_delete, NULL);
    abts_run_test(suite, invalid_imeisv_clears_previous, NULL);
    abts_run_test(suite, invalid_imsi_is_not_set, NULL);
    abts_run_test(suite, verified_attach, NULL);
    abts_run_test(suite, unverified_detach_during_attach, NULL);
    abts_run_test(suite, last_delete_resumes_pdn, NULL);
    abts_run_test(suite, withdrawal_during_attach, NULL);
    abts_run_test(suite, sgs_detach_deletes_sessions_at_once, NULL);
    abts_run_test(suite, combined_detach_waits_for_sgs_ack, NULL);
    abts_run_test(suite, last_delete_continues_attach, NULL);
    abts_run_test(suite, eir_policy_completes_attach, NULL);
    abts_run_test(suite, delete_timeout_cancels_attach, NULL);
    abts_run_test(suite, update_bearer_holding_expiry, NULL);
    abts_run_test(suite, bearer_failure_uses_request_pti, NULL);
    abts_run_test(suite, request_ksi_selects_authentication,
            OGS_UINT_TO_POINTER(OGS_NAS_EPS_ATTACH_REQUEST));
    abts_run_test(suite, request_ksi_selects_authentication,
            OGS_UINT_TO_POINTER(OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST));
    abts_run_test(suite, service_ksi_and_paging_timer,
            OGS_UINT_TO_POINTER(SHORT_SERVICE_REQUEST));
    abts_run_test(suite, service_ksi_and_paging_timer,
            OGS_UINT_TO_POINTER(OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST));
    abts_run_test(suite, detach_uses_current_ksi, NULL);
    abts_run_test(suite, aia_allocates_native_ksi, NULL);
    *mme_self() = *saved;
    ogs_free(saved);
    return suite;
}
