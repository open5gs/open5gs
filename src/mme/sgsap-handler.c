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

#include "sgsap-types.h"
#include "sgsap-build.h"
#include "sgsap-path.h"
#include "sgsap-handler.h"

#include "mme-sm.h"
#include "mme-context.h"
#include "mme-path.h"
#include "nas-path.h"
#include "s1ap-path.h"

void sgsap_handle_location_update_accept(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    int r;
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;
    ogs_nas_lai_t *lai = NULL;
    ogs_nas_mobile_identity_tmsi_t *nas_mobile_identity_tmsi = NULL;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_debug("[SGSAP] LOCATION-UPDATE-ACCEPT");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        goto error;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        case SGSAP_IE_LAI_TYPE:
            lai = iter->value;
            break;
        case SGSAP_IE_MOBILE_IDENTITY_TYPE:
            nas_mobile_identity_tmsi = iter->value;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi || !lai) {
        ogs_error("!nas_mobile_identity_imsi || !lai");
        goto error;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN");
        goto error;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {
        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP Location Update Accept");
            goto error;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("nas_mobile_identity_imsi->type == "
                "OGS_NAS_MOBILE_IDENTITY_IMSI");
        goto error;
    }

    if (!mme_ue) {
        ogs_error("!mme_ue");
        goto error;
    }

    /* TS 29.118 5.2.2.2.1: Ignore a response from the previous VLR. */
    if (!mme_ue->csmap || mme_ue->csmap->vlr != vlr) {
        ogs_warn("[%s] Ignoring Location Update Accept from VLR[%s]",
                mme_ue->imsi_bcd, ogs_sockaddr_to_string_static(vlr->sa_list));
        return;
    }

    enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
    if (!enb_ue) {
        ogs_error("!enb_ue");
        goto error;
    }

    ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);
    if (lai) {
        ogs_debug("    LAI[PLMN_ID:%06x,LAC:%d]",
                    ogs_plmn_id_hexdump(&lai->nas_plmn_id), lai->lac);
    }

    if (nas_mobile_identity_tmsi) {
        if (nas_mobile_identity_tmsi->type == OGS_NAS_MOBILE_IDENTITY_TMSI) {
            mme_ue_set_p_tmsi(mme_ue, nas_mobile_identity_tmsi);
        } else {
            ogs_error("Not supported Identity type[%d]",
                    nas_mobile_identity_tmsi->type);
            goto error;
        }
        ogs_debug("    P-TMSI[0x%08x]", mme_ue->next.p_tmsi);
    }

    if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST) {
        r = nas_eps_send_attach_accept(mme_ue);
        if (r != OGS_OK) {
            ogs_error("nas_eps_send_attach_accept() failed [%d]", r);
            goto error;
        }
    } else if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST) {
        if (mme_ue->nas_eps.update.active_flag) {

    /*
     * TS33.401
     * 7 Security procedures between UE and EPS access network elements
     * 7.2 Handling of user-related keys in E-UTRAN
     * 7.2.7 Key handling for the TAU procedure when registered in E-UTRAN
     *
     * If the "active flag" is set in the TAU request message or
     * the MME chooses to establish radio bearers when there is pending downlink
     * UP data or pending downlink signalling, radio bearers will be established
     * as part of the TAU procedure and a KeNB derivation is necessary.
     */
            ogs_kdf_kenb(mme_ue->kasme, mme_ue->ul_count.i32,
                    mme_ue->kenb);
            ogs_kdf_nh_enb(mme_ue->kasme, mme_ue->kenb, mme_ue->nh);
            mme_ue->nhcc = 1;

            ogs_info("[%s] KDF update(active_flag=1)", mme_ue->imsi_bcd);
        }

        /* check BCS regardless of active_flag */
        if (mme_ue->tracking_area_update_request_presencemask &
            OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST_EPS_BEARER_CONTEXT_STATUS_PRESENT) {
            ogs_info("[%s] LU accept + TAU accept(active_flag=%d, BCS)",
                mme_ue->imsi_bcd,
                mme_ue->nas_eps.update.active_flag);
            mme_send_delete_session_or_tau_accept(enb_ue, mme_ue);
        } else {
            ogs_info("[%s] LU accept + TAU accept(active_flag=%d, No BCS)",
                mme_ue->imsi_bcd,
                mme_ue->nas_eps.update.active_flag);
            mme_send_tau_accept_and_check_release(enb_ue, mme_ue);
        }
    } else {
        ogs_fatal("[%s] Invalid EPS-Type[%d]",
                mme_ue->imsi_bcd, mme_ue->nas_eps.type);
        ogs_assert_if_reached();
    }

    return;

