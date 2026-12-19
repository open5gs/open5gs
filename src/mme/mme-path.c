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

#include "s1ap-path.h"
#include "nas-path.h"
#include "sgsap-path.h"
#include "mme-gtp-path.h"
#include "mme-path.h"
#include "mme-fd-path.h"
#include "mme-sm.h"

void mme_send_delete_session_or_update_location_request(
        enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    /* TS 23.401 5.3.2.1: authentication/NAS security (5a), optional
     * EIR check (5b), old bearer deletion (7), then Update Location (8). */
    if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST &&
        mme_sess_count(mme_ue)) {
        mme_ue->attach_session_delete_pending = true;
        mme_gtp_send_delete_all_sessions(enb_ue, mme_ue,
                OGS_GTP_DELETE_SEND_UPDATE_LOCATION_REQUEST);
        if (mme_sess_count(mme_ue))
            return;
        mme_ue->attach_session_delete_pending = false;
    }
    mme_s6a_send_ulr(enb_ue, mme_ue, 0);
}

void mme_send_delete_session_or_detach(enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    int r, xact_count;
    ogs_assert(mme_ue);

    xact_count = mme_ue_xact_count(mme_ue, OGS_GTP_LOCAL_ORIGINATOR);

    switch (mme_ue->detach_type) {
    case MME_DETACH_TYPE_REQUEST_FROM_UE:
        ogs_debug("Detach Request from UE");
        mme_gtp_send_delete_all_sessions(
                enb_ue, mme_ue, OGS_GTP_DELETE_SEND_DETACH_ACCEPT);

        /*
         * Keep the original S1 connection until the SGW answers (#5331).
         * Otherwise a new Attach can delete the same sessions again, and
         * the Detach response would release that Attach's connection.
         * The last Delete Session Response or a timeout clears the flag.
         */
        if (mme_ue_xact_count(mme_ue, OGS_GTP_LOCAL_ORIGINATOR) !=
                xact_count) {
            mme_ue->detach_session_delete_pending = true;
        } else if (!MME_SESSION_RELEASE_PENDING(mme_ue) &&
                   !mme_ue->sgs_detach_ack_pending) {
            /* Otherwise mme_send_detach_accept_on_sgs_ack() sends it. */
            r = nas_eps_send_detach_accept(mme_ue);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;

    /* MME Explicit Detach, ie: O&M Procedures */
    case MME_DETACH_TYPE_MME_EXPLICIT:
        ogs_fatal("Not Implemented : MME_DETACH_TYPE_MME_EXPLICIT");
        ogs_assert_if_reached();
        break;

    /* HSS Explicit Detach, ie: Subscription Withdrawl Cancel Location
     *
     * TS23.401 - V16.10.0
     * Ch 5.3.8 Detach procedure
     * Ch 5.3.8.4 HSS-initiated Detach procedure
     */
    case MME_DETACH_TYPE_HSS_EXPLICIT:
        ogs_debug("Explicit HSS Detach");
        /*
         * Subscription withdrawal (Cancel Location) during an Attach that
         * is still deleting the sessions of the previous registration
         * (#5334):
         *
         *   UE               MME                          SGW      HSS
         *   |-- Attach ----->|                             |        |
         *   |                |-- Delete Session Request -->|        |
         *   |                |   (UPDATE_LOCATION or       |        |
         *   |                |    HANDLE_PDN_CONNECTIVITY) |        |
         *   |                |   attach_session_delete_pending = true
         *   |                |<----------- Cancel Location ---------|
         *   |<-- Detach -----|   nas_eps.type = DETACH_REQUEST_TO_UE
         *   |    Request     |                             |        |
         *   |                |<-- Delete Session Response -|        |
         *   |                |   last response: clear the flag and
         *   |                |   do not resume the Attach
         *
         * This function is called from mme_s6a_handle_clr(), or from
         * sgsap_handle_detach_ack() when the UE is also registered in a
         * VLR. In both cases the Attach has already requested deletion
         * of every session, so do not send a second request.
         *
         * A second NO_ACTION request for the same session would race with
         * the Attach request. If its response came first, it would remove
         * the session, and the Attach response would find no session and
         * return without clearing attach_session_delete_pending. Then
         * every later Attach would be released in prepare_s1_binding().
         *
         * Clearing the flag here instead would not work either. A new
         * Attach could then pass prepare_s1_binding() and delete the same
         * sessions again while the SGW is still deleting them.
         *
         * So keep the flag until the last Attach response. Its handler
         * clears the flag and resumes neither Update Location nor PDN
         * connectivity, because nas_eps.type is no longer ATTACH_REQUEST.
         */
        if (mme_ue->attach_session_delete_pending) {
            ogs_warn("[%s] Subscription withdrawn while deleting "
                    "old Attach sessions", mme_ue->imsi_bcd);
            break;
        }
        mme_gtp_send_delete_all_sessions(
                enb_ue, mme_ue, OGS_GTP_DELETE_NO_ACTION);
        break;

    /* MME Implicit Detach, ie: Lost Communication
     * TS23.401 - V16.10.0
     * Ch 5.3.8.3 MME-initiated Detach procedure (Without Step 1)
     */
    case MME_DETACH_TYPE_MME_IMPLICIT:
        ogs_warn("[%s] Implicit MME Detach", mme_ue->imsi_bcd);
        mme_gtp_send_delete_all_sessions(enb_ue, mme_ue,
            OGS_GTP_DELETE_SEND_RELEASE_WITH_UE_CONTEXT_REMOVE);

        if (!MME_SESSION_RELEASE_PENDING(mme_ue) &&
            mme_ue_xact_count(mme_ue, OGS_GTP_LOCAL_ORIGINATOR) ==
                xact_count) {
            enb_ue_t *enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
            if (enb_ue) {
                ogs_warn("[%s] UEContextReleaseCommand Sent", mme_ue->imsi_bcd);
                ogs_assert(OGS_OK ==
                    s1ap_send_ue_context_release_command(enb_ue,
                        S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
                        S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0));
            } else {
            /*
             * No S1 context exists (eNB UE context already gone).
             *
             * Historically, this path removed the UE context immediately.
             * That can free mme_ue while EMM FSM is still handling the timer
             * event, which may lead to invalid FSM transitions or assertions.
             *
             * Defer UE removal to EMM FSM by setting ue_context_will_remove.
             * The caller will transition to emm_state_ue_context_will_remove,
             * and the removal will be performed on state entry.
             */
                ogs_warn("[%s] No S1 Context - defer UE removal to FSM",
                    mme_ue->imsi_bcd);
                mme_ue->ue_context_will_remove = true;
            }
        }
        break;

    /* HSS Implicit Detach, ie: MME-UPDATE-PROCEDURE
     *
     * TS23.401 - V16.10.0
     * Ch 5.3.2 Attach procedure
     * Ch 5.3.2.1 E-UTRAN Initial Attach
     *
     * 9. The HSS sends Cancel Location (IMSI, Cancellation Type)
     * to the old MME. The old MME acknowledges with Cancel Location Ack (IMSI)
     * and removes the MM and bearer contexts. If the ULR-Flags indicates
     * "Initial-Attach-Indicator" and the HSS has the SGSN registration,
     * then the HSS sends Cancel Location (IMSI, Cancellation Type)
     * to the old SGSN. The Cancellation Type indicates the old MME/SGSN
     * to release the old Serving GW resource.
     */
    case MME_DETACH_TYPE_HSS_IMPLICIT:
        ogs_debug("Implicit HSS Detach");
        mme_gtp_send_delete_all_sessions(enb_ue, mme_ue,
            OGS_GTP_DELETE_SEND_RELEASE_WITH_UE_CONTEXT_REMOVE);
        break;

    default:
        ogs_fatal("    Invalid OGS_NAS_EPS TYPE[%d]", mme_ue->detach_type);
        ogs_assert_if_reached();
    }
}

/*
 * Called when the VLR acknowledges the SGs indication of a UE-initiated
 * Detach. EMM has already started deleting the sessions; this ACK only
 * releases Detach Accept when TS 29.118 5.5.2.2 requires the MME to wait.
 */
void mme_send_detach_accept_on_sgs_ack(mme_ue_t *mme_ue)
{
    int r;
    ogs_assert(mme_ue);

    /* EPS detach (TS 29.118 5.4.2.2) or switch off: nothing waits. */
    if (!mme_ue->sgs_detach_ack_pending) {
        ogs_info("[%s] SGs Detach ACK", mme_ue->imsi_bcd);
        return;
    }
    mme_ue->sgs_detach_ack_pending = false;

    /*
     * A new Attach can start while the ACK is late. Detach Accept would
     * then go to the new S1 connection and release it (#5331).
     */
    if (mme_ue->nas_eps.type != MME_EPS_TYPE_DETACH_REQUEST_FROM_UE) {
        ogs_warn("[%s] Ignore late SGs Detach ACK [NAS-Type:%d]",
                mme_ue->imsi_bcd, mme_ue->nas_eps.type);
        return;
    }

    /* The last Delete Session Response sends Detach Accept. */
    if (mme_ue->detach_session_delete_pending ||
        MME_SESSION_RELEASE_PENDING(mme_ue))
        return;

    r = nas_eps_send_detach_accept(mme_ue);
    if (r != OGS_OK)
        ogs_error("[%s] Cannot send Detach Accept [%d]",
                mme_ue->imsi_bcd, r);
}

void mme_send_delete_session_or_mme_ue_context_release(
        enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    int r, xact_count = 0;

    ogs_assert(mme_ue);
    ogs_assert(enb_ue);

    xact_count = mme_ue_xact_count(mme_ue, OGS_GTP_LOCAL_ORIGINATOR);

    mme_gtp_send_delete_all_sessions(enb_ue, mme_ue,
            OGS_GTP_DELETE_SEND_RELEASE_WITH_UE_CONTEXT_REMOVE);

    if (!MME_SESSION_RELEASE_PENDING(mme_ue) &&
        mme_ue_xact_count(mme_ue, OGS_GTP_LOCAL_ORIGINATOR) ==
            xact_count) {
        if (enb_ue) {
            r = s1ap_send_ue_context_release_command(enb_ue,
                    S1AP_Cause_PR_nas, S1AP_CauseNas_normal_release,
                    S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE, 0);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else {
            ogs_warn("[%s] No S1 Context", mme_ue->imsi_bcd);
        }
    }
}

void mme_send_release_access_bearer_or_ue_context_release(enb_ue_t *enb_ue)
{
    int r;
    mme_ue_t *mme_ue = NULL;
    ogs_assert(enb_ue);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (mme_ue) {
        ogs_debug("[%s] Release access bearer request", mme_ue->imsi_bcd);
        ogs_assert(OGS_OK ==
            mme_gtp_send_release_access_bearers_request(
                enb_ue, mme_ue,
                OGS_GTP_RELEASE_SEND_UE_CONTEXT_RELEASE_COMMAND));
    } else {
        ogs_debug("No UE Context");
        ogs_assert(enb_ue->relcause.group);
        r = s1ap_send_ue_context_release_command(enb_ue,
                enb_ue->relcause.group, enb_ue->relcause.cause,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
    }
}

/*
 * Complete a network-initiated bearer deactivation that the UE cannot
 * confirm: answer the SGW's Delete Bearer Request, then remove the bearer
 * here, or the whole PDN connection if it is the default bearer.
 *
 * The SGW and PGW delete the bearer whatever the answer, and they give up
 * waiting after their own retransmissions.  Keeping it in the MME leaves it
 * out of step: the UE's next Service Request lists the bearer in the Modify
 * Bearer Request, the SGW answers "Context not found", and the UE loses every
 * PDN connection.  This happens, for instance, when an IMS PDN connection is
 * handed over from E-UTRAN to WLAN and the UE, busy on WLAN, neither answers
 * paging nor the Deactivate EPS Bearer Context Request.
 *
 * TS 23.401 5.4.4.1 lets the MME deactivate the bearer locally.  The UE drops
 * it too, as no radio bearer is set up for it at its next Service Request
 * (TS 24.301 5.6.1.4), or from the EPS bearer context status at its next TAU.
 */
void mme_deactivate_bearer_locally(mme_bearer_t *bearer, uint8_t cause_value)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *default_bearer = NULL;

    ogs_assert(bearer);

    if (bearer->delete.xact_id >= OGS_MIN_POOL_ID &&
            bearer->delete.xact_id <= OGS_MAX_POOL_ID &&
            ogs_gtp_xact_find_by_id(bearer->delete.xact_id))
        ogs_expect(OGS_OK ==
            mme_gtp_send_delete_bearer_response(bearer, cause_value));

    sess = mme_sess_find_by_id(bearer->sess_id);
    if (sess)
        default_bearer = mme_default_bearer_in_sess(sess);

    if (sess && default_bearer && default_bearer->ebi == bearer->ebi)
        MME_SESS_CLEAR(sess);
    else
        mme_bearer_remove(bearer);
}

/*
 * The UE moved to ECM-IDLE: no Deactivate EPS Bearer Context Accept can come
 * any more for a deactivation in progress (the MME does not retransmit the
 * request, see TS 24.301 6.4.4.2 T3495), so complete it locally.
 */
void mme_deactivate_pending_bearers_locally(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL, *next_sess = NULL;
    mme_bearer_t *bearer = NULL, *next_bearer = NULL;
    bool is_default;

    ogs_assert(mme_ue);

    ogs_list_for_each_safe(&mme_ue->sess_list, next_sess, sess) {
        ogs_list_for_each_safe(&sess->bearer_list, next_bearer, bearer) {
            if (bearer->delete.xact_id < OGS_MIN_POOL_ID ||
                    bearer->delete.xact_id > OGS_MAX_POOL_ID)
                continue;

            ogs_warn("[%s] UE went idle during deactivation: "
                    "deactivate EBI[%d] locally", mme_ue->imsi_bcd,
                    bearer->ebi);
            is_default = mme_default_bearer_in_sess(sess) == bearer;
            mme_deactivate_bearer_locally(
                    bearer, OGS_GTP2_CAUSE_REQUEST_ACCEPTED);
            if (is_default)
                break; /* the session, with its other bearers, is gone */
        }
    }
}

void mme_send_after_paging(mme_ue_t *mme_ue, bool failed)
{
    int r;
    mme_bearer_t *bearer = NULL;

    ogs_assert(mme_ue);

    switch (mme_ue->paging.type) {
    case MME_PAGING_TYPE_DOWNLINK_DATA_NOTIFICATION:
        bearer = mme_bearer_find_by_id(
                OGS_POINTER_TO_UINT(mme_ue->paging.data));
        if (!bearer) {
            ogs_error("No Bearer [%d]", mme_ue->paging.type);
            goto cleanup;
        }

        if (failed == true) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_downlink_data_notification_ack(
                    bearer, OGS_GTP2_CAUSE_UNABLE_TO_PAGE_UE));
        } else {
            ogs_assert(OGS_OK ==
                mme_gtp_send_downlink_data_notification_ack(
                    bearer, OGS_GTP2_CAUSE_REQUEST_ACCEPTED));
        }
        break;
    case MME_PAGING_TYPE_CREATE_BEARER:
        bearer = mme_bearer_find_by_id(
                OGS_POINTER_TO_UINT(mme_ue->paging.data));
        if (!bearer) {
            ogs_error("No Bearer [%d]", mme_ue->paging.type);
            goto cleanup;
        }

        if (failed == true) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_create_bearer_response(
                    bearer, OGS_GTP2_CAUSE_UNABLE_TO_PAGE_UE));
        } else {
            r = nas_eps_send_activate_dedicated_bearer_context_request(bearer);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;
    case MME_PAGING_TYPE_UPDATE_BEARER: {
        ogs_gtp_xact_t *xact = NULL;

        bearer = mme_bearer_find_by_id(
                OGS_POINTER_TO_UINT(mme_ue->paging.data));
        if (!bearer) {
            ogs_error("No Bearer [%d]", mme_ue->paging.type);
            goto cleanup;
        }

        xact = mme_bearer_first_update_xact(bearer);
        if (!xact) {
            ogs_error("No Update Bearer transaction [EBI:%d]", bearer->ebi);
            goto cleanup;
        }
        if (failed == true) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_update_bearer_response(
                    bearer, xact, OGS_GTP2_CAUSE_UNABLE_TO_PAGE_UE));
        } else {
            /*
             * MME must wait for Modify Bearer Context Accept
             * before sending Update Bearer Response,
             * To check this, start a peer timer to check it.
             */
            ogs_timer_start(xact->tm_peer,
                    ogs_local_conf()->time.message.gtp.t3_response_duration);

            r = nas_eps_send_modify_bearer_context_request(bearer, xact);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;
    }
    case MME_PAGING_TYPE_DELETE_BEARER:
        bearer = mme_bearer_find_by_id(
                OGS_POINTER_TO_UINT(mme_ue->paging.data));
        if (!bearer) {
            ogs_error("No Bearer [%d]", mme_ue->paging.type);
            goto cleanup;
        }

        if (failed == true) {
            ogs_warn("[%s] Unable to page UE: deactivate EBI[%d] locally",
                    mme_ue->imsi_bcd, bearer->ebi);
            mme_deactivate_bearer_locally(
                    bearer, OGS_GTP2_CAUSE_UNABLE_TO_PAGE_UE);
        } else {
            /*
             * Use the NAS ESM cause carried across paging (stored when the
             * Delete Bearer Request was received). This preserves
             * "reactivation requested" for an ECM-IDLE UE so the (IMS) PDN
             * connection is re-established after paging. See
             * mme_s11_handle_delete_bearer_request().
             */
            r = nas_eps_send_deactivate_bearer_context_request(
                    bearer, mme_ue->paging.esm_cause);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;
    case MME_PAGING_TYPE_CS_CALL_SERVICE:
        if (failed == true) {
            ogs_assert(OGS_OK ==
                sgsap_send_paging_reject(
                    mme_ue, SGSAP_SGS_CAUSE_UE_UNREACHABLE));
        } else {
            /* Nothing */
        }
        break;
    case MME_PAGING_TYPE_SMS_SERVICE:
        if (failed == true) {
            ogs_assert(OGS_OK ==
                sgsap_send_paging_reject(
                    mme_ue, SGSAP_SGS_CAUSE_UE_UNREACHABLE));
        } else {
            ogs_assert(OGS_OK ==
                sgsap_send_service_request(
                    mme_ue, SGSAP_EMM_CONNECTED_MODE));
        }
        break;
    case MME_PAGING_TYPE_DETACH_TO_UE:
        if (failed == true) {
            /* Nothing */
            ogs_warn("MME-initiated Detach cannot be invoked");
        } else {
            r = nas_eps_send_detach_request(mme_ue);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            if (MME_CURRENT_P_TMSI_IS_AVAILABLE(mme_ue)) {
                ogs_assert(OGS_OK == sgsap_send_detach_indication(mme_ue));
            } else {
                enb_ue_t *enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
                if (enb_ue)
                    mme_send_delete_session_or_detach(enb_ue, mme_ue);
                else
                    ogs_error("ENB-S1 Context has already been removed");
            }
        }
        break;
    default:
        ogs_fatal("Invalid Paging Type[%d]", mme_ue->paging.type);
        ogs_assert_if_reached();
    }

