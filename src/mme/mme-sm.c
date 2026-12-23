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

#include "mme-context.h"
#include "mme-sm.h"
#include "mme-timer.h"

#include "s1ap-handler.h"
#include "s1ap-path.h"
#include "sgsap-path.h"
#include "nas-security.h"
#include "nas-path.h"
#include "emm-handler.h"
#include "esm-handler.h"
#include "mme-gn-handler.h"
#include "mme-gtp-path.h"
#include "mme-s11-handler.h"
#include "mme-fd-path.h"
#include "mme-s6a-handler.h"
#include "mme-s13-handler.h"
#include "mme-path.h"

static mme_ue_t *bind_ue_to_new_s1_connection(enb_ue_t *enb_ue,
        const ogs_nas_eps_message_t *message, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf, ogs_pool_id_t mme_ue_id_from_stmsi);

void mme_state_initial(ogs_fsm_t *s, mme_event_t *e)
{
    mme_sm_debug(e);

    ogs_assert(s);

    OGS_FSM_TRAN(s, &mme_state_operational);
}

void mme_state_final(ogs_fsm_t *s, mme_event_t *e)
{
    mme_sm_debug(e);

    ogs_assert(s);
}

void mme_state_operational(ogs_fsm_t *s, mme_event_t *e)
{
    int rv;
    char buf[OGS_ADDRSTRLEN];

    ogs_sock_t *sock = NULL;
    ogs_sockaddr_t *addr = NULL;
    mme_enb_t *enb = NULL;
    uint16_t max_num_of_ostreams = 0;

    ogs_s1ap_message_t s1ap_message;
    ogs_pkbuf_t *pkbuf = NULL;
    int rc, r;

    ogs_nas_eps_message_t nas_message;
    ogs_nas_security_header_type_t h;
    enb_ue_t *enb_ue = NULL;
    sgw_ue_t *sgw_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    mme_bearer_t *bearer = NULL;
    mme_bearer_t *default_bearer = NULL;
    mme_sess_t *sess = NULL;

    ogs_diam_s6a_message_t *s6a_message = NULL;
    ogs_diam_s13_message_t *s13_message = NULL;
    uint8_t emm_cause = 0;

    ogs_gtp_node_t *gnode = NULL;
    ogs_gtp_xact_t *xact = NULL;
    ogs_gtp2_message_t gtp_message;
    ogs_gtp1_message_t gtp1_message;

    mme_vlr_t *vlr = NULL;

    ogs_assert(e);
    mme_sm_debug(e);

    ogs_assert(s);

    switch (e->id) {
    case OGS_FSM_ENTRY_SIG:
        break;

    case OGS_FSM_EXIT_SIG:
        break;

    case MME_EVENT_S1AP_LO_ACCEPT:
        sock = e->sock;
        ogs_assert(sock);
        addr = e->addr;
        ogs_assert(addr);

        ogs_assert(addr->ogs_sa_family == AF_INET ||
                addr->ogs_sa_family == AF_INET6);

        ogs_info("eNB-S1 accepted[%s] in master_sm module",
            OGS_ADDR(addr, buf));

        enb = mme_enb_find_by_addr(addr);
        if (!enb) {
            enb = mme_enb_add(sock, addr);
            if (!enb) {
                ogs_error("mme_enb_add() failed");
                ogs_sock_destroy(sock);
                ogs_free(addr);
            }
        } else {
            ogs_warn("eNB context duplicated with IP-address [%s]!!!",
                    OGS_ADDR(addr, buf));
            ogs_sock_destroy(sock);
            ogs_free(addr);
            ogs_warn("S1 Socket Closed");
        }

        break;

    case MME_EVENT_S1AP_LO_SCTP_COMM_UP:
        sock = e->sock;
        ogs_assert(sock);
        addr = e->addr;
        ogs_assert(addr);

        ogs_assert(addr->ogs_sa_family == AF_INET ||
                addr->ogs_sa_family == AF_INET6);

        max_num_of_ostreams = e->max_num_of_ostreams;

        enb = mme_enb_find_by_addr(addr);
        if (!enb) {
            enb = mme_enb_add(sock, addr);
            if (!enb) {
                ogs_error("amf_enb_add() failed");
                ogs_free(addr);
            }
        } else {
            ogs_free(addr);
        }

        if (enb->max_num_of_ostreams)
            enb->max_num_of_ostreams =
                    ogs_min(max_num_of_ostreams, enb->max_num_of_ostreams);
        else
            enb->max_num_of_ostreams = max_num_of_ostreams;

        ogs_info("eNB-S1[%s] max_num_of_ostreams : %d",
            OGS_ADDR(enb->sctp.addr, buf), enb->max_num_of_ostreams);

        break;

    case MME_EVENT_S1AP_LO_CONNREFUSED:
        sock = e->sock;
        ogs_assert(sock);
        addr = e->addr;
        ogs_assert(addr);

        ogs_assert(addr->ogs_sa_family == AF_INET ||
                addr->ogs_sa_family == AF_INET6);

        enb = mme_enb_find_by_addr(addr);
        if (enb) {
            ogs_info("eNB-S1[%s] connection refused!!!", OGS_ADDR(addr, buf));
            mme_gtp_send_release_all_ue_in_enb(
                    enb, OGS_GTP_RELEASE_S1_CONTEXT_REMOVE_BY_LO_CONNREFUSED);
            mme_enb_remove(enb);
        } else {
            ogs_warn("eNB-S1[%s] connection refused, Already Removed!",
                    OGS_ADDR(addr, buf));
        }
        ogs_free(addr);

        break;
    case MME_EVENT_S1AP_MESSAGE:
        sock = e->sock;
        ogs_assert(sock);
        addr = e->addr;
        ogs_assert(addr);
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        ogs_assert(addr->ogs_sa_family == AF_INET ||
                addr->ogs_sa_family == AF_INET6);

        enb = mme_enb_find_by_addr(addr);
        ogs_free(addr);

        ogs_assert(enb);
        ogs_assert(OGS_FSM_STATE(&enb->sm));

        rc = ogs_s1ap_decode(&s1ap_message, pkbuf);
        if (rc == OGS_OK) {
            e->enb_id = enb->id;
            e->s1ap_message = &s1ap_message;
            ogs_fsm_dispatch(&enb->sm, e);
        } else {
            ogs_warn("Cannot decode S1AP message");
            r = s1ap_send_error_indication(
                    enb, NULL, NULL, S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }

        ogs_s1ap_free(&s1ap_message);
        ogs_pkbuf_free(pkbuf);
        break;

    case MME_EVENT_S1AP_TIMER:
        enb_ue = enb_ue_find_by_id(e->enb_ue_id);
        if (!enb_ue) {
            ogs_error("S1 Context has already been removed");
            break;
        }

        switch (e->timer_id) {
        case MME_TIMER_S1_DELAYED_SEND:
            pkbuf = e->pkbuf;
            ogs_assert(pkbuf);

            r = s1ap_send_to_enb_ue(enb_ue, pkbuf);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            ogs_timer_delete(e->timer);
            break;
        case MME_TIMER_S1_HOLDING:
            ogs_warn("Implicit S1 release");
            ogs_warn("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
                  enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);
            s1ap_handle_ue_context_release_action(enb_ue);
            break;
        default:
            ogs_error("Unknown timer[%s:%d]",
                    mme_timer_get_name(e->timer_id), e->timer_id);
            break;
        }
        break;

    case MME_EVENT_EMM_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        enb_ue = enb_ue_find_by_id(e->enb_ue_id);
        if (!enb_ue) {
            ogs_error("S1 Context has already been removed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        if (ogs_nas_emm_decode(&nas_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_nas_emm_decode() failed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
        h.type = e->nas_type;

        /* The integrity verdict of this message, checked when queued */
        if (mme_ue) {
            mme_ue->mac_failed = e->mac_failed;
            e->mme_ue_id = mme_ue->id;
        }

        if (mme_ue && mme_ue->attach_session_delete_pending) {
            ogs_error("[%s] NAS message while deleting old Attach sessions",
                    mme_ue->imsi_bcd);
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /* Detach Accept follows the Delete Session Responses (#5331). */
        if (mme_ue && mme_ue->detach_session_delete_pending) {
            ogs_warn("[%s] NAS message while deleting Detach sessions",
                    mme_ue->imsi_bcd);
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /*
         * TS 24.301 8.2.25: the second octet of a short Service Request
         * is KSI and sequence number, not an Attach message type.
         * h.service_request selects short MAC verification even though
         * h.integrity_protected is clear. On a secure connection, discard
         * a failed short MAC (TS 24.301 4.4.4.3).
         */
        if (mme_ue && h.service_request && mme_ue->integrity_verified &&
            e->s1ap_code == S1AP_ProcedureCode_id_uplinkNASTransport &&
            !SECURITY_CONTEXT_IS_VALID(mme_ue)) {
            ogs_warn("[%s] Discard unverified Service request",
                    mme_ue->imsi_bcd);
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /*
         * ATTACH REQUEST on an S1 context that already belongs to
         * someone else.
         *
         * Before moving verification ahead of binding:
         *   InitialUEMessage(S-TMSI of IMSI-A) -> enb_ue bound to A
         *   NAS MAC failed -> Service Reject #9 -> binding kept
         *   Attach Request(IMSI-B) on the same connection
         *     -> dispatched to A's context, not to B's
         *
         * The identity in the message is never looked at, so
         * mme_ue_set_imsi() re-labels A's context as B, and once the
         * Attach is authenticated mme_ue_release_old_context() moves B's
         * sessions into it. If A still owns sessions, that hits
         *
         *     ogs_assert(ogs_list_empty(&mme_ue->sess_list));
         *
         * and the MME aborts. If B is unknown to the MME there is no
         * abort - A's sessions silently become B's instead.
         *
         * Any UE can get here; a stale GUTI is enough.
         *
         * So re-resolve the identity, and if it names someone else:
         *
         *   registered, or owns a session -> release, drop the Attach
         *   otherwise                     -> leave it, nothing to lose
         *
         * Release means Release Access Bearers followed by S1 release,
         * so A's user plane is gone before the UE retries on a fresh S1
         * context. Handing the S1 context over instead would leave A's
         * bearers pointing at a connection that now serves B.
         */
        if (mme_ue && MME_UE_HAVE_IMSI(mme_ue) && !h.service_request &&
            nas_message.emm.h.message_type == OGS_NAS_EPS_ATTACH_REQUEST) {
            mme_ue_t *attaching_ue = NULL;

            /* TS 24.301 4.4.4.3: discard it before checking its identity */
            if (e->s1ap_code == S1AP_ProcedureCode_id_uplinkNASTransport &&
                mme_ue->integrity_verified &&
                (!h.integrity_protected || !SECURITY_CONTEXT_IS_VALID(mme_ue))) {
                ogs_warn("[%s] Discard unverified Attach request",
                        mme_ue->imsi_bcd);
                ogs_pkbuf_free(pkbuf);
                break;
            }

            attaching_ue = mme_ue_find_by_message(&nas_message, NULL);
            if (attaching_ue != mme_ue &&
                (OGS_FSM_CHECK(&mme_ue->sm, emm_state_registered) ||
                 ogs_list_count(&mme_ue->sess_list))) {
                ogs_warn("Attach Request identity does not match "
                        "the associated S1 context");
                ogs_warn("    Associated IMSI[%s] ue_id[%d] sessions[%d] "
                        "bitmap[0x%04x]",
                        mme_ue->imsi_bcd, mme_ue->id,
                        ogs_list_count(&mme_ue->sess_list),
                        mme_ue->ebi_bitmap);
                if (attaching_ue)
                    ogs_warn("    Requested IMSI[%s] ue_id[%d] "
                            "sessions[%d] bitmap[0x%04x]",
                            attaching_ue->imsi_bcd, attaching_ue->id,
                            ogs_list_count(&attaching_ue->sess_list),
                            attaching_ue->ebi_bitmap);
                else
                    ogs_warn("    Requested identity has no MME-UE "
                            "context yet");
                ogs_warn("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
                        enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

                enb_ue->relcause.group = S1AP_Cause_PR_nas;
                enb_ue->relcause.cause = S1AP_CauseNas_normal_release;
                mme_send_release_access_bearer_or_ue_context_release(enb_ue);

                ogs_pkbuf_free(pkbuf);
                break;
            }
        }

        if (!mme_ue) {
            mme_ue = bind_ue_to_new_s1_connection(
                    enb_ue, &nas_message, h, pkbuf, e->mme_ue_id_from_stmsi);
            if (!mme_ue) {
                ogs_pkbuf_free(pkbuf);
                break;
            }
        }

        ogs_assert(mme_ue);
        if (!OGS_FSM_STATE(&mme_ue->sm)) {
            ogs_fatal("MESSAGE[%d]", nas_message.emm.h.message_type);
            ogs_fatal("ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
                    enb_ue ? enb_ue->enb_ue_s1ap_id : 0,
                    enb_ue ? enb_ue->mme_ue_s1ap_id : 0);
            ogs_fatal("context [%p:%p]", enb_ue, mme_ue);
            ogs_fatal("IMSI [%s]", mme_ue ? mme_ue->imsi_bcd : "No MME_UE");
            ogs_assert_if_reached();
        }
        ogs_assert(OGS_FSM_STATE(&mme_ue->sm));

        e->mme_ue_id = mme_ue->id;
        e->nas_message = &nas_message;

        /*
         * TS 24.301 8.2.25: a short Service Request uses a dedicated
         * header. S1AP sets h.service_request for its short MAC and
         * leaves h.integrity_protected clear.
         * A discarded message leaves the secure exchange established.
         */
        if ((h.integrity_protected || h.service_request) &&
            SECURITY_CONTEXT_IS_VALID(mme_ue))
            mme_ue->integrity_verified = true;
        else if (e->s1ap_code == S1AP_ProcedureCode_id_initialUEMessage)
            mme_ue->integrity_verified = false;

        ogs_fsm_dispatch(&mme_ue->sm, e);
        if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_exception)) {
            mme_send_delete_session_or_mme_ue_context_release(enb_ue, mme_ue);
        }

        ogs_pkbuf_free(pkbuf);
        break;
    case MME_EVENT_EMM_TIMER:
        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (!mme_ue) {
            ogs_error("MME-UE Context has already been removed");
            break;
        }
        ogs_assert(OGS_FSM_STATE(&mme_ue->sm));

        ogs_fsm_dispatch(&mme_ue->sm, e);
        break;

    case MME_EVENT_ESM_MESSAGE:
        /*
         * Standalone NAS ESM and ESM carried in an EMM container share this
         * queue. EMM is per UE (mme_ue->sm); ESM is per bearer (bearer->sm).
         * ESM events are dispatched directly to the bearer, not the EMM FSM.
         *
         * Recheck the UE and its current EMM state when consuming the event:
         * ULA can queue the saved Attach PDN request, then Detach can run
         * before that ESM event. Validate before session/bearer lookup,
         * which can create a session or change an existing session's PTI.
         */
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (!mme_ue) {
            ogs_error("MME-UE Context has already been removed");
            ogs_pkbuf_free(pkbuf);
            break;
        }
        if (mme_ue->attach_session_delete_pending ||
            mme_ue->detach_session_delete_pending ||
            mme_ue->eir_check_pending) {
            ogs_error("[%s] ESM message while "
                    "checking EIR or deleting sessions", mme_ue->imsi_bcd);
            ogs_pkbuf_free(pkbuf);
            break;
        }
        if (ogs_nas_esm_decode(&nas_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_nas_esm_decode() failed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /* Only INITIAL_CONTEXT_SETUP and REGISTERED may accept ESM messages. */
        if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_initial_context_setup)) {
            /*
             * During Attach, this EMM state covers the work after NAS
             * security is ready: EIR/HSS waits, ESM information exchange,
             * session creation, and waiting for Attach Complete. It is not
             * limited to the S1AP Initial Context Setup exchange. TAU also
             * uses this state; EIR/session-deletion waits are checked above.
             *
             * Attach Accept requires one session. Allow the PDN request
             * saved from Attach Request (ATTACH action), but drop a
             * standalone PDN request (UPLINK action) until Attach completes.
             * Other ESM messages, e.g. ESM Information Response, still pass.
             */
            if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST &&
                e->create_action == OGS_GTP_CREATE_IN_UPLINK_NAS_TRANSPORT &&
                nas_message.esm.h.message_type ==
                    OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST) {
                ogs_error("[%s] PDN Connectivity Request during Attach",
                        mme_ue->imsi_bcd);
                ogs_pkbuf_free(pkbuf);
                break;
            }
        } else if (!OGS_FSM_CHECK(&mme_ue->sm, emm_state_registered)) {
            /* No ESM in identity/authentication/security setup or release. */
            ogs_error("[%s] ESM message not allowed in current EMM state",
                    mme_ue->imsi_bcd);
            ogs_error("nas_type:%d, create_action:%d",
                    e->nas_type, e->create_action);
            ogs_error("esm.message[EBI:%d,PTI:%d,TYPE:%d]",
                    nas_message.esm.h.eps_bearer_identity,
                    nas_message.esm.h.procedure_transaction_identity,
                    nas_message.esm.h.message_type);
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /* Lookup may now create or update session/bearer context. */
        bearer = mme_bearer_find_or_add_by_message(
                    mme_ue, &nas_message, e->create_action);
        if (!bearer) {
            ogs_pkbuf_free(pkbuf);
            break;
        }

        sess = mme_sess_find_by_id(bearer->sess_id);
        ogs_assert(sess);
        default_bearer = mme_default_bearer_in_sess(sess);
        ogs_assert(default_bearer);

        e->bearer_id = bearer->id;
        e->nas_message = &nas_message;

        /* Dispatch the admitted message to the selected bearer's ESM FSM. */
        mme_ue->mac_failed = e->mac_failed;
        ogs_fsm_dispatch(&bearer->sm, e);
        mme_ue->mac_failed = 0;
        if (OGS_FSM_CHECK(&bearer->sm, esm_state_bearer_deactivated)) {
            if (default_bearer->ebi == bearer->ebi) {
                /* if the bearer is a default bearer,
                 * remove all session context linked the default bearer */
                MME_SESS_CLEAR(sess);
            } else {
                /* if the bearer is not a default bearer,
                 * just remove the bearer context */
                mme_bearer_remove(bearer);
            }

        } else if (OGS_FSM_CHECK(&bearer->sm, esm_state_pdn_did_disconnect)) {
            ogs_assert(default_bearer->ebi == bearer->ebi);
            MME_SESS_CLEAR(sess);

        } else if (OGS_FSM_CHECK(&bearer->sm, esm_state_exception)) {

            /*
             * The UE requested the wrong APN.
             *
             * From the Issues #568, MME need to accept further service request.
             * To do this, we are not going to release UE context.
             *
             * Just we'll remove MME session context.
             */
            MME_SESS_CLEAR(sess);
        }

        ogs_pkbuf_free(pkbuf);
        break;

    case MME_EVENT_ESM_TIMER:
        /* Timers already identify a bearer; they never create a session. */
        bearer = mme_bearer_find_by_id(e->bearer_id);
        if (!bearer) {
            ogs_error("Bearer Context has already been removed");
            break;
        }
        ogs_assert(OGS_FSM_STATE(&bearer->sm));

        ogs_fsm_dispatch(&bearer->sm, e);
        break;

    case MME_EVENT_S6A_MESSAGE:
        s6a_message = e->s6a_message;
        ogs_assert(s6a_message);

        /*
         * A race condition can occur in the following situations.
         * In conclusion, we can use this situation to determine
         * whether or not the UE Context has been removed and avoiding a crash.
         *
         * For example, suppose a UE Context is removed in the followings.
         *
         * 1. Attach Request
         * 2. Authentication-Information-Request
         * 3. Authentication-Information-Answer
         * 4. Authentication Request
         * 5. Authentication Response(MAC Failed)
         * 6. Authentication Reject
         * 7. UEContextReleaseCommand
         * 8. UEContextReleaseComplete
         *
         * The MME then sends a Purge-UE-request to the HSS and deletes
         * the UE context as soon as it receives a Purge-UE-Answer.
         *
         * Suppose an Attach Request is received from the same UE
         * between Purge-UE-Request/Answer, then the MME and HSS start
         * the Authentication-Information-Request/Answer process.
         *
         * This can lead to the following situations.
         *
         * 1. Purge-UE-Request
         * 2. Attach Request
         * 3. Authentication-Information-Request
         * 4. Purge-UE-Answer
         * 5. [UE Context Removed]
         * 6. Authentication-Information-Answer
         *
         * Since the UE Context has already been deleted
         * when the Authentication-Information-Answer is received,
         * it cannot be processed properly.
         *
         * Therefore, mme_ue_cycle() is used to check
         * whether the UE Context has been deleted and
         * decide whether to process or
         * ignore the Authentication-Information-Answer as shown below.
         */
        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (!mme_ue) {
            ogs_error("UE(mme-ue) context has already been removed");
            goto cleanup;
        }

        enb_ue = enb_ue_find_by_id(e->enb_ue_id);
        /*
         * The 'enb_ue' context is not checked
         * because the status is checked in the sending routine.
         */

        switch (s6a_message->cmd_code) {
        case OGS_DIAM_S6A_CMD_CODE_AUTHENTICATION_INFORMATION:
            ogs_debug("OGS_DIAM_S6A_CMD_CODE_AUTHENTICATION_INFORMATION");
            if (!OGS_FSM_CHECK(&mme_ue->sm, emm_state_authentication) ||
                !enb_ue || !ENB_UE_IS_SERVING(mme_ue, enb_ue)) {
                ogs_error("[%s] Ignore AIA for an inactive authentication",
                        mme_ue->imsi_bcd);
                break;
            }
            if (e->gtp_xact_id != OGS_INVALID_POOL_ID)
                xact = ogs_gtp_xact_find_by_id(e->gtp_xact_id);
            else
                xact = NULL;
            emm_cause = mme_s6a_handle_aia(mme_ue, s6a_message);
            if (emm_cause != OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED) {
                /* If authentication was triggered due to subscriber coming from
                 * an SGSN, report to it that something went wrong: */
                if (xact) {
                    rv = mme_gtp1_send_sgsn_context_ack(mme_ue, OGS_GTP1_CAUSE_AUTHENTICATION_FAILURE, xact);
                    if (rv != OGS_OK)
                        ogs_warn("Failed to send SGSN Context Ack (rv %d)", rv);
                } else
                    ogs_warn("Originating SGSN Context xact no longer valid (%d)", e->gtp_xact_id);

                /* Finally reject the UE: */
                if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST) {
                    ogs_info("[%s] Attach reject [OGS_NAS_EMM_CAUSE:%d]",
                            mme_ue->imsi_bcd, emm_cause);
                    r = nas_eps_send_attach_reject(
                            enb_ue, mme_ue, emm_cause,
                            OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                } else if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST) {
                    /* This is usually an UE coming from 2G (Cell reselection),
                     * which we decided to re-authenticate */
                    ogs_info("[%s] TAU reject [OGS_NAS_EMM_CAUSE:%d]",
                            mme_ue->imsi_bcd, emm_cause);
                    r = nas_eps_send_tau_reject(
                            enb_ue, mme_ue, emm_cause);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                } else
                    ogs_error("Invalid Type[%d]", mme_ue->nas_eps.type);

                if (mme_ue->can_restore_context &&
                    OGS_FSM_CHECK(&mme_ue->sm, emm_state_authentication)) {
                    MME_RESTORE_CONTEXT_ON_FAILURE(mme_ue, &mme_ue->sm);
                    r = s1ap_send_ue_context_release_command(enb_ue,
                            S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
                            S1AP_UE_CTX_REL_S1_REMOVE_AND_UNLINK, 0);
                } else {
                    r = s1ap_send_ue_context_release_command(enb_ue,
                            S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
                            S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
                }
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                break;
            }

            if (xact) {
                /* Subscriber coming from SGSN, store info so we can SGSN
                 * Context Ack after authenticating the UE: */
                mme_ue->gn.gtp_xact_id = e->gtp_xact_id;
            }

            /* Auth-Info accepted from HSS, now authenticate the UE: */
            r = nas_eps_send_authentication_request(mme_ue);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);

            break;
        case OGS_DIAM_S6A_CMD_CODE_UPDATE_LOCATION:
            ogs_debug("OGS_DIAM_S6A_CMD_CODE_UPDATE_LOCATION");
            emm_cause = mme_s6a_handle_ula(mme_ue, s6a_message);
            if (emm_cause != OGS_NAS_EMM_CAUSE_REQUEST_ACCEPTED) {
                if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST) {
                    ogs_info("[%s] Attach reject [OGS_NAS_EMM_CAUSE:%d]",
                            mme_ue->imsi_bcd, emm_cause);
                    r = nas_eps_send_attach_reject(
                            enb_ue, mme_ue, emm_cause,
                            OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                } else if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST) {
                    ogs_info("[%s] TAU reject [OGS_NAS_EMM_CAUSE:%d]",
                            mme_ue->imsi_bcd, emm_cause);
                    r = nas_eps_send_tau_reject(
                            enb_ue, mme_ue, emm_cause);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                } else
                    ogs_error("Invalid Type[%d]", mme_ue->nas_eps.type);

                if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST &&
                    mme_ue_find_by_id(enb_ue->mme_ue_id)) {
                    /* The UE context is removed: as for the other TAU
                     * Rejects, delete the sessions first. */
                    mme_send_delete_session_or_mme_ue_context_release(
                            enb_ue, mme_ue);
                } else {
                    r = s1ap_send_ue_context_release_command(enb_ue,
                            S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
                            mme_ue_find_by_id(enb_ue->mme_ue_id) ?
                                S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE :
                                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);
                }
            }
            break;
        case OGS_DIAM_S6A_CMD_CODE_PURGE_UE:
            ogs_debug("OGS_DIAM_S6A_CMD_CODE_PURGE_UE");
            mme_s6a_handle_pua(mme_ue, s6a_message);
            break;
        case OGS_DIAM_S6A_CMD_CODE_CANCEL_LOCATION:
            ogs_debug("OGS_DIAM_S6A_CMD_CODE_CANCEL_LOCATION");
            mme_s6a_handle_clr(mme_ue, s6a_message);
            break;
        case OGS_DIAM_S6A_CMD_CODE_INSERT_SUBSCRIBER_DATA:
            ogs_debug("OGS_DIAM_S6A_CMD_CODE_INSERT_SUBSCRIBER_DATA");
            mme_s6a_handle_idr(mme_ue, s6a_message);
            break;
        default:
            ogs_error("Invalid Type[%d]", s6a_message->cmd_code);
            break;
        }

cleanup:
        ogs_subscription_data_free(&s6a_message->idr_message.subscription_data);
        ogs_subscription_data_free(&s6a_message->ula_message.subscription_data);
        ogs_free(s6a_message);
        break;

    case MME_EVENT_S13_MESSAGE:
        s13_message = e->s13_message;
        ogs_assert(s13_message);

        /*
         * Same race condition as for S6A_MESSAGE above: the UE context may
         * have been removed while the EIR was being queried.
         */
        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (!mme_ue) {
            ogs_error("UE(mme-ue) context has already been removed");
            ogs_free(s13_message);
            break;
        }

        enb_ue = enb_ue_find_by_id(e->enb_ue_id);

        switch (s13_message->cmd_code) {
        case OGS_DIAM_S13_CMD_CODE_ME_IDENTITY_CHECK:
            ogs_debug("OGS_DIAM_S13_CMD_CODE_ME_IDENTITY_CHECK");
            if (!mme_s13_eca_is_current(
                        mme_ue, enb_ue, e->eir_check_id))
                break;
            mme_ue->eir_check_pending = false;

            emm_cause = mme_s13_handle_eca(mme_ue, s13_message);
            mme_s13_complete_check(enb_ue, mme_ue, emm_cause);
            break;
        default:
            ogs_error("Invalid Type[%d]", s13_message->cmd_code);
            break;
        }

        ogs_free(s13_message);
        break;

    case MME_EVENT_S11_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        if (ogs_gtp2_parse_msg(&gtp_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_gtp2_parse_msg() failed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        gnode = e->gnode;
        ogs_assert(gnode);

        rv = ogs_gtp_xact_receive(gnode, &gtp_message.h, &xact);
        if (rv != OGS_OK) {
            ogs_pkbuf_free(pkbuf);
            break;
        }

        /*
         * 5.5.2 in spec 29.274
         *
         * If a peer's TEID is not available, the TEID field still shall be
         * present in the header and its value shall be set to "0" in the
         * following messages:
         *
         * - Create Session Request message on S2a/S2b/S5/S8
         *
         * - Create Session Request message on S4/S11, if for a given UE,
         *   the SGSN/MME has not yet obtained the Control TEID of the SGW.
         *
         * - If a node receives a message and the TEID-C in the GTPv2 header of
         *   the received message is not known, it shall respond with
         *   "Context not found" Cause in the corresponding response message
         *   to the sender, the TEID used in the GTPv2-C header in the response
         *   message shall be then set to zero.
         *
         * - If a node receives a request message containing protocol error,
         *   e.g. Mandatory IE missing, which requires the receiver to reject
         *   the message as specified in clause 7.7, it shall reject
         *   the request message. For the response message, the node should
         *   look up the remote peer's TEID and accordingly set the GTPv2-C
         *   header TEID and the message cause code. As an implementation
         *   option, the node may not look up the remote peer's TEID and
         *   set the GTPv2-C header TEID to zero in the response message.
         *   However in this case, the cause code shall not be set to
         *   "Context not found".
         */
        if (gtp_message.h.teid_presence && gtp_message.h.teid != 0) {
            /* Cause is not "Context not found" */
            mme_ue = mme_ue_find_by_s11_local_teid(gtp_message.h.teid);
        } else if (xact->local_teid) { /* rx no TEID or TEID=0 */
            /* 3GPP TS 29.274 5.5.2: we receive TEID=0 under some
             * conditions, such as cause "Session context not found". In those
             * cases, we still want to identify the local session which
             * originated the message, so try harder by using the TEID we
             * locally stored in xact when sending the original request: */
            mme_ue = mme_ue_find_by_s11_local_teid(xact->local_teid);
        }

        switch (gtp_message.h.type) {
        case OGS_GTP2_ECHO_REQUEST_TYPE:
            mme_s11_handle_echo_request(xact, &gtp_message.echo_request);
            break;
        case OGS_GTP2_ECHO_RESPONSE_TYPE:
            mme_s11_handle_echo_response(xact, &gtp_message.echo_response);
            break;
        case OGS_GTP2_CREATE_SESSION_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_create_session_response(
                xact, mme_ue, &gtp_message.create_session_response);
            break;
        case OGS_GTP2_MODIFY_BEARER_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_modify_bearer_response(
                xact, mme_ue, &gtp_message.modify_bearer_response);
            break;
        case OGS_GTP2_DELETE_SESSION_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_delete_session_response(
                xact, mme_ue, &gtp_message.delete_session_response);
            break;
        case OGS_GTP2_CREATE_BEARER_REQUEST_TYPE:
            mme_s11_handle_create_bearer_request(
                xact, mme_ue, &gtp_message.create_bearer_request);
            break;
        case OGS_GTP2_UPDATE_BEARER_REQUEST_TYPE:
            mme_s11_handle_update_bearer_request(
                xact, mme_ue, &gtp_message.update_bearer_request);
            break;
        case OGS_GTP2_DELETE_BEARER_REQUEST_TYPE:
            mme_s11_handle_delete_bearer_request(
                xact, mme_ue, &gtp_message.delete_bearer_request);
            break;
        case OGS_GTP2_RELEASE_ACCESS_BEARERS_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_release_access_bearers_response(
                xact, mme_ue, &gtp_message.release_access_bearers_response);
            break;
        case OGS_GTP2_DOWNLINK_DATA_NOTIFICATION_TYPE:
            mme_s11_handle_downlink_data_notification(
                xact, mme_ue, &gtp_message.downlink_data_notification);
            break;
        case OGS_GTP2_CREATE_INDIRECT_DATA_FORWARDING_TUNNEL_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_create_indirect_data_forwarding_tunnel_response(
                xact, mme_ue,
                &gtp_message.create_indirect_data_forwarding_tunnel_response);
            break;
        case OGS_GTP2_DELETE_INDIRECT_DATA_FORWARDING_TUNNEL_RESPONSE_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_delete_indirect_data_forwarding_tunnel_response(
                xact, mme_ue,
                &gtp_message.delete_indirect_data_forwarding_tunnel_response);
            break;
        case OGS_GTP2_BEARER_RESOURCE_FAILURE_INDICATION_TYPE:
            if (!gtp_message.h.teid_presence) ogs_error("No TEID");
            mme_s11_handle_bearer_resource_failure_indication(
                xact, mme_ue,
                &gtp_message.bearer_resource_failure_indication);
            break;
        default:
            ogs_warn("Not implemented(type:%d)", gtp_message.h.type);
            break;
        }
        ogs_pkbuf_free(pkbuf);
        break;

    case MME_EVENT_S11_TIMER:
        sgw_ue = sgw_ue_find_by_id(e->sgw_ue_id);
        if (!sgw_ue) {
            ogs_error("SGW-UE Context has already been removed");
            break;
        }
        mme_ue = mme_ue_find_by_id(sgw_ue->mme_ue_id);
        if (!mme_ue) {
            ogs_error("MME-UE Context has already been removed");
            break;
        }

        switch (e->timer_id) {
        case MME_TIMER_S11_HOLDING:

            GTP_COUNTER_CLEAR(mme_ue,
                    GTP_COUNTER_DELETE_SESSION_BY_PATH_SWITCH);

            ogs_list_for_each(&mme_ue->sess_list, sess) {

                GTP_COUNTER_INCREMENT(
                    mme_ue, GTP_COUNTER_DELETE_SESSION_BY_PATH_SWITCH);

                enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
                if (enb_ue) {
                    ogs_assert(OGS_OK ==
                        mme_gtp_send_delete_session_request(
                            enb_ue, sgw_ue, sess,
                            OGS_GTP_DELETE_IN_PATH_SWITCH_REQUEST));
                } else
                    ogs_error("ENB-S1 Context has already been removed");

            }
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    mme_timer_get_name(e->timer_id), e->timer_id);
        }
        break;

    case MME_EVENT_GN_MESSAGE:
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        if (ogs_gtp1_parse_msg(&gtp1_message, pkbuf) != OGS_OK) {
            ogs_error("ogs_gtp1_parse_msg() failed");
            ogs_pkbuf_free(pkbuf);
            break;
        }

        gnode = e->gnode;
        ogs_assert(gnode);

        rv = ogs_gtp1_xact_receive(gnode, &gtp1_message.h, &xact);
        if (rv != OGS_OK) {
            ogs_pkbuf_free(pkbuf);
            break;
        }

        if (gtp1_message.h.teid != 0) {
            /* Cause is not "Context not found" */
            mme_ue = mme_ue_find_by_gn_local_teid(gtp1_message.h.teid);
        } else if (xact->local_teid) { /* rx no TEID or TEID=0 */
            /* Try harder by using the TEID we locally stored in xact when
             *sending the original request: */
            mme_ue = mme_ue_find_by_gn_local_teid(xact->local_teid);
        }

        switch (gtp1_message.h.type) {
        case OGS_GTP1_ECHO_REQUEST_TYPE:
            mme_gn_handle_echo_request(xact, &gtp1_message.echo_request);
            break;
        case OGS_GTP1_ECHO_RESPONSE_TYPE:
            mme_gn_handle_echo_response(xact, &gtp1_message.echo_response);
            break;
        case OGS_GTP1_SGSN_CONTEXT_REQUEST_TYPE:
            mme_gn_handle_sgsn_context_request(xact, &gtp1_message.sgsn_context_request);
            break;
        case OGS_GTP1_SGSN_CONTEXT_RESPONSE_TYPE:
            /* Clang scan-build SA: NULL pointer dereference: mme_ue=NULL if both gtp1_message.h.teid=0 and
             * xact->local_teid=0. The following function mme_gn_handle_sgsn_context_response() handles the NULL
             * but the later calls to OGS_FSM_TRAN() to change state will be a NULL pointer dereference. */
            ogs_assert(mme_ue);
            enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
            if (!enb_ue) {
                ogs_error("ENB-S1 Context has already been removed");
                OGS_FSM_TRAN(&mme_ue->sm, &emm_state_exception);
                break;
            }

            /* 3GPP TS 23.401 Figure D.3.6-1 step 5 */
            rv = mme_gn_handle_sgsn_context_response(xact, mme_ue, &gtp1_message.sgsn_context_response);
            if (rv == OGS_GTP1_CAUSE_ACCEPT || rv == OGS_GTP1_CAUSE_REQUEST_IMEI) {
                mme_s6a_send_air_from_gn(enb_ue, mme_ue, xact);
                OGS_FSM_TRAN(&mme_ue->sm, &emm_state_authentication);
            } else {
                OGS_FSM_TRAN(&mme_ue->sm, &emm_state_exception);
            }
            break;
        case OGS_GTP1_SGSN_CONTEXT_ACKNOWLEDGE_TYPE:
            mme_gn_handle_sgsn_context_acknowledge(xact, mme_ue, &gtp1_message.sgsn_context_acknowledge);
            break;
        case OGS_GTP1_RAN_INFORMATION_RELAY_TYPE:
            mme_gn_handle_ran_information_relay(xact, &gtp1_message.ran_information_relay);
            break;
        default:
            ogs_warn("Not implemented(type:%d)", gtp1_message.h.type);
            break;
        }
        ogs_pkbuf_free(pkbuf);
        break;

    case MME_EVENT_GN_TIMER:
        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (!mme_ue) {
            ogs_error("MME-UE Context has already been removed");
            break;
        }
        sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
        if (!sgw_ue) {
            ogs_error("SGW-UE Context has already been removed");
            break;
        }

        switch (e->timer_id) {
        case MME_TIMER_GN_HOLDING:
            /* 3GPP TS 23.401 Annex D.3.5 "Routing Area Update":
            * Step 13. "When the timer started in step 2) (see mme_gn_handle_sgsn_context_request()) expires the old MME
            * releases any RAN and Serving GW resources. If the PLMN has configured Secondary RAT usage data reporting,
            * the MME first releases RAN resource before releasing Serving GW resources."
            */
            GTP_COUNTER_CLEAR(mme_ue,
                    GTP_COUNTER_DELETE_SESSION_BY_PATH_SWITCH);
            ogs_list_for_each(&mme_ue->sess_list, sess) {
                GTP_COUNTER_INCREMENT(
                    mme_ue, GTP_COUNTER_DELETE_SESSION_BY_PATH_SWITCH);

                enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
                if (enb_ue) {
                    ogs_assert(OGS_OK ==
                        mme_gtp_send_delete_session_request(
                            enb_ue, sgw_ue, sess,
                            OGS_GTP_DELETE_IN_PATH_SWITCH_REQUEST));
                } else
                    ogs_error("ENB-S1 Context has already been removed");
            }
            break;

        default:
            ogs_error("Unknown timer[%s:%d]",
                    mme_timer_get_name(e->timer_id), e->timer_id);
        }
        break;

    case MME_EVENT_SGSAP_LO_SCTP_COMM_UP:
        sock = e->sock;
        ogs_assert(sock);

        max_num_of_ostreams = e->max_num_of_ostreams;

        vlr = mme_vlr_find_by_sock(sock);
        ogs_assert(vlr);
        ogs_assert(OGS_FSM_STATE(&vlr->sm));

        vlr->max_num_of_ostreams =
                ogs_min(max_num_of_ostreams, vlr->max_num_of_ostreams);

        ogs_debug("VLR-SGs SCTP_COMM_UP %s Max Num of Outbound Streams[%d]",
                ogs_sockaddr_to_string_static(vlr->sa_list),
                vlr->max_num_of_ostreams);

        e->vlr = vlr;
        ogs_fsm_dispatch(&vlr->sm, e);
        break;

    case MME_EVENT_SGSAP_LO_CONNREFUSED:
        sock = e->sock;
        ogs_assert(sock);

        vlr = mme_vlr_find_by_sock(sock);
        ogs_assert(vlr);
        ogs_assert(OGS_FSM_STATE(&vlr->sm));

        if (OGS_FSM_CHECK(&vlr->sm, sgsap_state_connected)) {
            e->vlr = vlr;
            ogs_fsm_dispatch(&vlr->sm, e);

            ogs_info("VLR-SGs %s connection refused!!!",
                    ogs_sockaddr_to_string_static(vlr->sa_list));

        } else {
            ogs_warn("VLR-SGs %s connection refused, Already Removed!",
                    ogs_sockaddr_to_string_static(vlr->sa_list));
        }

        break;
    case MME_EVENT_SGSAP_MESSAGE:
        sock = e->sock;
        ogs_assert(sock);
        pkbuf = e->pkbuf;
        ogs_assert(pkbuf);

        vlr = mme_vlr_find_by_sock(sock);
        ogs_assert(vlr);
        ogs_assert(OGS_FSM_STATE(&vlr->sm));

        e->vlr = vlr;
        ogs_fsm_dispatch(&vlr->sm, e);

        ogs_pkbuf_free(pkbuf);
        break;

    case MME_EVENT_SGSAP_TIMER:
        vlr = e->vlr;
        ogs_assert(vlr);
        ogs_assert(OGS_FSM_STATE(&vlr->sm));

        ogs_fsm_dispatch(&vlr->sm, e);
        break;

    default:
        ogs_error("No handler for event %s", mme_event_get_name(e));
        break;
    }

    /* The verdict was that of this NAS message only, whatever its fate */
    if (e->id == MME_EVENT_EMM_MESSAGE) {
        mme_ue = mme_ue_find_by_id(e->mme_ue_id);
        if (mme_ue)
            mme_ue->mac_failed = 0;
    }
}

typedef enum {
    CREATE_UE_CONTEXT,
    REUSE_UE_CONTEXT,
    REJECT_SERVICE_REQUEST,
    RELEASE_NEW_CONNECTION,
} s1_binding_action_e;

typedef enum {
    NAS_VERIFIED,
    NAS_CANNOT_VERIFY, /* No integrity protection or no matching NAS keys */
    NAS_BAD_MAC,       /* MAC mismatch on an unciphered request */
    NAS_DISCARD,       /* Replay, decode error or failed ciphered request */
} nas_verification_result_e;

static bool can_verify_nas(const mme_ue_t *mme_ue,
        ogs_nas_security_header_type_t h,
        const ogs_nas_eps_message_t *message)
{
    /* NAS decode can succeed without checking a MAC. */
    if (!SECURITY_CONTEXT_IS_VALID(mme_ue) ||
        mme_ue->selected_int_algorithm == OGS_NAS_SECURITY_ALGORITHMS_EIA0)
        return false;

    /*
     * TS 24.301 8.2.25 and 9.9.3.19: a short Service Request has its
     * own header with a KSI but no TSC. Use the stored context's TSC.
     * Check the KSI before short MAC verification can advance NAS COUNT.
     */
    if (h.service_request)
        return emm_check_ksi(mme_ue, mme_ue->nas_eps.mme.tsc,
                message->emm.service_request.ksi_and_sequence_number.ksi);

    if (!h.integrity_protected)
        return false;

    /* Each request carries its eKSI in a different IE. */
    switch (message->emm.h.message_type) {
    case OGS_NAS_EPS_ATTACH_REQUEST:
    {
        const ogs_nas_eps_attach_type_t *type =
            &message->emm.attach_request.eps_attach_type;

        return emm_check_ksi(mme_ue, type->tsc, type->nas_key_set_identifier);
    }
    case OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST:
    {
        const ogs_nas_service_type_t *type =
            &message->emm.extended_service_request.service_type;

        return emm_check_ksi(mme_ue, type->tsc, type->nas_key_set_identifier);
    }
    case OGS_NAS_EPS_DETACH_REQUEST:
    {
        const ogs_nas_detach_type_t *type =
            &message->emm.detach_request_from_ue.detach_type;

        return emm_check_ksi(mme_ue, type->tsc, type->nas_key_set_identifier);
    }
    default:
        return false;
    }
}

static bool has_serving_s1_context(const mme_ue_t *mme_ue)
{
    if (!ECM_CONNECTED(mme_ue) ||
        OGS_FSM_CHECK(&mme_ue->sm, emm_state_de_registered))
        return false;

    /*
     * An IMSI alone does not establish a serving connection. An Attach
     * Request can supply it before the first AKA.
     * A new AIR clears security_context_available, but a verified connection
     * still needs protection before the first PDN session exists.
     */
    return mme_ue->security_context_available || mme_ue->integrity_verified ||
        mme_ue->can_restore_context || !ogs_list_empty(&mme_ue->sess_list);
}

static nas_verification_result_e verify_before_s1_reuse(
        mme_ue_t *mme_ue, const enb_ue_t *enb_ue,
        ogs_nas_security_header_type_t h, ogs_pkbuf_t *pkbuf,
        const ogs_nas_eps_message_t *message)
{
    int r;
    const bool ciphered = h.ciphered;

    if (!can_verify_nas(mme_ue, h, message))
        return NAS_CANNOT_VERIFY;

    /* Check only the MAC here. Keep the original ciphering indication
     * for the failure decision, including when null ciphering is used. */
    h.ciphered = 0;
    r = nas_eps_security_decode(mme_ue, h, pkbuf);
    if (r == OGS_OK && !mme_ue->mac_failed)
        return NAS_VERIFIED;

    ogs_warn("[%s] NAS verification failed on new S1 context "
            "[MME_UE_S1AP_ID:%d, rv:%d, mac_failed:%d]",
            mme_ue->imsi_bcd, enb_ue->mme_ue_s1ap_id, r, mme_ue->mac_failed);

    /* Clear mac_failed so a failed request on the new connection
     * does not invalidate the existing UE security context. */
    mme_ue->mac_failed = 0;

    if (r != OGS_OK)
        return NAS_DISCARD; /* Replay or short Service Request decode error */
    if (ciphered)
        return NAS_DISCARD; /* MAC failed on a ciphered request */

    /* Integrity only. A bad MAC may still allow fresh authentication. */
    return NAS_BAD_MAC;
}

/*
 * Decide which UE, if any, can use the new S1 connection. For requests
 * that need verification, read the first matching row. Authentication
 * here means the UE is still connected on the original S1 connection.
 *
 * Request                               CANNOT_VERIFY  BAD_MAC  VERIFIED
 * Attach during authentication          Release        Release  Reuse
 * Attach with a pending GUTI            Create         Release  Reuse
 * Attach on a serving UE                Create         Create   Reuse
 * Service during Attach or TAU auth     Reject         Reject   Release
 * Other Service (short or extended)     Reject         Reject   Reuse
 * Detach                                Release        Release  Reuse
 *
 * Create leaves the original UE in place. Release drops only the new
 * connection. Reject sends Service Reject (#9) on it before release.
 * NAS_DISCARD skips the table and always releases the new connection.
 * A TAU Request during authentication skips MAC verification and
 * releases only the new S1 connection.
 */
static s1_binding_action_e prepare_s1_binding(
        mme_ue_t *mme_ue, const enb_ue_t *enb_ue,
        mme_ue_match_e match, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf, const ogs_nas_eps_message_t *message)
{
    /* A short Service Request carries KSI and sequence number in
     * place of the EMM message type. Use zero for the absent type. */
    const uint8_t incoming_message_type =
        h.service_request ? 0 : message->emm.h.message_type;
    nas_verification_result_e result;
    uint8_t previous_message_type;
    bool authenticating;

    if (!mme_ue)
        return CREATE_UE_CONTEXT;

    /* EMM stores the previous request as an MME_EPS_TYPE_* value. */
    previous_message_type = mme_ue->nas_eps.type;

    /* Keep the original connection until the Delete Session replies arrive.
     * This takes precedence even over a pending GUTI match. */
    if (mme_ue->attach_session_delete_pending) {
        ogs_error("[%s] NAS message while deleting old Attach sessions",
                mme_ue->imsi_bcd);
        return RELEASE_NEW_CONNECTION;
    }

    /*
     * The same applies while a UE-initiated Detach deletes its sessions.
     *
     * If a new Attach takes over the S1 connection during Detach, it
     * can send a second Delete Session Request for the same session.
     * If the SGW answers the request for Detach first, the MME releases
     * the new connection and removes the session. The later response for
     * Attach then finds no session and leaves attach_session_delete_pending
     * set, blocking further attempts to attach (#5331).
     */
    if (mme_ue->detach_session_delete_pending) {
        ogs_warn("[%s] Release new S1 connection while deleting "
                "Detach sessions", mme_ue->imsi_bcd);
        return RELEASE_NEW_CONNECTION;
    }

    /*
     * A first Attach may have no PDN sessions yet. Sending the AIR
     * clears the NAS security context, so a new Attach normally cannot
     * be verified until authentication finishes. Once the original S1
     * connection is gone, allow the UE to retry on the new one.
     */
    authenticating = OGS_FSM_CHECK(&mme_ue->sm, emm_state_authentication) &&
        ECM_CONNECTED(mme_ue);
    if (authenticating) {
        /*
         * EMM has no TAU handler in this state. Keep the connection
         * awaiting the authentication response and leave NAS COUNT alone.
         */
        if (incoming_message_type == OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST) {
            ogs_warn("[UE:%d] Release new S1 connection for TAU Request "
                    "during authentication [MME_UE_S1AP_ID:%d]",
                    mme_ue->id, enb_ue->mme_ue_s1ap_id);
            return RELEASE_NEW_CONNECTION;
        }

        goto verify;
    }

    /* Only an Attach Request can match a pending GUTI. */
    if (match == MME_UE_MATCH_PENDING_GUTI)
        goto verify;

    if (incoming_message_type == OGS_NAS_EPS_ATTACH_REQUEST &&
        has_serving_s1_context(mme_ue))
        goto verify;

    /* Service and Detach need verification even for an idle UE.
     * Otherwise a discarded request would leave the UE connected. */
    if (h.service_request ||
        incoming_message_type == OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST ||
        incoming_message_type == OGS_NAS_EPS_DETACH_REQUEST)
        goto verify;

    /*
     * For ordinary Attach and TAU, leave mac_failed set on a MAC
     * mismatch so EMM can start fresh authentication (TS 24.301 4.4.4.3).
     * TAU needs the bearer context and cannot fall back to a separate Attach.
     */
    h.ciphered = 0;
    if (h.integrity_protected &&
        nas_eps_security_decode(mme_ue, h, pkbuf) != OGS_OK) {
        ogs_warn("nas_security_decode() failed");
        mme_ue->mac_failed = 0;
        return RELEASE_NEW_CONNECTION;
    }

    return REUSE_UE_CONTEXT;

verify:
    result = verify_before_s1_reuse(mme_ue, enb_ue, h, pkbuf, message);
    if (result == NAS_DISCARD)
        return RELEASE_NEW_CONNECTION;

    if (h.service_request ||
        incoming_message_type == OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST) {
        if (result != NAS_VERIFIED)
            return REJECT_SERVICE_REQUEST;

        /*
         * A Service Request cannot start during Attach or TAU
         * (TS 24.301 5.6.1.1). Keep the original S1 connection and
         * do not send Service Reject with cause #9 for a valid MAC.
         */
        if (authenticating &&
            (previous_message_type == MME_EPS_TYPE_ATTACH_REQUEST ||
             previous_message_type == MME_EPS_TYPE_TAU_REQUEST)) {
            ogs_warn("[UE:%d] Release new S1 connection for Service Request "
                    "during authentication [MME_UE_S1AP_ID:%d]",
                    mme_ue->id, enb_ue->mme_ue_s1ap_id);
            return RELEASE_NEW_CONNECTION;
        }
    }

    /* A verified Detach Request can cancel Attach in EMM. */
    if (result == NAS_VERIFIED)
        return REUSE_UE_CONTEXT;

    if (incoming_message_type == OGS_NAS_EPS_DETACH_REQUEST) {
        if (result == NAS_CANNOT_VERIFY)
            ogs_error("[%s] Cannot verify Detach Request on new S1 context "
                    "[MME_UE_S1AP_ID:%d]",
                    mme_ue->imsi_bcd, enb_ue->mme_ue_s1ap_id);
        return RELEASE_NEW_CONNECTION;
    }

    /* Only unverified Attach Requests remain. Moving the S1 connection
     * would restart authentication and clear the expected response. */
    if (authenticating) {
        if (result == NAS_CANNOT_VERIFY)
            ogs_warn("[UE:%d] Cannot verify Attach Request during "
                    "authentication, releasing new S1 connection "
                    "[MME_UE_S1AP_ID:%d]",
                    mme_ue->id, enb_ue->mme_ue_s1ap_id);
        return RELEASE_NEW_CONNECTION;
    }

    /* Keep the pending GUTI exchange intact after a failed MAC. */
    if (match == MME_UE_MATCH_PENDING_GUTI && result == NAS_BAD_MAC)
        return RELEASE_NEW_CONNECTION;

    /*
     * Authenticate separately if the keys are unavailable. A serving UE
     * also takes this path on an unciphered MAC failure. EPS security
     * mode handles HASHMME (TS 24.301 4.4.4.3 and 5.4.3.2).
     */
    return CREATE_UE_CONTEXT;
}

static void activate_s1_connection(mme_ue_t *mme_ue, enb_ue_t *enb_ue)
{
    /* If NAS(mme_ue_t) has already been associated with
     * older S1(enb_ue_t) context */
    if (ECM_CONNECTED(mme_ue)) {
        /*
         * Issue #2786
         *
         * In cases where the UE sends an Integrity Un-Protected Attach
         * Request or Service Request, there is an issue of sending
         * a UEContextReleaseCommand for the OLD ENB Context.
         *
         * For example, if the UE switchs off and power-on after
         * the first connection, the EPC sends a UEContextReleaseCommand.
         *
         * However, since there is no ENB context for this on the eNB,
         * the eNB does not send a UEContextReleaseComplete,
         * so the deletion of the ENB Context does not function properly.
         *
         * To solve this problem, the EPC has been modified to implicitly
         * delete the ENB Context instead of sending a UEContextReleaseCommand.
         */
        HOLDING_S1_CONTEXT(mme_ue);
    }
    enb_ue_associate_mme_ue(enb_ue, mme_ue);

    ogs_debug("Mobile Reachable timer stopped for IMSI[%s]", mme_ue->imsi_bcd);
    /* TS 24.301 5.3.5: stop both timers on NAS connection establishment. */
    CLEAR_MME_UE_TIMER(mme_ue->t_mobile_reachable);
    CLEAR_MME_UE_TIMER(mme_ue->t_implicit_detach);
}

/*
 * Bind the incoming S1 connection, or return NULL to discard its NAS message.
 * The caller owns pkbuf on all paths.
 */
static mme_ue_t *bind_ue_to_new_s1_connection(enb_ue_t *enb_ue,
        const ogs_nas_eps_message_t *message, ogs_nas_security_header_type_t h,
        ogs_pkbuf_t *pkbuf, ogs_pool_id_t mme_ue_id_from_stmsi)
{
    mme_ue_match_e match;
    mme_ue_t *mme_ue;
    s1_binding_action_e action;
    int r;

    if (h.service_request) {
        /* SERVICE REQUEST has no identity, see s1ap-handler.c */
        mme_ue = mme_ue_find_by_id(mme_ue_id_from_stmsi);
        match = mme_ue ? MME_UE_MATCH_GUTI : MME_UE_MATCH_NONE;
    } else {
        mme_ue = mme_ue_find_by_message(message, &match);
    }

    action = prepare_s1_binding(
            mme_ue, enb_ue, match, h, pkbuf, message);
    if (action == REJECT_SERVICE_REQUEST) {
        /* TS 24.301 4.4.4.3: reject on the new connection only (#9). */
        r = nas_eps_send_service_reject(enb_ue, mme_ue,
                OGS_NAS_EMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK);
        if (r != OGS_OK)
            ogs_error("[%s] Cannot send Service Reject "
                    "[MME_UE_S1AP_ID:%d, rv:%d]",
                    mme_ue->imsi_bcd, enb_ue->mme_ue_s1ap_id, r);
        goto release;
    }

    if (action == RELEASE_NEW_CONNECTION)
        goto release;

    if (action == CREATE_UE_CONTEXT) {
        if (mme_ue) {
            ogs_info("[UE:%d] Keep existing UE context and authenticate "
                    "Attach separately [MME_UE_S1AP_ID:%d]",
                    mme_ue->id, enb_ue->mme_ue_s1ap_id);
        }
        mme_ue = mme_ue_add(enb_ue);
        if (!mme_ue) {
            r = s1ap_send_ue_context_release_command(enb_ue,
                    S1AP_Cause_PR_misc,
                    S1AP_CauseMisc_control_processing_overload,
                    S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
            if (r != OGS_OK) {
                ogs_error("Cannot release S1 context after UE allocation "
                        "failure [MME_UE_S1AP_ID:%d, rv:%d]",
                        enb_ue->mme_ue_s1ap_id, r);
                enb_ue_remove(enb_ue);
            }
            return NULL;
        }
        ogs_assert(ECM_IDLE(mme_ue));
    }

    activate_s1_connection(mme_ue, enb_ue);
    return mme_ue;

release:
    /* Only the new S1 connection is released. A failed command may
     * not have started the holding timer, so remove it locally. */
    r = s1ap_send_ue_context_release_command(enb_ue,
            S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
            S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
    if (r != OGS_OK) {
        ogs_error("Cannot send UE Context Release Command "
                "[MME_UE_S1AP_ID:%d, rv:%d]", enb_ue->mme_ue_s1ap_id, r);
        enb_ue_remove(enb_ue);
    }
    return NULL;
}