error:
    /* Clang scan-build SA:
     * NULL pointer dereference: mme_ue=NULL if root=NULL. */
    if (!mme_ue) {
        ogs_error("!mme_ue");
        return;
    }
    enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
    if (!enb_ue) {
        ogs_error("ENB-S1 Context has already been removed");
        return;
    }

    if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST) {
        r = nas_eps_send_attach_reject(
                enb_ue, mme_ue,
                OGS_NAS_EMM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED,
                OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
        if (r != OGS_OK)
            ogs_error("nas_eps_send_attach_reject() failed [%d]", r);
    } else if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST) {
        r = nas_eps_send_tau_reject(
                enb_ue, mme_ue,
                OGS_NAS_EMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK);
        if (r != OGS_OK)
            ogs_error("nas_eps_send_tau_reject() failed [%d]", r);
    } else {
        ogs_fatal("[%s] Invalid EPS-Type[%d]",
                mme_ue->imsi_bcd, mme_ue->nas_eps.type);
        ogs_assert_if_reached();
    }
    mme_send_delete_session_or_mme_ue_context_release(enb_ue, mme_ue);
}

void sgsap_handle_location_update_reject(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    int r;
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;
    ogs_nas_emm_cause_t emm_cause = 0;
    ogs_nas_lai_t *lai = NULL;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_warn("[SGSAP] LOCATION-UPDATE-REJECT");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        goto error;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        case SGSAP_IE_LAI_TYPE:
            lai = iter->value;
            break;
        case SGSAP_IE_REJECT_CAUSE_TYPE:
            emm_cause = *((uint8_t*)(iter->value));
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi || !emm_cause) {
        ogs_error("!nas_mobile_identity_imsi || !emm_cause");
        goto error;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN");
        goto error;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {
        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP Location Update Reject");
            goto error;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("nas_mobile_identity_imsi->type == "
                    "OGS_NAS_MOBILE_IDENTITY_IMSI");
        goto error;
    }

    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    /* TS 29.118 5.2.2.2.1: Ignore a response from the previous VLR. */
    if (!mme_ue->csmap || mme_ue->csmap->vlr != vlr) {
        ogs_warn("[%s] Ignoring Location Update Reject from VLR[%s]",
                mme_ue->imsi_bcd, ogs_sockaddr_to_string_static(vlr->sa_list));
        return;
    }

    enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
    if (!enb_ue) {
        ogs_error("!enb_ue");
        goto error;
    }

    ogs_debug("    IMSI[%s] CAUSE[%d]", mme_ue->imsi_bcd, emm_cause);
    if (lai) {
        ogs_debug("    LAI[PLMN_ID:%06x,LAC:%d]",
                    ogs_plmn_id_hexdump(&lai->nas_plmn_id), lai->lac);
    }

    if (mme_ue->nas_eps.type == MME_EPS_TYPE_ATTACH_REQUEST) {
        r = nas_eps_send_attach_accept(mme_ue);
        if (r != OGS_OK) {
            ogs_error("nas_eps_send_attach_accept() failed [%d]", r);
            mme_send_delete_session_or_mme_ue_context_release(
                    enb_ue, mme_ue);
        }
    } else if (mme_ue->nas_eps.type == MME_EPS_TYPE_TAU_REQUEST) {
        if (mme_ue->nas_eps.update.active_flag) {
    /*
     * TS33.401
     * 7 Security procedures between UE and EPS access network elements
     * 7.2 Handling of user-related keys in E-UTRAN
     * 7.2.7 Key handling for the TAU procedure when registered in E-UTRAN
     *
     * If the "active flag" is set in the TAU request message or
     * the MME chooses to establish radio bearers when there is pending downlink
     * UP data or pending downlink signalling, radio bearers will be established
     * as part of the TAU procedure and a KeNB derivation is necessary.
     */
            ogs_kdf_kenb(mme_ue->kasme, mme_ue->ul_count.i32,
                    mme_ue->kenb);
            ogs_kdf_nh_enb(mme_ue->kasme, mme_ue->kenb, mme_ue->nh);
            mme_ue->nhcc = 1;

            ogs_info("[%s] KDF update(active_flag=1)", mme_ue->imsi_bcd);
        }

        /* check BCS regardless of active_flag */
        if (mme_ue->tracking_area_update_request_presencemask &
            OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST_EPS_BEARER_CONTEXT_STATUS_PRESENT) {
            ogs_info("[%s] LU reject + TAU accept(active_flag=%d, BCS)",
                mme_ue->imsi_bcd,
                mme_ue->nas_eps.update.active_flag);
            mme_send_delete_session_or_tau_accept(enb_ue, mme_ue);
        } else {
            ogs_info("[%s] LU reject + TAU accept(active_flag=%d, No BCS)",
                mme_ue->imsi_bcd,
                mme_ue->nas_eps.update.active_flag);
            mme_send_tau_accept_and_check_release(enb_ue, mme_ue);
        }
    } else {
        ogs_fatal("[%s] Invalid EPS-Type[%d]",
                mme_ue->imsi_bcd, mme_ue->nas_eps.type);
        ogs_assert_if_reached();
    }

    return;

error:
    ogs_error("Error processing SGsAP LU REJECT");
    return;
}