cleanup:
    CLEAR_SERVICE_INDICATOR(mme_ue);
    MME_CLEAR_PAGING_INFO(mme_ue);
    /* the above will clear the failure flag, restore it if we failed */
    if (failed)
        mme_ue->paging.failed = true;
}

/* ----------------------------------------------------------------------
 * Function: mme_send_delete_session_or_tau_accept
 * ----------------------------------------------------------------------
 * - Check UE's EPS Bearer Context Status (BCS) regardless of active_flag
 *   against MME's sessions before sending TAU ACCEPT.
 * - If UE does not report the default bearer EBI, delete that session.
 * - Otherwise, send TAU ACCEPT immediately.
 * ---------------------------------------------------------------------- */
void mme_send_delete_session_or_tau_accept(enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    sgw_ue_t *sgw_ue = NULL;
    mme_sess_t *sess = NULL;
    mme_bearer_t *def = NULL;

    uint16_t mask;
    uint8_t ebi;
    int deleted = 0;

    ogs_assert(enb_ue);
    ogs_assert(mme_ue);

    mask = mme_ue->tracking_area_update_request_ebcs_value;

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        def = mme_default_bearer_in_sess(sess);
        if (!def) {
            ogs_warn("[%s] No default bearer; skip session", mme_ue->imsi_bcd);
            continue;
        }

        ebi = def->ebi;
        if (ebi > 15) {
            ogs_warn("[%s] Invalid EBI=%u; skip", mme_ue->imsi_bcd, ebi);
            continue;
        }

        /* If UE's BCS bit for this EBI is 0,
         * delete the session */
        if (!(mask & (1 << ebi))) {
            ogs_warn("[%s] BCS mismatch: UE missing EBI=%u",
                    mme_ue->imsi_bcd, ebi);
            sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
            ogs_assert(sgw_ue);

            GTP_COUNTER_INCREMENT(
                mme_ue, GTP_COUNTER_DELETE_SESSION_BY_TAU);

            mme_gtp_send_delete_session_request(
                enb_ue, sgw_ue, sess,
                OGS_GTP_DELETE_SEND_TAU_ACCEPT);

            deleted++;
        }
    }

    if (deleted > 0) {
        ogs_warn("[%s] Deleted %d session(s) due to BCS mismatch, "
                "active_flag=%d",
                mme_ue->imsi_bcd, deleted,
                mme_ue->nas_eps.update.active_flag);
    } else {
        /*
         * Choose S1AP procedure based on active_flag:
         *  - active_flag==1 : InitialContextSetup
         *  - active_flag==0 : DownlinkNASTransport
         */
        ogs_info("[%s] Send TAU accept(BCS match, active_flag=%d)",
                 mme_ue->imsi_bcd, mme_ue->nas_eps.update.active_flag);
        mme_send_tau_accept_and_check_release(enb_ue, mme_ue);
    }
}