void sgsap_handle_alert_request(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;
    uint8_t sgs_cause = SGSAP_SGS_CAUSE_IMSI_UNKNOWN;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1] = {0, };

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_warn("[SGSAP] Rx ALERT-REQUEST");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        sgs_cause = SGSAP_SGS_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        goto alert_reject;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi) {
        ogs_error("No IMSI");
        sgs_cause = SGSAP_SGS_CAUSE_MISSING_MANDATORY_IE;
        goto alert_reject;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid IMSI len [%d]", nas_mobile_identity_imsi_len);
        sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
        goto alert_reject;
    }

    if (nas_mobile_identity_imsi->type != OGS_NAS_MOBILE_IDENTITY_IMSI) {
        ogs_error("nas_mobile_identity_imsi->type == "
                    "OGS_NAS_MOBILE_IDENTITY_IMSI");
        sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
        goto alert_reject;
    }

    if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
            nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
        ogs_error("Invalid IMSI in SGsAP Alert Request");
        sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
        goto alert_reject;
    }
    mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);

    if (!mme_ue) {
       ogs_error("No UE(mme-ue) context");
       sgs_cause = SGSAP_SGS_CAUSE_IMSI_UNKNOWN;
       goto alert_reject;
    }

    /* TODO: Set NEAF flag in UE */

    ogs_warn("[SGSAP] Tx ALERT-ACK");

    sgsap_send_to_vlr_with_sid(
        vlr,
        sgsap_build_alert_ack(mme_ue),
        0);
    return;

alert_reject:
    /*
     * sgsap_build_alert_reject() requires a complete IMSI IE. A malformed
     * request without one must not reach it with a NULL or short identity.
     */
    if (!nas_mobile_identity_imsi ||
            nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Ignore ALERT-REQUEST without a valid IMSI");
        return;
    }

    ogs_debug("[SGSAP] Tx ALERT-REJECT");
    ogs_debug("    IMSI[%s]", imsi_bcd);

    sgsap_send_to_vlr_with_sid(
        vlr,
        sgsap_build_alert_reject(
            nas_mobile_identity_imsi, nas_mobile_identity_imsi_len,
            sgs_cause),
        0);
    return;
}

void sgsap_handle_detach_ack(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    uint8_t type = 0;
    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    type = *(unsigned char *)(pkbuf->data);
    if (type == SGSAP_EPS_DETACH_ACK)
        ogs_debug("[SGSAP] EPS-DETACH-ACK");
    else if (type == SGSAP_IMSI_DETACH_ACK)
        ogs_debug("[SGSAP] IMSI-DETACH-ACK");
    else {
        ogs_error("Unknown type [%d]", type);
        return;
    }

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        return;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi) {
        ogs_error("No IMSI");
        return;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid IMSI len [%d]", nas_mobile_identity_imsi_len);
        return;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {
        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP Detach Ack");
            return;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("Unknown type [%d]", nas_mobile_identity_imsi->type);
        return;
    }

    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);

    switch (mme_ue->detach_type) {
    case MME_DETACH_TYPE_REQUEST_FROM_UE:
        /*
         * TS 23.272 5.3.1: a UE-initiated Detach continues as specified in
         * TS 23.401 while the MME informs the VLR. EMM has already started
         * deleting the sessions. Starting the deletion here would be too
         * late (#5331): a new Attach may have started in the meantime.
         *
         * Only SGsAP-IMSI-DETACH-ACK can release a waiting Detach Accept
         * (TS 29.118 5.5.2.2). An EPS-DETACH-ACK may be a late reply to
         * an earlier EPS detach of the same UE.
         */
        if (type == SGSAP_EPS_DETACH_ACK) {
            ogs_info("[%s] SGs EPS Detach ACK", mme_ue->imsi_bcd);
            break;
        }
        mme_send_detach_accept_on_sgs_ack(mme_ue);
        break;
    case MME_DETACH_TYPE_HSS_EXPLICIT:
    case MME_DETACH_TYPE_HSS_IMPLICIT:
    case MME_DETACH_TYPE_MME_IMPLICIT:
        enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
        if (enb_ue)
            mme_send_delete_session_or_detach(enb_ue, mme_ue);
        else
            ogs_error("ENB-S1 Context has already been removed");
        break;
    default:
        /* No Detach is waiting for this ACK. Passing it on would reach
         * ogs_assert_if_reached() in mme_send_delete_session_or_detach(). */
        ogs_warn("[%s] Ignore SGs Detach ACK [Detach-Type:%d]",
                mme_ue->imsi_bcd, mme_ue->detach_type);
        break;
    }
}