void mme_send_tau_accept_and_check_release(enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    int r;

    ogs_assert(mme_ue);
    ogs_assert(enb_ue);

    /*
     * If BCS mismatch deleted all sessions, InitialContextSetup is impossible
     * (requires E-RABs). Fall back to DownlinkNASTransport to deliver TAU
     * Accept without bearer setup. The UE reported no bearers via BCS,
     * so it can re-establish PDN connectivity after TAU completes.
     */
    if (mme_ue->tracking_area_update_accept_proc ==
            S1AP_ProcedureCode_id_InitialContextSetup &&
            ogs_list_count(&mme_ue->sess_list) == 0) {
        ogs_warn("[%s] No sessions after BCS cleanup; "
                "downgrade InitialContextSetup to DownlinkNASTransport",
                mme_ue->imsi_bcd);
        mme_ue->tracking_area_update_accept_proc =
            S1AP_ProcedureCode_id_downlinkNASTransport;
    }

    r = nas_eps_send_tau_accept(mme_ue,
            mme_ue->tracking_area_update_accept_proc);
    if (r != OGS_OK) {
        ogs_error("[%s] Cannot send TAU Accept", mme_ue->imsi_bcd);
        /* The normal S1 release below assumes that TAU Accept was sent. */
        return;
    }

    /*
     * TS 24.301 Ch5.5.3.3
     * When active_flag is 0, check if the P-TMSI has been updated.
     * If the P-TMSI has changed, wait to receive the TAU Complete message
     * from the UE before sending the UEContextReleaseCommand.
     *
     * This ensures that the UE has acknowledged the new P-TMSI,
     * allowing the TAU procedure to complete successfully
     * and maintaining synchronization between the UE and the network.
     *
     * A pending GUTI also keeps the S1 connection, so that the UE can
     * acknowledge it with TAU Complete.
     */
    ogs_info("[%s] TAU done (sgsap_connected=%d, next_ptmsi=%u)",
         mme_ue->imsi_bcd,
         MME_SGSAP_IS_CONNECTED(mme_ue),
         (unsigned)mme_ue->next.p_tmsi);
    if (!mme_ue->nas_eps.update.active_flag &&
        !MME_NEXT_GUTI_IS_AVAILABLE(mme_ue) &&
        !MME_NEXT_P_TMSI_IS_AVAILABLE(mme_ue)) {
        enb_ue->relcause.group = S1AP_Cause_PR_nas;
        enb_ue->relcause.cause = S1AP_CauseNas_normal_release;

        ogs_info("[%s] release access bearer", mme_ue->imsi_bcd);

        mme_send_release_access_bearer_or_ue_context_release(enb_ue);
    }
}