void sgsap_handle_paging_request(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    int r;
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;
    uint8_t sgs_cause = SGSAP_SGS_CAUSE_IMSI_UNKNOWN;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1] = { 0, };

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;
    ogs_nas_lai_t *lai = NULL;
    char vlr_name[SGSAP_IE_VLR_NAME_LEN] = { 0, };
    uint8_t *service_indicator = NULL;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_debug("[SGSAP] PAGING-REQUEST");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        return;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        case SGSAP_IE_VLR_NAME_TYPE:
            if (ogs_fqdn_parse(vlr_name, iter->value,
                ogs_min(iter->length, SGSAP_IE_VLR_NAME_LEN)) <= 0) {
                ogs_error("Invalid VLR-Name");
                sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
                /* The IMSI points into pkbuf, so it stays valid. */
                ogs_tlv_free_all(root);
                goto paging_reject;
            }
            break;
        case SGSAP_IE_LAI_TYPE:
            lai = iter->value;
            break;
        case SGSAP_IE_SERVICE_INDICATOR_TYPE:
            service_indicator = iter->value;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi) {
        ogs_error("No IMSI");
        sgs_cause = SGSAP_SGS_CAUSE_MISSING_MANDATORY_IE;
        goto paging_reject;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid IMSI len [%d]", nas_mobile_identity_imsi_len);
        sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
        goto paging_reject;
    }

    if (!service_indicator) {
        ogs_error("No Service indicator");
        sgs_cause = SGSAP_SGS_CAUSE_MISSING_MANDATORY_IE;
        goto paging_reject;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {

        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP Paging Request");
            sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
            goto paging_reject;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("Unknown type [%d]", nas_mobile_identity_imsi->type);
            sgs_cause = SGSAP_SGS_CAUSE_INVALID_MANDATORY_IE;
            goto paging_reject;
    }

    if (!mme_ue) {
        sgs_cause = SGSAP_SGS_CAUSE_IMSI_UNKNOWN;
        goto paging_reject;
    }

    /*
     * The UE is known, but no VLR serves its tracking area, so it has no
     * SGs association. The VLR can still page it, for example after the UE
     * left the area of that VLR (TS 29.118 5.1.3.1).
     */
    if (!mme_ue->csmap) {
        ogs_error("[%s] No VLR serves the UE", mme_ue->imsi_bcd);
        sgs_cause = SGSAP_SGS_CAUSE_IMSI_DETACHED_NON_EPS;
        goto paging_reject;
    }

    switch (*service_indicator) {
    case SGSAP_CS_CALL_SERVICE_INDICATOR:
    case SGSAP_SMS_SERVICE_INDICATOR:
        mme_ue->service_indicator = *service_indicator;
        break;
    default:
        /* 3GPP TS 29.118 9.4.17: Other vals "shall not be sent in this version
         * of the protocol. If received, shall be treated as '00000001'" */
        mme_ue->service_indicator = SGSAP_CS_CALL_SERVICE_INDICATOR;
        break;
    }

    ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);
    ogs_debug("    VLR_NAME[%s]", vlr_name);
    ogs_debug("    SERVICE_INDICATOR[%d]", mme_ue->service_indicator);

    if (lai) {
        ogs_debug("    LAI[PLMN_ID:%06x,LAC:%d]",
                    ogs_plmn_id_hexdump(&lai->nas_plmn_id), lai->lac);
    }

    if (ECM_IDLE(mme_ue)) {
        if (CS_CALL_SERVICE_INDICATOR(mme_ue)) {
            /* UE will respond Extended Service Request in CS CNDomain*/
            MME_STORE_PAGING_INFO(mme_ue,
                MME_PAGING_TYPE_CS_CALL_SERVICE, NULL);
            r = s1ap_send_paging(mme_ue, S1AP_CNDomain_cs);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else if (SMS_SERVICE_INDICATOR(mme_ue)) {
            /* UE will respond Service Request in PS CNDomain*/
            MME_STORE_PAGING_INFO(mme_ue,
                MME_PAGING_TYPE_SMS_SERVICE, NULL);
            r = s1ap_send_paging(mme_ue, S1AP_CNDomain_ps);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else {
            sgs_cause = SGSAP_SGS_CAUSE_MT_CS_FALLBACK_REJECT_BY_USER;
            goto paging_reject;
        }
    } else {
        MME_CLEAR_PAGING_INFO(mme_ue);
        if (CS_CALL_SERVICE_INDICATOR(mme_ue)) {
            r = nas_eps_send_cs_service_notification(mme_ue);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else if (SMS_SERVICE_INDICATOR(mme_ue)) {
            ogs_expect(OGS_OK ==
                sgsap_send_service_request(
                    mme_ue, SGSAP_EMM_CONNECTED_MODE));
        } else {
            sgs_cause = SGSAP_SGS_CAUSE_MT_CS_FALLBACK_REJECT_BY_USER;
            goto paging_reject;
        }
    }

    return;

paging_reject:
    /*
     * sgsap_build_paging_reject() requires a complete IMSI IE. A malformed
     * request without one must not reach it with a NULL or short identity.
     */
    if (!nas_mobile_identity_imsi ||
            nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Ignore PAGING-REQUEST without a valid IMSI");
        return;
    }

    ogs_debug("[SGSAP] PAGING-REJECT");
    ogs_debug("    IMSI[%s]", imsi_bcd);

    sgsap_send_to_vlr_with_sid(
        vlr,
        sgsap_build_paging_reject(
            nas_mobile_identity_imsi, nas_mobile_identity_imsi_len,
            sgs_cause),
        0);
}

void sgsap_handle_downlink_unitdata(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    int r;
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;
    uint8_t *nas_message_container_buffer = NULL;
    uint8_t nas_message_container_length = 0;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_debug("[SGSAP] DOWNLINK-UNITDATA");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        return;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        case SGSAP_IE_NAS_MESSAGE_CONTAINER_TYPE:
            nas_message_container_buffer = iter->value;
            nas_message_container_length = iter->length;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    /* Received IEs are peer input, not internal invariants. Validate
     * the size before reading the identity type or converting digits. */
    if (!nas_mobile_identity_imsi) {
        ogs_error("Missing SGsAP IMSI");
        return;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid SGsAP IMSI length [%d], expected [%d]",
                nas_mobile_identity_imsi_len, SGSAP_IE_IMSI_LEN);
        return;
    }
    if (nas_mobile_identity_imsi->type != OGS_NAS_MOBILE_IDENTITY_IMSI) {
        ogs_error("Invalid SGsAP identity type [%d], expected [%d]",
                nas_mobile_identity_imsi->type, OGS_NAS_MOBILE_IDENTITY_IMSI);
        return;
    }
    if (!nas_message_container_buffer) {
        ogs_error("Missing SGsAP NAS message container");
        return;
    }
    if (!nas_message_container_length) {
        ogs_error("Empty SGsAP NAS message container");
        return;
    }
    if (nas_message_container_length > OGS_NAS_MAX_MESSAGE_CONTAINER_LEN) {
        ogs_error("Invalid SGsAP NAS message container length [%d], "
                "max [%d]", nas_message_container_length,
                OGS_NAS_MAX_MESSAGE_CONTAINER_LEN);
        return;
    }

    if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
            nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
        ogs_error("Invalid IMSI in SGsAP Downlink Unitdata");
        return;
    }
    mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);

    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);
    ogs_log_hexdump(OGS_LOG_DEBUG,
            nas_message_container_buffer,
            nas_message_container_length);

    r = nas_eps_send_downlink_nas_transport(mme_ue,
            nas_message_container_buffer, nas_message_container_length);
    if (r != OGS_OK)
        ogs_error("nas_eps_send_downlink_nas_transport() failed [%d]", r);
}

void sgsap_handle_reset_indication(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    ogs_debug("[SGSAP] RESET-INDICATION");

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_expect(OGS_OK == sgsap_send_reset_ack(vlr));
}

void sgsap_handle_release_request(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_debug("[SGSAP] RELEASE-REQUEST");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        return;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi) {
        ogs_error("No IMSI");
        return;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid IMSI len [%d]", nas_mobile_identity_imsi_len);
        return;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {

        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP Release Request");
            return;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("Unknown type [%d]", nas_mobile_identity_imsi->type);
        return;
    }

    if (mme_ue)
        ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);
    else
        ogs_warn("Unknown IMSI[%s]", imsi_bcd);

}

void sgsap_handle_mm_information_request(mme_vlr_t *vlr, ogs_pkbuf_t *pkbuf)
{
    ogs_tlv_t *root = NULL, *iter = NULL;
    mme_ue_t *mme_ue = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];

    ogs_nas_mobile_identity_imsi_t *nas_mobile_identity_imsi = NULL;
    int nas_mobile_identity_imsi_len = 0;

    ogs_assert(vlr);
    ogs_assert(pkbuf);

    ogs_debug("[SGSAP] MM-INFORMATION-REQUEST(DISCARD by OPTION2)");

    ogs_pkbuf_pull(pkbuf, 1);

    root = ogs_tlv_parse_block(pkbuf->len, pkbuf->data, OGS_TLV_MODE_T1_L1);
    if (!root) {
        ogs_error("ogs_tlv_parse_block() failed");
        return;
    }

    iter = root;
    while (iter) {
        switch (iter->type) {
        case SGSAP_IE_IMSI_TYPE:
            nas_mobile_identity_imsi = iter->value;
            nas_mobile_identity_imsi_len = iter->length;
            break;
        case SGSAP_IE_MM_INFORMATION_TYPE:
            /* TODO */
            break;
        default:
            ogs_warn("Invalid Type [%d]", iter->type);
            break;
        }
        iter = iter->next;
    }

    ogs_tlv_free_all(root);

    if (!nas_mobile_identity_imsi) {
        ogs_error("No IMSI");
        return;
    }
    if (nas_mobile_identity_imsi_len != SGSAP_IE_IMSI_LEN) {
        ogs_error("Invalid IMSI len [%d]", nas_mobile_identity_imsi_len);
        return;
    }

    if (nas_mobile_identity_imsi->type == OGS_NAS_MOBILE_IDENTITY_IMSI) {

        if (ogs_nas_eps_imsi_to_bcd(nas_mobile_identity_imsi,
                nas_mobile_identity_imsi_len, imsi_bcd) != OGS_OK) {
            ogs_error("Invalid IMSI in SGsAP MM Information Request");
            return;
        }
        mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
    } else {
        ogs_error("Unknown type [%d]", nas_mobile_identity_imsi->type);
        return;
    }

    if (mme_ue)
        ogs_debug("    IMSI[%s]", mme_ue->imsi_bcd);
    else
        ogs_warn("Unknown IMSI[%s]", imsi_bcd);
}
