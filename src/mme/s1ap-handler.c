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

#include "mme-event.h"
#include "mme-timer.h"

#include "s1ap-path.h"
#include "nas-path.h"
#include "mme-fd-path.h"
#include "mme-gtp-path.h"
#include "sgsap-types.h"
#include "sgsap-path.h"

#include "mme-s11-build.h"
#include "s1ap-build.h"
#include "s1ap-handler.h"

#include "mme-path.h"
#include "mme-sm.h"

static bool enb_plmn_id_is_foreign(const ogs_eps_tai_t *tai_list, int num_of_tai)
{
    int i, j, k;

    for (i = 0; i < mme_self()->num_of_served_gummei; i++) {
        for (j = 0; j < mme_self()->served_gummei[i].num_of_plmn_id; j++) {
            for (k = 0; k < num_of_tai; k++) {
                if (memcmp(&mme_self()->served_gummei[i].plmn_id[j],
                            &tai_list[k].plmn_id,
                            OGS_PLMN_ID_LEN) == 0)
                    return false;
            }
        }
    }

    return true;
}

static enb_ue_t *s1ap_find_enb_ue_by_message_ue_ids(
        mme_enb_t *enb, S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID,
        S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID)
{
    int r;
    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%ld]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    enb_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    if (enb_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)enb_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    if (enb_ue->enb_ue_s1ap_id != *ENB_UE_S1AP_ID) {
        ogs_error("Invalid ENB_UE_S1AP_ID[%lld] for "
                "MME_UE_S1AP_ID[%lld] [expected:%u]",
                (long long)*ENB_UE_S1AP_ID,
                (long long)*MME_UE_S1AP_ID,
                enb_ue->enb_ue_s1ap_id);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    return enb_ue;
}

static bool enb_has_served_tai(ogs_eps_tai_t *tai_list, int num_of_tai)
{
    int i, index;

    for (i = 0; i < num_of_tai; i++) {
        index = mme_find_served_tai(&tai_list[i]);
        if (index < 0)
            continue;

        ogs_debug("    SERVED_TAI_INDEX[%d]", index);
        return true;
    }

    return false;
}

static int parse_supported_tas(
        const S1AP_SupportedTAs_t *SupportedTAs, ogs_eps_tai_t *tai_list)
{
    int i, j, num_of_tai = 0;

    for (i = 0;
            i < OGS_ASN_LIST_COUNT(SupportedTAs) &&
            num_of_tai < OGS_MAX_NUM_OF_SUPPORTED_TA;
            i++) {
        S1AP_SupportedTAs_Item_t *SupportedTAs_Item = NULL;
        S1AP_TAC_t *tAC = NULL;

        SupportedTAs_Item = OGS_ASN_LIST_GET(SupportedTAs, i);
        ogs_assert(SupportedTAs_Item);
        tAC = &SupportedTAs_Item->tAC;
        ogs_assert(tAC);

        if (!SupportedTAs_Item->broadcastPLMNs) {
            ogs_error("No SupportedTAs_Item->broadcastPLMNs");
            return OGS_ERROR;
        }

        for (j = 0; j < OGS_ASN_LIST_COUNT(
                    SupportedTAs_Item->broadcastPLMNs); j++) {
            S1AP_PLMNidentity_t *pLMNidentity = NULL;
            ogs_eps_tai_t *tai;

            pLMNidentity =
                OGS_ASN_LIST_GET(SupportedTAs_Item->broadcastPLMNs, j);
            ogs_assert(pLMNidentity);

            if (num_of_tai >= OGS_MAX_NUM_OF_SUPPORTED_TA) {
                ogs_error("Too many supported TAIs (maximum %d)",
                        OGS_MAX_NUM_OF_SUPPORTED_TA);
                break;
            }

            if (tAC->size != sizeof(uint16_t)) {
                ogs_error("Invalid tAC size = %d (expected %d)",
                        (int)tAC->size, (int)sizeof(uint16_t));
                return OGS_ERROR;
            }

            if (pLMNidentity->size != sizeof(ogs_plmn_id_t)) {
                ogs_error("Invalid pLMNidentity size = %d (expected %d)",
                        (int)pLMNidentity->size,
                        (int)sizeof(ogs_plmn_id_t));
                return OGS_ERROR;
            }

            tai = &tai_list[num_of_tai++];
            memcpy(&tai->tac, tAC->buf, sizeof(tai->tac));
            tai->tac = be16toh(tai->tac);
            memcpy(&tai->plmn_id, pLMNidentity->buf, sizeof(tai->plmn_id));
            ogs_debug("    PLMN_ID[MCC:%d MNC:%d] TAC[%d]",
                    ogs_plmn_id_mcc(&tai->plmn_id),
                    ogs_plmn_id_mnc(&tai->plmn_id), tai->tac);
        }
    }

    return num_of_tai;
}

void s1ap_handle_s1_setup_request(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;
    ogs_eps_tai_t tai_list[OGS_MAX_NUM_OF_SUPPORTED_TA];
    int num_of_tai = 0;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_S1SetupRequest_t *S1SetupRequest = NULL;

    S1AP_S1SetupRequestIEs_t *ie = NULL;
    S1AP_Global_ENB_ID_t *Global_ENB_ID = NULL;
    S1AP_SupportedTAs_t *SupportedTAs = NULL;
    S1AP_PagingDRX_t *PagingDRX = NULL;
    S1AP_ENBname_t *ENBname = NULL;

    uint32_t enb_id;
    S1AP_Cause_PR failure_group = S1AP_Cause_PR_protocol;
    long failure_cause = S1AP_CauseProtocol_semantic_error;
    S1AP_CriticalityDiagnostics_t *diagnostics = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    S1SetupRequest = initiatingMessage->value.choice.S1SetupRequest;
    ogs_assert(S1SetupRequest);

    ogs_debug("S1SetupRequest");

    for (i = 0; i < OGS_ASN_LIST_COUNT(S1SetupRequest->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(S1SetupRequest->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_Global_ENB_ID:
            Global_ENB_ID = ie->value.choice.Global_ENB_ID;
            break;
        case S1AP_ProtocolIE_ID_id_SupportedTAs:
            SupportedTAs = ie->value.choice.SupportedTAs;
            break;
        case S1AP_ProtocolIE_ID_id_DefaultPagingDRX:
            PagingDRX = ie->value.choice.PagingDRX;
            break;
        case S1AP_ProtocolIE_ID_id_eNBname:
            ENBname = ie->value.choice.ENBname;
            break;
        default:
            break;
        }
    }

    if (!Global_ENB_ID) {
        ogs_error("No Global_ENB_ID");
        goto respond;
    }

    if (!Global_ENB_ID->eNB_ID) {
        ogs_error("No Global_ENB_ID->eNB_ID");
        goto respond;
    }

    if (Global_ENB_ID->pLMNidentity.size != sizeof(enb->plmn_id)) {
        ogs_error("Invalid PLMNIdentity size = %d (expected %d)",
                (int)Global_ENB_ID->pLMNidentity.size,
                (int)sizeof(enb->plmn_id));
        goto respond;
    }

    if (!SupportedTAs) {
        ogs_error("No SupportedTAs");
        /* TS 36.413 10.3.5: report the missing "reject" IE */
        diagnostics = ogs_s1ap_build_criticality_diagnostics(
                NULL, S1AP_ProtocolIE_ID_id_SupportedTAs);
        goto respond;
    }

    if (ogs_s1ap_ENB_ID_to_uint32(
                Global_ENB_ID->eNB_ID, &enb_id) != OGS_OK) {
        ogs_error("Invalid or unsupported Global_ENB_ID->eNB_ID");
        goto respond;
    }
    ogs_debug("    IP[%s] ENB_ID[%d]", OGS_ADDR(enb->sctp.addr, buf), enb_id);

    if (PagingDRX)
        ogs_debug("    PagingDRX[%ld]", *PagingDRX);

    num_of_tai = parse_supported_tas(SupportedTAs, tai_list);
    if (num_of_tai < 0)
        goto respond;

    if (mme_self()->num_of_setup_enb >= ogs_global_conf()->max.peer) {
        ogs_warn("S1-Setup failure: configured eNB limit reached");
        failure_group = S1AP_Cause_PR_misc;
        failure_cause = S1AP_CauseMisc_unspecified;
    } else if (enb_plmn_id_is_foreign(tai_list, num_of_tai)) {
        /* TS 36.413 8.7.3.4 */
        ogs_warn("S1-Setup failure: no advertised PLMN is served");
        failure_group = S1AP_Cause_PR_misc;
        failure_cause = S1AP_CauseMisc_unknown_PLMN;
    } else if (!enb_has_served_tai(tai_list, num_of_tai)) {
        ogs_warn("S1-Setup failure: no advertised TAI matches mme.tai");
        failure_group = S1AP_Cause_PR_misc;
        failure_cause = S1AP_CauseMisc_unknown_PLMN;
    } else {
        failure_group = S1AP_Cause_PR_NOTHING;
    }

respond:
    if (failure_group == S1AP_Cause_PR_NOTHING) {
        /* Preserve the accepted eNB configuration if a repeat S1 Setup fails. */
        memcpy(&enb->plmn_id,
                Global_ENB_ID->pLMNidentity.buf, sizeof(enb->plmn_id));
        ogs_debug("    PLMN_ID[MCC:%d MNC:%d]",
                ogs_plmn_id_mcc(&enb->plmn_id), ogs_plmn_id_mnc(&enb->plmn_id));

        memcpy(enb->supported_ta_list, tai_list, num_of_tai * sizeof(*tai_list));
        enb->num_of_supported_ta_list = num_of_tai;

        /* Capture the optional eNBname IE (PrintableString) into the eNB
         * context.  Truncated to fit enb_name[] less the NUL.  Used by
         * the /enb-info JSON dumper so external monitors can show a
         * friendly identifier alongside the SCTP peer address. */
        enb->enb_name[0] = '\0';
        if (ENBname && ENBname->buf && ENBname->size > 0) {
            size_t copy_len = (size_t)ENBname->size;
            if (copy_len >= sizeof(enb->enb_name))
                copy_len = sizeof(enb->enb_name) - 1;
            memcpy(enb->enb_name, ENBname->buf, copy_len);
            enb->enb_name[copy_len] = '\0';
        }

        mme_enb_set_enb_id(enb, enb_id);
        /* Numeric IDs alone cannot distinguish macro and home eNB IDs. */
        enb->enb_id_type = Global_ENB_ID->eNB_ID->present;
        mme_enb_mark_setup_complete(enb);
        r = s1ap_send_s1_setup_response(enb);
    } else {
        r = s1ap_send_s1_setup_failure(
                enb, failure_group, failure_cause, diagnostics);
    }
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
}

void s1ap_handle_enb_configuration_update(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r;
    S1AP_Cause_PR group = S1AP_Cause_PR_protocol;
    long cause = S1AP_CauseProtocol_semantic_error;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_ENBConfigurationUpdate_t *ENBConfigurationUpdate = NULL;

    S1AP_ENBConfigurationUpdateIEs_t *ie = NULL;
    S1AP_SupportedTAs_t *SupportedTAs = NULL;
    S1AP_PagingDRX_t *PagingDRX = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    ENBConfigurationUpdate =
        initiatingMessage->value.choice.ENBConfigurationUpdate;
    ogs_assert(ENBConfigurationUpdate);

    ogs_debug("ENBConfigurationUpdate");

    for (i = 0; i < OGS_ASN_LIST_COUNT(ENBConfigurationUpdate->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(ENBConfigurationUpdate->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_SupportedTAs:
            SupportedTAs = ie->value.choice.SupportedTAs;
            break;
        case S1AP_ProtocolIE_ID_id_DefaultPagingDRX:
            PagingDRX = ie->value.choice.PagingDRX;
            break;
        default:
            break;
        }
    }

    /* Parse Supported TA */
    if (SupportedTAs) {
        ogs_eps_tai_t tai_list[OGS_MAX_NUM_OF_SUPPORTED_TA];
        int num_of_tai;

        num_of_tai = parse_supported_tas(SupportedTAs, tai_list);
        if (num_of_tai < 0)
            goto reject;

        /*
         * TS36.413
         * Section 8.7.3.4 Abnormal Conditions
         *
         * If the eNB initiates the procedure by sending a S1 SETUP REQUEST
         * message including the PLMN Identity IEs and none of the PLMNs
         * provided by the eNB is identified by the MME, then the MME shall
         * reject the eNB S1 Setup Request procedure with the appropriate cause
         * value, e.g., “Unknown PLMN”.
         */
        if (enb_plmn_id_is_foreign(tai_list, num_of_tai)) {
            ogs_warn("ENB-Configuration-Update failure: "
                    "no advertised PLMN is served");
            group = S1AP_Cause_PR_misc;
            cause = S1AP_CauseMisc_unknown_PLMN;
            goto reject;
        }

        if (!enb_has_served_tai(tai_list, num_of_tai)) {
            ogs_warn("ENB-Configuration-Update failure: "
                    "no advertised TAI matches mme.tai");
            group = S1AP_Cause_PR_misc;
            cause = S1AP_CauseMisc_unknown_PLMN;
            goto reject;
        }

        /* A rejected update must preserve the previous Supported TAs. */
        memcpy(enb->supported_ta_list, tai_list,
                num_of_tai * sizeof(*tai_list));
        enb->num_of_supported_ta_list = num_of_tai;
    }

    if (PagingDRX)
        ogs_debug("    PagingDRX[%ld]", *PagingDRX);

    r = s1ap_send_enb_configuration_update_ack(enb);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
    return;

reject:
    r = s1ap_send_enb_configuration_update_failure(enb, group, cause);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
}

void s1ap_handle_initial_ue_message(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r;
    char buf[OGS_ADDRSTRLEN];

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_InitialUEMessage_t *InitialUEMessage = NULL;

    S1AP_InitialUEMessage_IEs_t *ie = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_NAS_PDU_t *NAS_PDU = NULL;
    S1AP_TAI_t *TAI = NULL;
    S1AP_EUTRAN_CGI_t *EUTRAN_CGI = NULL;
    S1AP_S_TMSI_t *S_TMSI = NULL;

    S1AP_PLMNidentity_t *pLMNidentity = NULL;
    S1AP_TAC_t *tAC = NULL;
    S1AP_CellIdentity_t *cell_ID = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue_from_stmsi = NULL;
    bool enb_ue_new = false;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    InitialUEMessage = initiatingMessage->value.choice.InitialUEMessage;
    ogs_assert(InitialUEMessage);

    ogs_info("InitialUEMessage");

    for (i = 0; i < OGS_ASN_LIST_COUNT(InitialUEMessage->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(InitialUEMessage->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_NAS_PDU:
            NAS_PDU = ie->value.choice.NAS_PDU;
            break;
        case S1AP_ProtocolIE_ID_id_TAI:
            TAI = ie->value.choice.TAI;
            break;
        case S1AP_ProtocolIE_ID_id_EUTRAN_CGI:
            EUTRAN_CGI = ie->value.choice.EUTRAN_CGI;
            break;
        case S1AP_ProtocolIE_ID_id_S_TMSI:
            S_TMSI = ie->value.choice.S_TMSI;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    enb_ue = enb_ue_find_by_enb_ue_s1ap_id(enb, *ENB_UE_S1AP_ID);
    if (!enb_ue) {
        enb_ue = enb_ue_add(enb, *ENB_UE_S1AP_ID);
        if (enb_ue == NULL) {
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_misc,
                    S1AP_CauseMisc_control_processing_overload);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        /* This enb_ue was newly allocated by this InitialUEMessage.
         * If a subsequent mandatory-IE validation fails below, it must be
         * released before returning; otherwise a malformed InitialUEMessage
         * can exhaust enb_ue_pool. An already-existing enb_ue (the 'else'
         * branch) is NOT removed, so a legitimate active context is never
         * torn down by a malformed/duplicated message. */
        enb_ue_new = true;

        /*
         * Issue #5217
         *
         * The S1AP S-TMSI is only a lookup hint. Leave the serving S1
         * connection in place until NAS decides whether to reuse the UE context.
         *
         * SERVICE REQUEST has no identity of its own, so NAS uses this hint
         * to find the UE whose keys check the short MAC.
         */
        if (S_TMSI) {
            served_gummei_t *served_gummei = &mme_self()->served_gummei[0];
            ogs_nas_eps_guti_t nas_guti;
            memset(&nas_guti, 0, sizeof(ogs_nas_eps_guti_t));

            /* Use the first configured plmn_id and mme group id */
            ogs_nas_from_plmn_id(&nas_guti.nas_plmn_id,
                    &served_gummei->plmn_id[0]);
            nas_guti.mme_gid = served_gummei->mme_gid[0];

            /* size must be 1 */
            if (S_TMSI->mMEC.size != 1) {
                ogs_error("Invalid S_TMSI->mMEC.size = %d (expected 1)",
                        (int)S_TMSI->mMEC.size);
                r = s1ap_send_error_indication1(
                        enb_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                if (enb_ue_new) enb_ue_remove(enb_ue);
                return;
            }
            memcpy(&nas_guti.mme_code, S_TMSI->mMEC.buf, S_TMSI->mMEC.size);
            /* size must be 4 */
            if (S_TMSI->m_TMSI.size != 4) {
                ogs_error("Invalid S_TMSI->m_TMSI.size = %d (expected 4)",
                        (int)S_TMSI->m_TMSI.size);
                r = s1ap_send_error_indication1(
                        enb_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                if (enb_ue_new) enb_ue_remove(enb_ue);
                return;
            }
            memcpy(&nas_guti.m_tmsi, S_TMSI->m_TMSI.buf, S_TMSI->m_TMSI.size);
            nas_guti.m_tmsi = be32toh(nas_guti.m_tmsi);

            mme_ue_from_stmsi = mme_ue_find_by_guti(&nas_guti);
            if (!mme_ue_from_stmsi) {
                ogs_info("Unknown UE by S_TMSI[G:%d,C:%d,M_TMSI:0x%x]",
                        nas_guti.mme_gid, nas_guti.mme_code, nas_guti.m_tmsi);
            } else {
                ogs_info("    S_TMSI[G:%d,C:%d,M_TMSI:0x%x] IMSI:[%s]",
                        mme_ue_from_stmsi->current.guti.mme_gid,
                        mme_ue_from_stmsi->current.guti.mme_code,
                        mme_ue_from_stmsi->current.guti.m_tmsi,
                        MME_UE_HAVE_IMSI(mme_ue_from_stmsi)
                            ? mme_ue_from_stmsi->imsi_bcd : "Unknown");
            }
        }
    } else {
        mme_ue_t *mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
        ogs_error("Known UE ENB_UE_S1AP_ID[%d] [%p:%p]",
                (int)*ENB_UE_S1AP_ID, enb_ue, mme_ue);
        if (mme_ue) {
            ogs_error("    S_TMSI[G:%d,C:%d,M_TMSI:0x%x] IMSI:[%s]",
                mme_ue->current.guti.mme_gid,
                mme_ue->current.guti.mme_code,
                mme_ue->current.guti.m_tmsi,
                MME_UE_HAVE_IMSI(mme_ue) ? mme_ue->imsi_bcd : "Unknown");
        }
    }

    if (!NAS_PDU) {
        ogs_error("No NAS_PDU");
        /* TS 36.413 10.3.5: report the missing "reject" IE */
        r = s1ap_send_error_indication_with_diagnostics(
                enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error,
                ogs_s1ap_build_criticality_diagnostics(
                    initiatingMessage, S1AP_ProtocolIE_ID_id_NAS_PDU));
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }

    if (!TAI) {
        ogs_error("No TAI");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }

    if (!EUTRAN_CGI) {
        ogs_error("No EUTRAN_CGI");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.tai.plmn_id));
        r = s1ap_send_error_indication1(
                enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(enb_ue->saved.tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(enb_ue->saved.tai.tac));
        r = s1ap_send_error_indication1(
                enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }
    memcpy(&enb_ue->saved.tai.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.tai.plmn_id));
    memcpy(&enb_ue->saved.tai.tac, tAC->buf, sizeof(enb_ue->saved.tai.tac));
    enb_ue->saved.tai.tac = be16toh(enb_ue->saved.tai.tac);

    pLMNidentity = &EUTRAN_CGI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.e_cgi.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.e_cgi.plmn_id));
        r = s1ap_send_error_indication1(
                enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }
    cell_ID = &EUTRAN_CGI->cell_ID;
    if (cell_ID->size != sizeof(enb_ue->saved.e_cgi.cell_id)) {
        ogs_error("Invalid cell_ID->size = %d (expected %d)",
                (int)cell_ID->size,
                (int)sizeof(enb_ue->saved.e_cgi.cell_id));
        r = s1ap_send_error_indication1(
                enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        if (enb_ue_new) enb_ue_remove(enb_ue);
        return;
    }

    memcpy(&enb_ue->saved.e_cgi.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.e_cgi.plmn_id));
    memcpy(&enb_ue->saved.e_cgi.cell_id, cell_ID->buf,
            sizeof(enb_ue->saved.e_cgi.cell_id));
    enb_ue->saved.e_cgi.cell_id = (be32toh(enb_ue->saved.e_cgi.cell_id) >> 4);

    ogs_info("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d] TAC[%d] CellID[0x%x]",
        enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id,
        enb_ue->saved.tai.tac, enb_ue->saved.e_cgi.cell_id);

    if (s1ap_send_to_nas(enb_ue,
                S1AP_ProcedureCode_id_initialUEMessage, NAS_PDU,
                mme_ue_from_stmsi) != OGS_OK) {
        if (enb_ue_new) enb_ue_remove(enb_ue);
    }
}

void s1ap_handle_uplink_nas_transport(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_UplinkNASTransport_t *UplinkNASTransport = NULL;

    S1AP_UplinkNASTransport_IEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_NAS_PDU_t *NAS_PDU = NULL;
    S1AP_EUTRAN_CGI_t *EUTRAN_CGI = NULL;
    S1AP_TAI_t *TAI = NULL;

    S1AP_PLMNidentity_t *pLMNidentity = NULL;
    S1AP_TAC_t *tAC = NULL;
    S1AP_CellIdentity_t *cell_ID = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_eps_tai_t tai;
    int served_tai_index = 0;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    UplinkNASTransport = initiatingMessage->value.choice.UplinkNASTransport;
    ogs_assert(UplinkNASTransport);

    ogs_debug("UplinkNASTransport");

    for (i = 0; i < OGS_ASN_LIST_COUNT(UplinkNASTransport->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UplinkNASTransport->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_NAS_PDU:
            NAS_PDU = ie->value.choice.NAS_PDU;
            break;
        case S1AP_ProtocolIE_ID_id_EUTRAN_CGI:
            EUTRAN_CGI = ie->value.choice.EUTRAN_CGI;
            break;
        case S1AP_ProtocolIE_ID_id_TAI:
            TAI = ie->value.choice.TAI;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    /*
     * Stale S1 context. Dominant trigger: HOLDING_S1_CONTEXT clears
     * enb_ue->mme_ue_id when a newer S1-connection arrives for the same
     * NAS UE (mme_ue); the held enb_ue stays in the pool until
     * CLEAR_S1_CONTEXT sends UEContextReleaseCommand after authentication
     * completes on the new connection (per TS 23.401 §5.3.4.4 / mirrors
     * TS 23.502 §4.2.6 for 5G: "after successfully authenticating the
     * UE, the [MME/AMF] releases the old NAS signalling connection").
     *
     * If the eNB sends a stale UplinkNASTransport on the held IDs during
     * that window, send UEContextReleaseCommand here so the eNB can
     * promptly release its end of the stale RAN context. We do NOT
     * forward the held NAS message to the NAS layer - the UE has
     * abandoned this radio link, and replaying an old NAS message
     * through the EMM state machine could re-associate the held enb_ue
     * with the live mme_ue and cause responses to be sent on the wrong
     * S1 connection. The t_s1_holding timer guarantees local cleanup
     * even if the eNB does not respond.
     *
     * Mirrors the AMF NGAP handling in ngap_handle_uplink_nas_transport().
     */
    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        ogs_error("UplinkNASTransport on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!NAS_PDU) {
        ogs_error("No NAS_PDU");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!EUTRAN_CGI) {
        ogs_error("No EUTRAN_CGI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TAI) {
        ogs_error("No TAI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(tai.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(tai.tac));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&tai.plmn_id, pLMNidentity->buf, sizeof(tai.plmn_id));
    memcpy(&tai.tac, tAC->buf, sizeof(tai.tac));
    tai.tac = be16toh(tai.tac);

    /* Check TAI */
    served_tai_index = mme_find_served_tai(&tai);
    if (served_tai_index < 0) {
        ogs_error("Cannot find Served TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&tai.plmn_id), tai.tac);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    ogs_debug("    SERVED_TAI_INDEX[%d]", served_tai_index);

    pLMNidentity = &EUTRAN_CGI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.e_cgi.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.e_cgi.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    cell_ID = &EUTRAN_CGI->cell_ID;
    if (cell_ID->size != sizeof(enb_ue->saved.e_cgi.cell_id)) {
        ogs_error("Invalid cell_ID->size = %d (expected %d)",
                (int)cell_ID->size,
                (int)sizeof(enb_ue->saved.e_cgi.cell_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&enb_ue->saved.e_cgi.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.e_cgi.plmn_id));
    memcpy(&enb_ue->saved.e_cgi.cell_id, cell_ID->buf,
            sizeof(enb_ue->saved.e_cgi.cell_id));
    enb_ue->saved.e_cgi.cell_id = (be32toh(enb_ue->saved.e_cgi.cell_id) >> 4);

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.tai.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(enb_ue->saved.tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(enb_ue->saved.tai.tac));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&enb_ue->saved.tai.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.tai.plmn_id));
    memcpy(&enb_ue->saved.tai.tac, tAC->buf, sizeof(enb_ue->saved.tai.tac));
    enb_ue->saved.tai.tac = be16toh(enb_ue->saved.tai.tac);

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d] TAC[%d] CellID[0x%x]",
        enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id,
        enb_ue->saved.tai.tac, enb_ue->saved.e_cgi.cell_id);

    /* Copy Stream-No/TAI/ECGI from enb_ue (mme_ue checked at function entry) */
    memcpy(&mme_ue->tai, &enb_ue->saved.tai, sizeof(ogs_eps_tai_t));
    memcpy(&mme_ue->e_cgi, &enb_ue->saved.e_cgi, sizeof(ogs_e_cgi_t));
    mme_ue->ue_location_timestamp = ogs_time_now();

    ogs_expect(OGS_OK == s1ap_send_to_nas(
                enb_ue, S1AP_ProcedureCode_id_uplinkNASTransport, NAS_PDU,
                NULL));
}

void s1ap_handle_ue_capability_info_indication(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_UECapabilityInfoIndication_t *UECapabilityInfoIndication = NULL;

    S1AP_UECapabilityInfoIndicationIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_UERadioCapability_t *UERadioCapability = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    UECapabilityInfoIndication =
        initiatingMessage->value.choice.UECapabilityInfoIndication;
    ogs_assert(UECapabilityInfoIndication);

    ogs_debug("UECapabilityInfoIndication");

    for (i = 0; i < OGS_ASN_LIST_COUNT(UECapabilityInfoIndication->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UECapabilityInfoIndication->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_UERadioCapability:
            UERadioCapability = ie->value.choice.UERadioCapability;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (mme_ue) {
        /*
         * TS 36.413 9.1.10: UE Radio Capability is mandatory but its
         * Assigned Criticality is "ignore".  10.3.5 says a missing IE of
         * that criticality is ignored and the procedure continues, so the
         * indication is dropped without an ERROR INDICATION.
         */
        if (!UERadioCapability) {
            ogs_error("No UERadioCapability IE; ignoring the indication");
            return;
        }
        OGS_ASN_STORE_DATA(&mme_ue->ueRadioCapability, UERadioCapability);
    }
}

typedef struct enb_s1u_endpoint_s {
    mme_bearer_t *bearer;
    uint32_t teid;
    ogs_ip_t ip;
} enb_s1u_endpoint_t;

static void apply_enb_s1u_endpoint(
        mme_ue_t *mme_ue, const enb_s1u_endpoint_t *endpoint)
{
    mme_bearer_t *bearer = endpoint->bearer;

    bearer->enb_s1u_teid = endpoint->teid;
    bearer->enb_s1u_ip = endpoint->ip;

    ogs_debug("UE[%s] EBI[%d] Update enb_s1u_teid = 0x%x",
            mme_ue->imsi_bcd, bearer->ebi, bearer->enb_s1u_teid);
    ogs_debug("    IPv4(%d): 0x%x",
            bearer->enb_s1u_ip.ipv4, bearer->enb_s1u_ip.addr);
    ogs_debug("    IPv6(%d):", bearer->enb_s1u_ip.ipv6);
    ogs_log_hexdump(OGS_LOG_DEBUG, bearer->enb_s1u_ip.addr6, OGS_IPV6_LEN);
}

void s1ap_handle_initial_context_setup_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r, rv;
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_InitialContextSetupResponse_t *InitialContextSetupResponse = NULL;

    S1AP_InitialContextSetupResponseIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    struct S1AP_E_RABSetupListCtxtSURes *E_RABSetupListCtxtSURes = NULL;

    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    InitialContextSetupResponse =
        successfulOutcome->value.choice.InitialContextSetupResponse;
    ogs_assert(InitialContextSetupResponse);

    ogs_debug("InitialContextSetupResponse");

    for (i = 0; i < OGS_ASN_LIST_COUNT(InitialContextSetupResponse->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(InitialContextSetupResponse->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABSetupListCtxtSURes:
            E_RABSetupListCtxtSURes =
                ie->value.choice.E_RABSetupListCtxtSURes;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("InitialContextSetupResponse on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!ENB_UE_IS_SERVING(mme_ue, enb_ue)) {
        ogs_error("InitialContextSetupResponse on non-serving S1 context "
                "[MME_UE_S1AP_ID:%d] [enb_ue:%d serving:%d rel_action:%d]",
                enb_ue->mme_ue_s1ap_id,
                enb_ue->id, mme_ue->enb_ue_id, enb_ue->ue_ctx_rel_action);
        r = s1ap_send_error_indication1(enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (E_RABSetupListCtxtSURes) {
        int uli_presence = 0;
        enb_s1u_endpoint_t endpoints[S1AP_maxnoofE_RABs];
        int num_endpoints;

        /* A rejected list must leave the current bearer endpoints intact. */
        num_endpoints = OGS_ASN_LIST_COUNT(E_RABSetupListCtxtSURes);
        if (num_endpoints > (int)OGS_ARRAY_SIZE(endpoints)) {
            ogs_error("Too many E-RAB items [%d]", num_endpoints);
            r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        for (i = 0; i < num_endpoints; i++) {
            S1AP_E_RABSetupItemCtxtSUResIEs_t *item = NULL;
            S1AP_E_RABSetupItemCtxtSURes_t *e_rab = NULL;

            mme_bearer_t *bearer = NULL;

            item = OGS_ASN_LIST_GET(E_RABSetupListCtxtSURes, i);
            if (!item) {
                ogs_error("No S1AP_E_RABSetupItemCtxtSUResIEs_t");
                r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            e_rab = item->value.choice.E_RABSetupItemCtxtSURes;
            if (!e_rab) {
                ogs_error("No E_RABSetupItemCtxtSURes");
                r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
            if (!bearer) {
                ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_radioNetwork,
                        S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            if (e_rab->gTP_TEID.size != sizeof(endpoints[i].teid)) {
                ogs_error("Invalid e_rab->gTP_TEID.size = %d (expected %d)",
                        (int)e_rab->gTP_TEID.size,
                        (int)sizeof(endpoints[i].teid));
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            rv = ogs_asn_BIT_STRING_to_ip(
                    &e_rab->transportLayerAddress, &endpoints[i].ip);
            if (rv != OGS_OK) {
                ogs_error("No transportLayerAddress [%d]",
                        (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            endpoints[i].bearer = bearer;
            memcpy(&endpoints[i].teid, e_rab->gTP_TEID.buf,
                    sizeof(endpoints[i].teid));
            endpoints[i].teid = be32toh(endpoints[i].teid);

            ogs_log_hexdump(OGS_LOG_DEBUG,
                    e_rab->transportLayerAddress.buf,
                    e_rab->transportLayerAddress.size);
        }

        ogs_list_init(&mme_ue->bearer_to_modify_list);
        for (i = 0; i < num_endpoints; i++) {
            mme_bearer_t *bearer = endpoints[i].bearer;

            apply_enb_s1u_endpoint(mme_ue, &endpoints[i]);

            if (OGS_FSM_CHECK(&bearer->sm, esm_state_active)) {
                ogs_debug("    NAS_EPS Type[%d]", mme_ue->nas_eps.type);
                if (mme_ue->nas_eps.type != MME_EPS_TYPE_ATTACH_REQUEST) {
                    ogs_debug("    ### ULI PRESENT ###");
                    uli_presence = 1;
                }
                if (ogs_list_exists(
                            &mme_ue->bearer_to_modify_list,
                            &bearer->to_modify_node) == false)
                    ogs_list_add(
                            &mme_ue->bearer_to_modify_list,
                            &bearer->to_modify_node);
                else
                    ogs_warn("Bearer [%d] Duplicated", bearer->ebi);
            }
        }

        if (ogs_list_count(&mme_ue->bearer_to_modify_list)) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_modify_bearer_request(
                    enb_ue, mme_ue, uli_presence, 0));
        }
    }

    if (MME_PAGING_ONGOING(mme_ue))
        mme_send_after_paging(mme_ue, false);
}

void s1ap_handle_initial_context_setup_failure(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_UnsuccessfulOutcome_t *unsuccessfulOutcome = NULL;
    S1AP_InitialContextSetupFailure_t *InitialContextSetupFailure = NULL;

    S1AP_InitialContextSetupFailureIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_Cause_t *Cause = NULL;

    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    unsuccessfulOutcome = message->choice.unsuccessfulOutcome;
    ogs_assert(unsuccessfulOutcome);
    InitialContextSetupFailure =
        unsuccessfulOutcome->value.choice.InitialContextSetupFailure;
    ogs_assert(InitialContextSetupFailure);

    ogs_debug("InitialContextSetupFailure");

    for (i = 0; i < OGS_ASN_LIST_COUNT(InitialContextSetupFailure->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(InitialContextSetupFailure->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Cause[Group:%d Cause:%d]",
            Cause->present, (int)Cause->choice.radioNetwork);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);

    if (mme_ue) {
        /*
         * if T3450 is running, Attach complete will be sent.
         * So, we need to clear all the timer at this point.
         */
        CLEAR_SERVICE_INDICATOR(mme_ue);
        CLEAR_MME_UE_ALL_TIMERS(mme_ue);
    }

    enb_ue->relcause.group = S1AP_Cause_PR_nas;
    enb_ue->relcause.cause = S1AP_CauseNas_normal_release;

    /*
     * 19.2.2.3 in Spec 36.300
     *
     * In case of failure, eNB and MME behaviours are not mandated.
     *
     * Both implicit release (local release at each node) and
     * explicit release (MME-initiated UE Context Release procedure)
     * may in principle be adopted. The eNB should ensure
     * that no hanging resources remain at the eNB.
     */
    mme_send_release_access_bearer_or_ue_context_release(enb_ue);
}

void s1ap_handle_ue_context_modification_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_UEContextModificationResponse_t *UEContextModificationResponse = NULL;

    S1AP_UEContextModificationResponseIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;

    mme_ue_t *mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    UEContextModificationResponse =
        successfulOutcome->value.choice.UEContextModificationResponse;
    ogs_assert(UEContextModificationResponse);

    ogs_debug("UEContextModificationResponse");

    for (i = 0;
            i < OGS_ASN_LIST_COUNT(UEContextModificationResponse->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UEContextModificationResponse->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("UEContextModificationResponse on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    CLEAR_SERVICE_INDICATOR(mme_ue);
}

void s1ap_handle_ue_context_modification_failure(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_UnsuccessfulOutcome_t *unsuccessfulOutcome = NULL;
    S1AP_UEContextModificationFailure_t *UEContextModificationFailure = NULL;

    S1AP_UEContextModificationFailureIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_Cause_t *Cause = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    unsuccessfulOutcome = message->choice.unsuccessfulOutcome;
    ogs_assert(unsuccessfulOutcome);
    UEContextModificationFailure =
        unsuccessfulOutcome->value.choice.UEContextModificationFailure;
    ogs_assert(UEContextModificationFailure);

    ogs_warn("UEContextModificationFailure");

    for (i = 0; i < OGS_ASN_LIST_COUNT(UEContextModificationFailure->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UEContextModificationFailure->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Cause[Group:%d Cause:%d]",
            Cause->present, (int)Cause->choice.radioNetwork);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("UEContextModificationFailure on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    CLEAR_SERVICE_INDICATOR(mme_ue);
}


void s1ap_handle_e_rab_setup_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r, rv;
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_E_RABSetupResponse_t *E_RABSetupResponse = NULL;

    S1AP_E_RABSetupResponseIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_E_RABSetupListBearerSURes_t *E_RABSetupListBearerSURes = NULL;
    S1AP_E_RABList_t *E_RABFailedToSetupListBearerSURes = NULL;
    S1AP_CriticalityDiagnostics_t *CriticalityDiagnostics = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;
    sgw_ue_t *sgw_ue = NULL;

    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;
    mme_bearer_t *linked_bearer = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    E_RABSetupResponse = successfulOutcome->value.choice.E_RABSetupResponse;
    ogs_assert(E_RABSetupResponse);

    ogs_debug("E-RABSetupResponse");

    for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABSetupResponse->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(E_RABSetupResponse->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABSetupListBearerSURes:
            E_RABSetupListBearerSURes =
                ie->value.choice.E_RABSetupListBearerSURes;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABFailedToSetupListBearerSURes:
            E_RABFailedToSetupListBearerSURes =
                ie->value.choice.E_RABList;
            break;
        case S1AP_ProtocolIE_ID_id_CriticalityDiagnostics:
            CriticalityDiagnostics =
                ie->value.choice.CriticalityDiagnostics;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
        enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("E-RABSetupResponse on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!ENB_UE_IS_SERVING(mme_ue, enb_ue)) {
        ogs_error("E-RABSetupResponse on non-serving S1 context "
                "[MME_UE_S1AP_ID:%d] [enb_ue:%d serving:%d rel_action:%d]",
                enb_ue->mme_ue_s1ap_id,
                enb_ue->id, mme_ue->enb_ue_id, enb_ue->ue_ctx_rel_action);
        r = s1ap_send_error_indication1(enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (E_RABSetupListBearerSURes) {
        for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABSetupListBearerSURes); i++) {
            S1AP_E_RABSetupItemBearerSUResIEs_t *item = NULL;
            S1AP_E_RABSetupItemBearerSURes_t *e_rab = NULL;
            enb_s1u_endpoint_t endpoint;

            item = OGS_ASN_LIST_GET(E_RABSetupListBearerSURes, i);
            if (!item) {
                ogs_error("No S1AP_E_RABSetupItemBearerSUResIEs_t");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            e_rab = item->value.choice.E_RABSetupItemBearerSURes;
            if (!e_rab) {
                ogs_error("No E_RABSetupItemBearerSURes");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
            if (!bearer) {
                ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_radioNetwork,
                        S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            /*
             * TS 36.413 8.2.1.2 and 10.4: the item answers an E-RAB SETUP
             * REQUEST for this bearer. Without one, ignore it.
             */
            if (bearer->e_rab_setup_request_pending == false) {
                ogs_error("No E-RABSetupRequest to answer [EBI:%d]",
                        bearer->ebi);
                continue;
            }

            if (e_rab->gTP_TEID.size != sizeof(endpoint.teid)) {
                ogs_error("Invalid e_rab->gTP_TEID.size = %d (expected %d)",
                        (int)e_rab->gTP_TEID.size,
                        (int)sizeof(endpoint.teid));
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            rv = ogs_asn_BIT_STRING_to_ip(
                    &e_rab->transportLayerAddress, &endpoint.ip);
            if (rv != OGS_OK) {
                ogs_error("No transportLayerAddress [%d]",
                        (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            endpoint.bearer = bearer;
            memcpy(&endpoint.teid, e_rab->gTP_TEID.buf,
                    sizeof(endpoint.teid));
            endpoint.teid = be32toh(endpoint.teid);

            ogs_log_hexdump(OGS_LOG_DEBUG,
                    e_rab->transportLayerAddress.buf,
                    e_rab->transportLayerAddress.size);

            apply_enb_s1u_endpoint(mme_ue, &endpoint);
            bearer->e_rab_setup_request_pending = false;

            if (OGS_FSM_CHECK(&bearer->sm, esm_state_active)) {
                linked_bearer = mme_linked_bearer(bearer);
                ogs_assert(linked_bearer);
                ogs_debug("    Linked-EBI[%d]", linked_bearer->ebi);

                if (bearer->ebi == linked_bearer->ebi) {
                    ogs_list_init(&mme_ue->bearer_to_modify_list);
                    ogs_list_add(&mme_ue->bearer_to_modify_list,
                                    &bearer->to_modify_node);
                    ogs_assert(OGS_OK ==
                        mme_gtp_send_modify_bearer_request(
                            enb_ue, mme_ue, 0, 0));
                } else {
                    ogs_assert(OGS_OK ==
                        mme_gtp_send_create_bearer_response(
                            bearer, OGS_GTP2_CAUSE_REQUEST_ACCEPTED));
                }
            }
        }
    }

    if (E_RABFailedToSetupListBearerSURes) {
        ogs_warn("E_RABFailedToSetupListBearerSURes");
        for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABFailedToSetupListBearerSURes); i++) {
            S1AP_E_RABItemIEs_t *item = NULL;
            S1AP_E_RABItem_t *e_rab = NULL;

            item =
                OGS_ASN_LIST_GET(E_RABFailedToSetupListBearerSURes, i);

            if (!item) {
                ogs_error("No S1AP_E_RABItemIEs_t");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            e_rab = item->value.choice.E_RABItem;

            if (!e_rab) {
                ogs_error("No E_RABItem");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            ogs_warn("RAB_ID: %x", (int)e_rab->e_RAB_ID);
            if (e_rab->cause) {
                ogs_warn("    Cause[Group:%d Cause:%d]",
                    (int)e_rab->cause->present,
                    (int)e_rab->cause->choice.radioNetwork);
            } else
                ogs_error("No Cause");

            bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
            if (!bearer) {
                ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_radioNetwork,
                        S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            if (bearer->e_rab_setup_request_pending == false) {
                ogs_error("No E-RABSetupRequest to answer [EBI:%d]",
                        bearer->ebi);
                continue;
            }
            bearer->e_rab_setup_request_pending = false;

            linked_bearer = mme_linked_bearer(bearer);
            ogs_assert(linked_bearer);
            ogs_debug("    Linked-EBI[%d]", linked_bearer->ebi);

            if (bearer->ebi == linked_bearer->ebi) {
                sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
                ogs_assert(sgw_ue);

                sess = mme_sess_find_by_id(bearer->sess_id);
                ogs_assert(sess);

                /* Radio failure cleanup:
                 * delete session without E-RAB release procedure */
                ogs_assert(OGS_OK ==
                    mme_gtp_send_delete_session_request(enb_ue, sgw_ue, sess,
                        OGS_GTP_DELETE_NO_ACTION));
                ogs_warn("Delete Session Request");
            } else {
                /*
                 * Radio failure cleanup for a dedicated bearer.
                 *
                 * The bearer context was created by
                 * mme_s11_handle_create_bearer_request(), which allocated
                 * an EPS Bearer Identity from the UE bitmap(EBI 5-15).
                 *
                 * If we leave it behind, both the bearer context and its
                 * EBI are leaked -- the SGW never learns that the bearer
                 * was not established, and every subsequent dedicated
                 * bearer activation that fails on the radio side consumes
                 * one more EBI. Once the bitmap is full, mme_bearer_add()
                 * returns NULL in mme_s11_handle_create_bearer_request().
                 *
                 * So reject the pending Create Bearer Request and remove
                 * the bearer context.
                 */
                ogs_warn("Remove dedicated bearer [EBI:%d]", bearer->ebi);

                if (bearer->create.xact_id >= OGS_MIN_POOL_ID &&
                    bearer->create.xact_id <= OGS_MAX_POOL_ID) {
                    r = mme_gtp_send_create_bearer_response(
                            bearer, OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE);
                    ogs_expect(r == OGS_OK);
                }

                mme_bearer_remove(bearer);
            }
        }
    }

    if (CriticalityDiagnostics) {
        ogs_debug("CriticalityDiagnostics");
        S1AP_ProcedureCode_t *procedureCode =
            CriticalityDiagnostics->procedureCode;
        S1AP_TriggeringMessage_t *triggeringMessage =
            CriticalityDiagnostics->triggeringMessage;
        S1AP_Criticality_t *procedureCriticality =
            CriticalityDiagnostics->procedureCriticality;
        if (procedureCode)
            ogs_debug("procedureCode: %lld", (long long)*procedureCode);
        if (triggeringMessage)
            ogs_debug("triggeringMessage: %lld", (long long)*triggeringMessage);
        if (procedureCriticality)
            ogs_debug("procedureCriticality: %lld",
                    (long long)*procedureCriticality);
    }
}

/* TS 36.413 8.2.2.2: a failed E-RAB's NAS PDU is not sent to the UE. */
static bool handle_e_rab_modify_result(enb_ue_t *enb_ue, mme_ue_t *mme_ue,
        long e_rab_id, uint8_t cause_value)
{
    int r;
    mme_bearer_t *bearer = NULL;
    ogs_gtp_xact_t *xact = NULL;
    ogs_pool_id_t xact_id = OGS_INVALID_POOL_ID;

    if (e_rab_id >= MIN_EPS_BEARER_ID && e_rab_id <= MAX_EPS_BEARER_ID) {
        mme_e_rab_modify_t *modify = &enb_ue->e_rab_modify[e_rab_id];

        bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab_id);
        if (modify->pending) {
            modify->pending--;
            xact_id = modify->xact_id;
            modify->xact_id = OGS_INVALID_POOL_ID;
        } else if (bearer) {
            ogs_warn("No E-RABModifyRequest to answer [EBI:%ld]", e_rab_id);
            return true;
        }
    }
    if (!bearer) {
        ogs_error("No Bearer [%ld]", e_rab_id);
        r = s1ap_send_error_indication2(mme_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return false;
    }

    /* A successful radio update still needs the UE's NAS Accept. */
    if (cause_value == OGS_GTP2_CAUSE_REQUEST_ACCEPTED)
        return true;
    if (xact_id == OGS_INVALID_POOL_ID) {
        ogs_warn("Cannot match overlapping E-RAB Modify requests [EBI:%ld]",
                e_rab_id);
        return true;
    }

    /* NAS or a timeout may already have removed this specific update. */
    ogs_list_for_each_entry(&bearer->update.xact_list, xact, to_update_node) {
        if (xact->id == xact_id) {
            ogs_warn("Update bearer request failed [EBI:%ld]", e_rab_id);
            r = mme_gtp_send_update_bearer_response(bearer, xact, cause_value);
            ogs_expect(r == OGS_OK);
            return true;
        }
    }
    ogs_warn("Update Bearer transaction [%d] is no longer pending [EBI:%ld]",
            xact_id, e_rab_id);
    return true;
}

/* 3GPP TS 36.413  8.2.2.2  */
void s1ap_handle_e_rab_modify_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r;
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_E_RABModifyResponse_t *E_RABModifyResponse = NULL;

    S1AP_E_RABModifyResponseIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_E_RABModifyListBearerModRes_t *E_RABModifyListBearerModRes = NULL;
    S1AP_E_RABList_t *E_RABFailedToModifyList = NULL;
    S1AP_CriticalityDiagnostics_t *CriticalityDiagnostics = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    E_RABModifyResponse = successfulOutcome->value.choice.E_RABModifyResponse;
    ogs_assert(E_RABModifyResponse);

    ogs_debug("E-RABModifyResponse");

    for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABModifyResponse->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(E_RABModifyResponse->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABModifyListBearerModRes:
            E_RABModifyListBearerModRes =
                ie->value.choice.E_RABModifyListBearerModRes;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABFailedToModifyList:
            E_RABFailedToModifyList =
                ie->value.choice.E_RABList;
            break;
        case S1AP_ProtocolIE_ID_id_CriticalityDiagnostics:
            CriticalityDiagnostics =
                ie->value.choice.CriticalityDiagnostics;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
        enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("E-RABModifyResponse on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!ENB_UE_IS_SERVING(mme_ue, enb_ue)) {
        ogs_error("E-RABModifyResponse on non-serving S1 context "
                "[MME_UE_S1AP_ID:%d] [enb_ue:%d serving:%d rel_action:%d]",
                enb_ue->mme_ue_s1ap_id,
                enb_ue->id, mme_ue->enb_ue_id, enb_ue->ue_ctx_rel_action);
        r = s1ap_send_error_indication1(enb_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (E_RABModifyListBearerModRes) {
        for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABModifyListBearerModRes); i++) {
            S1AP_E_RABModifyItemBearerModResIEs_t *item = NULL;
            S1AP_E_RABModifyItemBearerModRes_t *e_rab = NULL;

            item = OGS_ASN_LIST_GET(E_RABModifyListBearerModRes, i);
            if (!item) {
                ogs_error("No S1AP_E_RABModifyItemBearerModResIEs_t");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            e_rab = item->value.choice.E_RABModifyItemBearerModRes;
            if (!e_rab) {
                ogs_error("No E_RABModifyItemBearerModRes");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            if (!handle_e_rab_modify_result(enb_ue, mme_ue, e_rab->e_RAB_ID,
                        OGS_GTP2_CAUSE_REQUEST_ACCEPTED))
                return;
        }
    }

    if (E_RABFailedToModifyList) {
        ogs_warn("E_RABFailedToModifyList");
        for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABFailedToModifyList); i++) {
            S1AP_E_RABItemIEs_t *item = NULL;
            S1AP_E_RABItem_t *e_rab = NULL;

            item =
                OGS_ASN_LIST_GET(E_RABFailedToModifyList, i);

            if (!item) {
                ogs_error("No S1AP_E_RABItemIEs_t");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            e_rab = item->value.choice.E_RABItem;

            if (!e_rab) {
                ogs_error("No E_RABItem");
                r = s1ap_send_error_indication2(mme_ue,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            ogs_warn("RAB_ID: %x", (int)e_rab->e_RAB_ID);
            if (e_rab->cause) {
                ogs_warn("    Cause[Group:%d Cause:%d]",
                    (int)e_rab->cause->present,
                    (int)e_rab->cause->choice.radioNetwork);
            } else
                ogs_error("No Cause");

            if (!handle_e_rab_modify_result(enb_ue, mme_ue, e_rab->e_RAB_ID,
                        OGS_GTP2_CAUSE_NO_RESOURCES_AVAILABLE))
                return;
        }
    }

    if (CriticalityDiagnostics) {
        ogs_debug("CriticalityDiagnostics");
        S1AP_ProcedureCode_t *procedureCode =
            CriticalityDiagnostics->procedureCode;
        S1AP_TriggeringMessage_t *triggeringMessage =
            CriticalityDiagnostics->triggeringMessage;
        S1AP_Criticality_t *procedureCriticality =
            CriticalityDiagnostics->procedureCriticality;
        if (procedureCode)
            ogs_debug("procedureCode: %lld", (long long)*procedureCode);
        if (triggeringMessage)
            ogs_debug("triggeringMessage: %lld", (long long)*triggeringMessage);
        if (procedureCriticality)
            ogs_debug("procedureCriticality: %lld",
                    (long long)*procedureCriticality);
    }
}

void s1ap_handle_ue_context_release_request(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_UEContextReleaseRequest_t *UEContextReleaseRequest = NULL;

    S1AP_UEContextReleaseRequest_IEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_Cause_t *Cause = NULL;

    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    UEContextReleaseRequest =
        initiatingMessage->value.choice.UEContextReleaseRequest;
    ogs_assert(UEContextReleaseRequest);

    ogs_debug("UEContextReleaseRequest");

    for (i = 0; i < OGS_ASN_LIST_COUNT(UEContextReleaseRequest->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UEContextReleaseRequest->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    /* Do not use s1ap_find_enb_ue_by_message_ue_ids() here. */

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /*
     * This procedure intentionally reports an unknown eNB UE context
     * at warning level below, while the generic helper reports it as an error.
     */
    enb_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_warn("No ENB UE Context : MME_UE_S1AP_ID[%d]",
                (int)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb,
                MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (enb_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)enb_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(enb,
                MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (enb_ue->enb_ue_s1ap_id != *ENB_UE_S1AP_ID) {
        ogs_error("Invalid ENB_UE_S1AP_ID[%lld] for "
                "MME_UE_S1AP_ID[%lld] [expected:%u]",
                (long long)*ENB_UE_S1AP_ID,
                (long long)*MME_UE_S1AP_ID,
                enb_ue->enb_ue_s1ap_id);
        r = s1ap_send_error_indication(enb,
                MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Cause[Group:%d Cause:%d]",
            Cause->present, (int)Cause->choice.radioNetwork);

    switch (Cause->present) {
    case S1AP_Cause_PR_radioNetwork:
    case S1AP_Cause_PR_transport:
    case S1AP_Cause_PR_protocol:
    case S1AP_Cause_PR_misc:
        break;
    case S1AP_Cause_PR_nas:
        ogs_warn("NAS-Cause[%d]", (int)Cause->choice.nas);
        break;
    default:
        ogs_error("Invalid cause group[%d]", Cause->present);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    enb_ue->relcause.group = Cause->present;
    enb_ue->relcause.cause = (int)Cause->choice.radioNetwork;
    mme_send_release_access_bearer_or_ue_context_release(enb_ue);
}

void s1ap_handle_ue_context_release_complete(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_UEContextReleaseComplete_t *UEContextReleaseComplete = NULL;

    S1AP_UEContextReleaseComplete_IEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;

    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    UEContextReleaseComplete =
        successfulOutcome->value.choice.UEContextReleaseComplete;
    ogs_assert(UEContextReleaseComplete);

    ogs_debug("UEContextReleaseComplete");

    for (i = 0; i < OGS_ASN_LIST_COUNT(UEContextReleaseComplete->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(UEContextReleaseComplete->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    /* Do not use s1ap_find_enb_ue_by_message_ue_ids() here. */

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    enb_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_warn("No ENB UE Context : MME_UE_S1AP_ID[%d]",
                (int)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb,
                MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (enb_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)enb_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(enb,
                MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /*
     * Do not add the eNB UE S1AP ID consistency check used by
     * s1ap_find_enb_ue_by_message_ue_ids():
     *
     *     if (enb_ue->enb_ue_s1ap_id != *ENB_UE_S1AP_ID)
     *
     * UEContextReleaseComplete is resolved by MME_UE_S1AP_ID. Keep the
     * existing completion behavior after verifying that the sender eNB owns
     * the resolved eNB UE context.
     */
    s1ap_handle_ue_context_release_action(enb_ue);
}

void s1ap_handle_ue_context_release_action(enb_ue_t *enb_ue)
{
    int r;
    mme_ue_t *mme_ue = NULL;

    if (!enb_ue) {
        ogs_error("S1 context has already been removed");
        return;
    }

    ogs_info("UE Context Release [Action:%d]", enb_ue->ue_ctx_rel_action);
    ogs_info("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (mme_ue) {
        ogs_info("    IMSI[%s]", mme_ue->imsi_bcd);

        /*
         * An assert occurs when a NAS message retransmission occurs.
         *
         * Because there is no `enb_ue` context.
         *
         * Therefore, before removing enb_ue, all Timers must be stopped
         * to prevent retransmission of NAS messages.
         */
        CLEAR_MME_UE_ALL_TIMERS(mme_ue);

        if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_registered)) {
            ogs_info("Mobile Reachable timer started for IMSI[%s]",
                mme_ue->imsi_bcd);
        /*
         * TS 24.301
         * Section 5.3.5
         * Handling of the periodic tracking area update timer and
         * mobile reachable timer (S1 mode only)
         *
         * The periodic tracking area updating procedure is used to
         * periodically notify the availability of the UE to the network.
         * The procedure is controlled in the UE by timer T3412.
         * The value of timer T3412 is sent by the network to the UE
         * in the ATTACH ACCEPT message and can be sent in the TRACKING AREA
         * UPDATE ACCEPT message. The UE shall apply this value in all tracking
         * areas of the list of tracking areas assigned to the UE
         * until a new value is received.
         *
         * If timer T3412 received by the UE in an ATTACH ACCEPT or TRACKING
         * AREA UPDATE ACCEPT message contains an indication that the timer is
         * deactivated or the timer value is zero, then timer T3412 is
         * deactivated and the UE shall not perform the periodic tracking area
         * updating procedure.
         *
         * Timer T3412 is reset and started with its initial value,
         * when the UE changes from EMM-CONNECTED to EMM-IDLE mode.
         *
         * Timer T3412 is stopped when the UE enters EMM-CONNECTED mode or
         * the EMM-DEREGISTERED state. If the UE is attached for emergency
         * bearer services, and timer T3412 expires, the UE shall not initiate
         * a periodic tracking area updating procedure, but shall locally detach
         * from the network. When the UE is camping on a suitable cell, it may
         * re-attach to regain normal service.
         *
         * When a UE is not attached for emergency bearer services, and timer
         * T3412 expires, the periodic tracking area updating procedure shall
         * be started and the timer shall be set to its initial value
         * for the next start.
         *
         * If the UE is not attached for emergency bearer services, the mobile
         * reachable timer shall be longer than T3412. In this case, by default,
         * the mobile reachable timer is 4 minutes greater than timer T3412.
         *
         * Upon expiry of the mobile reachable timer the network shall start
         * the implicit detach timer. The value of the implicit detach timer is
         * network dependent. If ISR is activated, the default value of
         * the implicit detach timer is 4 minutes greater than timer T3423.
         * If the implicit detach timer expires before the UE contacts
         * the network, the network shall implicitly detach the UE. If the MME
         * includes timer T3346 in the TRACKING AREA UPDATE REJECT message or
         * the SERVICE REJECT message and timer T3346 is greater than timer
         * T3412, the MME sets the mobile reachable timer and the implicit
         * detach timer such that the sum of the timer values is greater than
         * timer T3346.
         */
            ogs_timer_start(mme_ue->t_mobile_reachable.timer,
                ogs_time_from_sec(mme_self()->time.t3412.value + 240));
        }
    }

    switch (enb_ue->ue_ctx_rel_action) {
    case S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE:
        ogs_debug("    Action: S1 context remove");
        enb_ue_remove(enb_ue);
        break;
    case S1AP_UE_CTX_REL_S1_REMOVE_AND_UNLINK:
        ogs_debug("    Action: S1 normal release");

        if (mme_ue)
            enb_ue_deassociate_mme_ue(enb_ue, mme_ue);
        else
            ogs_error("No UE(mme-ue) context");

        enb_ue_remove(enb_ue);
        break;
    case S1AP_UE_CTX_REL_UE_CONTEXT_REMOVE:
        ogs_debug("    Action: UE context remove");
        enb_ue_remove(enb_ue);
        if (!mme_ue) {
            ogs_error("No UE(mme-ue) context");
            return;
        }

        mme_ue_remove(mme_ue);
        break;
    case S1AP_UE_CTX_REL_S1_HANDOVER_COMPLETE:
        ogs_debug("    Action: S1 handover complete");

        enb_ue_source_deassociate_target(enb_ue);
        enb_ue_remove(enb_ue);

        if (!mme_ue) {
            ogs_error("No UE(mme-ue) context");
            return;
        }
        enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
        if (!enb_ue) {
            ogs_error("No UE(target-enb-ue) context");
            return;
        }
        if (mme_ue_have_indirect_tunnel(mme_ue) == true) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_delete_indirect_data_forwarding_tunnel_request(
                    enb_ue, mme_ue, OGS_GTP_DELETE_INDIRECT_HANDOVER_COMPLETE));
        } else {
            ogs_warn("Check your eNodeB");
            ogs_warn("  No INDIRECT TUNNEL");
            ogs_warn("  Packet could be dropped during S1-Handover");
            mme_ue_clear_indirect_tunnel(mme_ue);
        }
        break;
    case S1AP_UE_CTX_REL_S1_HANDOVER_CANCEL:
        ogs_warn("    Action: S1 handover cancel");

        enb_ue_source_deassociate_target(enb_ue);
        enb_ue_remove(enb_ue);

        if (!mme_ue) {
            ogs_error("No UE(mme-ue) context");
            return;
        }
        enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
        if (!enb_ue) {
            ogs_error("No UE(target-enb-ue) context");
            return;
        }
        if (mme_ue_have_indirect_tunnel(mme_ue) == true) {
            ogs_assert(OGS_OK ==
                mme_gtp_send_delete_indirect_data_forwarding_tunnel_request(
                    enb_ue, mme_ue, OGS_GTP_DELETE_INDIRECT_HANDOVER_CANCEL));
        } else {
            ogs_warn("Check your eNodeB");
            ogs_warn("  No INDIRECT TUNNEL");
            ogs_warn("  Packet could be dropped during S1-Handover");
            mme_ue_clear_indirect_tunnel(mme_ue);

            enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
            if (!enb_ue) {
                ogs_error("No S1 context");
                return;
            }
            r = s1ap_send_handover_cancel_ack(enb_ue);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        break;
    case S1AP_UE_CTX_REL_S1_HANDOVER_FAILURE:
        ogs_warn("    Action: S1 handover failure");

        enb_ue_source_deassociate_target(enb_ue);
        enb_ue_remove(enb_ue);

        if (!mme_ue) {
            ogs_error("No UE(mme-ue) context");
            return;
        }
        if (mme_ue_have_indirect_tunnel(mme_ue) == true) {
            ogs_error("Check your eNodeB");
            ogs_error("  We found INDIRECT TUNNEL in HandoverFailure");
            mme_ue_clear_indirect_tunnel(mme_ue);
        }
        break;
    case S1AP_UE_CTX_REL_S1_PAGING:
        ogs_debug("    Action: S1 paging");
        if (mme_ue) {
            enb_ue_deassociate_mme_ue(enb_ue, mme_ue);

            r = s1ap_send_paging(mme_ue, S1AP_CNDomain_ps);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else
            ogs_error("No UE(mme-ue) context");

        enb_ue_remove(enb_ue);
        break;
    default:
        ogs_error("Invalid Action[%d]", enb_ue->ue_ctx_rel_action);
        break;
    }
}

void s1ap_handle_e_rab_modification_indication(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r, rv;
    enb_s1u_endpoint_t endpoints[S1AP_maxnoofE_RABs];
    int num_endpoints;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_E_RABModificationIndication_t *E_RABModificationIndication = NULL;

    S1AP_E_RABModificationIndicationIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    struct S1AP_E_RABToBeModifiedListBearerModInd
        *E_RABToBeModifiedListBearerModInd = NULL;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    E_RABModificationIndication = initiatingMessage->value.choice.E_RABModificationIndication;
    ogs_assert(E_RABModificationIndication);

    ogs_info("E_RABModificationIndication");

    for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABModificationIndication->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(E_RABModificationIndication->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABToBeModifiedListBearerModInd:
            E_RABToBeModifiedListBearerModInd =
                ie->value.choice.E_RABToBeModifiedListBearerModInd;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    enb_ue = s1ap_find_enb_ue_by_message_ue_ids(
            enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("%s: Failed to find eNB UE by S1AP UE IDs", __func__);
        return;
    }

    ogs_debug("    ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    if (!E_RABToBeModifiedListBearerModInd) {
        ogs_error("No E_RABToBeModifiedListBearerModInd");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        /*
         * Stale S1 context - see s1ap_handle_uplink_nas_transport()
         * for the rationale. Send UEContextReleaseCommand so the eNB
         * cleans up its end of the stale RAN context.
         */
        ogs_error("E-RABModificationIndication on stale S1 context "
                "[MME_UE_S1AP_ID:%d] - sending UEContextReleaseCommand",
                enb_ue->mme_ue_s1ap_id);
        r = s1ap_send_ue_context_release_command(
                enb_ue, S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unspecified,
                S1AP_UE_CTX_REL_S1_CONTEXT_REMOVE, 0);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /* A rejected list must leave the current bearer endpoints intact. */
    num_endpoints = OGS_ASN_LIST_COUNT(E_RABToBeModifiedListBearerModInd);
    if (num_endpoints > (int)OGS_ARRAY_SIZE(endpoints)) {
        ogs_error("Too many E-RAB items [%d]", num_endpoints);
        r = s1ap_send_error_indication2(mme_ue,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    for (i = 0; i < num_endpoints; i++) {
        S1AP_E_RABToBeModifiedItemBearerModIndIEs_t *item = NULL;
        S1AP_E_RABToBeModifiedItemBearerModInd_t *e_rab = NULL;

        mme_bearer_t *bearer = NULL;

        item = OGS_ASN_LIST_GET(E_RABToBeModifiedListBearerModInd, i);
        if (!item) {
            ogs_error("No S1AP_E_RABToBeModifiedItemBearerModIndIEs_t");
            r = s1ap_send_error_indication2(mme_ue,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        e_rab = item->value.choice.E_RABToBeModifiedItemBearerModInd;
        if (!e_rab) {
            ogs_error("No E_RABToBeModifiedItemBearerModInd");
            r = s1ap_send_error_indication2(mme_ue,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
        if (!bearer) {
            ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        if (e_rab->dL_GTP_TEID.size != sizeof(endpoints[i].teid)) {
            ogs_error("Invalid e_rab->dL_GTP_TEID.size = %d (expected %d)",
                    (int)e_rab->dL_GTP_TEID.size,
                    (int)sizeof(endpoints[i].teid));
            r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        rv = ogs_asn_BIT_STRING_to_ip(
                &e_rab->transportLayerAddress, &endpoints[i].ip);
        if (rv != OGS_OK) {
            ogs_error("No transportLayerAddress [%d]",
                    (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication2(mme_ue,
                    S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        endpoints[i].bearer = bearer;
        memcpy(&endpoints[i].teid, e_rab->dL_GTP_TEID.buf,
                sizeof(endpoints[i].teid));
        endpoints[i].teid = be32toh(endpoints[i].teid);

        ogs_log_hexdump(OGS_LOG_DEBUG,
                e_rab->transportLayerAddress.buf,
                e_rab->transportLayerAddress.size);
    }

    ogs_list_init(&mme_ue->bearer_to_modify_list);
    for (i = 0; i < num_endpoints; i++) {
        mme_bearer_t *bearer = endpoints[i].bearer;

        apply_enb_s1u_endpoint(mme_ue, &endpoints[i]);

        if (ogs_list_exists(
                    &mme_ue->bearer_to_modify_list,
                    &bearer->to_modify_node) == false)
            ogs_list_add(
                    &mme_ue->bearer_to_modify_list, &bearer->to_modify_node);
        else
            ogs_warn("Bearer [%d] Duplicated", bearer->ebi);
    }

    if (ogs_list_count(&mme_ue->bearer_to_modify_list)) {
        ogs_assert(OGS_OK == mme_gtp_send_modify_bearer_request(
                    enb_ue, mme_ue, 0, OGS_GTP_MODIFY_IN_E_RAB_MODIFICATION));
    }
}

void s1ap_handle_enb_direct_information_transfer(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_ENBDirectInformationTransfer_t *ENBDirectInformationTransfer = NULL;

    S1AP_ENBDirectInformationTransferIEs_t *ie = NULL;
    S1AP_Inter_SystemInformationTransferType_t *Inter_SystemInformationTransferType = NULL;

    S1AP_RIMTransfer_t *RIMTransfer = NULL;
    S1AP_RIMInformation_t *RIMInformation = NULL;
    S1AP_RIMRoutingAddress_t *RIMRoutingAddress = NULL;
    struct S1AP_GERAN_Cell_ID *geran_cell_id = NULL;
    ogs_plmn_id_t plmn_id;
    ogs_nas_rai_t rai;
    uint16_t cell_id;
    int i, r;
    mme_sgsn_t *sgsn = NULL;

    ogs_assert(enb);
    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    ENBDirectInformationTransfer = initiatingMessage->value.choice.ENBDirectInformationTransfer;
    ogs_assert(ENBDirectInformationTransfer);

    ogs_info("Rx eNB DIRECT INFORMATION TRANSFER");

    for (i = 0;
            i < OGS_ASN_LIST_COUNT(ENBDirectInformationTransfer->protocolIEs);
            i++) {
        ie = OGS_ASN_LIST_GET(ENBDirectInformationTransfer->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_Inter_SystemInformationTransferTypeEDT:
            Inter_SystemInformationTransferType =
                ie->value.choice.Inter_SystemInformationTransferType;
            break;
        default:
            break;
        }
    }

    /*
     * Clang scan-build SA:
     * NULL pointer dereference if protocolIEs list becomes empty above.
     */
    if (!Inter_SystemInformationTransferType) {
        ogs_warn("No Inter_SystemInformationTransferType");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }


    RIMTransfer = Inter_SystemInformationTransferType->choice.rIMTransfer;
    if (!RIMTransfer) {
        ogs_warn("No RIMTransfer");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    RIMInformation = &RIMTransfer->rIMInformation;
    RIMRoutingAddress = RIMTransfer->rIMRoutingAddress; /* optional */

    if (!RIMRoutingAddress) {
        ogs_warn("Rx eNB DIRECT INFORMATION TRANSFER without RIM Routing Address IE!");
        goto forward_to_default_sgsn;
    }

    switch (RIMRoutingAddress->present) {
    case S1AP_RIMRoutingAddress_PR_gERAN_Cell_ID:
        geran_cell_id = RIMRoutingAddress->choice.gERAN_Cell_ID;
        if (!geran_cell_id) {
            ogs_error("No gERAN_Cell_ID");
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        if (!geran_cell_id->lAI) {
            ogs_error("No geran_cell_id->lAI");
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        if (geran_cell_id->lAI->pLMNidentity.size != sizeof(plmn_id)) {
            ogs_error("Invalid geran_cell_id->lAI->pLMNidentity.size = %d "
                    "(expected %d)",
                    (int)geran_cell_id->lAI->pLMNidentity.size,
                    (int)sizeof(plmn_id));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        if (geran_cell_id->lAI->lAC.size != sizeof(uint16_t)) {
            ogs_error("Invalid geran_cell_id->lAI->lAC.size = %d "
                    "(expected %d)",
                    (int)geran_cell_id->lAI->lAC.size,
                    (int)sizeof(uint16_t));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        if (geran_cell_id->cI.size != sizeof(uint16_t)) {
            ogs_error("Invalid geran_cell_id->cI.size = %d "
                    "(expected %d)",
                    (int)geran_cell_id->cI.size,
                    (int)sizeof(uint16_t));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        memcpy(&plmn_id, geran_cell_id->lAI->pLMNidentity.buf, sizeof(plmn_id));
        ogs_nas_from_plmn_id(&rai.lai.nas_plmn_id, &plmn_id);
        memcpy(&rai.lai.lac, geran_cell_id->lAI->lAC.buf, sizeof(uint16_t));
        rai.lai.lac = be16toh(rai.lai.lac);
        rai.rac = *geran_cell_id->rAC.buf;
        memcpy(&cell_id, geran_cell_id->cI.buf, sizeof(uint16_t));
        cell_id = be16toh(cell_id);
            ogs_info("    RAI[MCC:%u MNC:%u LAC:%u RAC:%u] CI[%u]",
                      ogs_plmn_id_mcc(&plmn_id), ogs_plmn_id_mnc(&plmn_id),
                      rai.lai.lac, rai.rac, cell_id);
        sgsn = mme_sgsn_find_by_routing_address(&rai, cell_id);
        if (sgsn) {
            mme_gtp1_send_ran_information_relay(
                sgsn, RIMInformation->buf, RIMInformation->size,
            &rai, cell_id);
        } else {
            ogs_warn("No SGSN to forward RIM message! RAI[MCC:%u MNC:%u LAC:%u RAC:%u] CI[%u]",
                      ogs_plmn_id_mcc(&plmn_id), ogs_plmn_id_mnc(&plmn_id),
                      rai.lai.lac, rai.rac, cell_id);
        }
        break;
    case S1AP_RIMRoutingAddress_PR_targetRNC_ID:
        ogs_warn("Rx empty RIM Routing Address 'RNC_ID' not implemented!");
        break;
    case S1AP_RIMRoutingAddress_PR_eHRPD_Sector_ID:
        ogs_warn("Rx empty RIM Routing Address 'eHRPD_Sector_ID' not implemented!");
        break;
    case S1AP_RIMRoutingAddress_PR_NOTHING:
        ogs_warn("Rx empty RIM Routing Address!");
        goto forward_to_default_sgsn;
    default:
        ogs_warn("Rx unknown RIM Routing Address type %u!", RIMRoutingAddress->present);
        break;
    }

    return;

forward_to_default_sgsn:
    sgsn = mme_sgsn_find_by_default_routing_address();
    if (!sgsn)
        return;
    mme_gtp1_send_ran_information_relay(
        sgsn, RIMInformation->buf, RIMInformation->size,
        NULL, 0);
}

void s1ap_handle_path_switch_request(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r, rv;
    enb_s1u_endpoint_t endpoints[S1AP_maxnoofE_RABs];
    int num_endpoints;
    char buf[OGS_ADDRSTRLEN];

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_PathSwitchRequest_t *PathSwitchRequest = NULL;

    S1AP_PathSwitchRequestIEs_t *ie = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    struct S1AP_E_RABToBeSwitchedDLList *E_RABToBeSwitchedDLList = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_EUTRAN_CGI_t *EUTRAN_CGI = NULL;
    S1AP_TAI_t *TAI = NULL;
    S1AP_UESecurityCapabilities_t *UESecurityCapabilities = NULL;

    S1AP_PLMNidentity_t *pLMNidentity = NULL;
    S1AP_CellIdentity_t *cell_ID = NULL;
    S1AP_TAC_t *tAC = NULL;
    S1AP_EncryptionAlgorithms_t    *encryptionAlgorithms = NULL;
    S1AP_IntegrityProtectionAlgorithms_t *integrityProtectionAlgorithms = NULL;
    uint16_t eea = 0, eia = 0;
    uint8_t received_eea = 0, received_eia = 0;
    bool ue_security_capability_mismatch = false;

    enb_ue_t *enb_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_eps_tai_t tai;
    int served_tai_index = 0;

    sgw_relocation_e relocation;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    PathSwitchRequest = initiatingMessage->value.choice.PathSwitchRequest;
    ogs_assert(PathSwitchRequest);

    ogs_info("PathSwitchRequest");

    for (i = 0; i < OGS_ASN_LIST_COUNT(PathSwitchRequest->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(PathSwitchRequest->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABToBeSwitchedDLList:
            E_RABToBeSwitchedDLList = ie->value.choice.E_RABToBeSwitchedDLList;
            break;
        case S1AP_ProtocolIE_ID_id_SourceMME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_EUTRAN_CGI:
            EUTRAN_CGI = ie->value.choice.EUTRAN_CGI;
            break;
        case S1AP_ProtocolIE_ID_id_TAI:
            TAI = ie->value.choice.TAI;
            break;
        case S1AP_ProtocolIE_ID_id_UESecurityCapabilities:
            UESecurityCapabilities = ie->value.choice.UESecurityCapabilities;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    enb_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!enb_ue) {
        ogs_error("Cannot find UE from sourceMME-UE-S1AP-ID[%d] and eNB[%s:%d]",
                (int)*MME_UE_S1AP_ID,
                OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

        r = s1ap_send_path_switch_failure(
                enb, *ENB_UE_S1AP_ID, *MME_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /*
     * enb_ue_switch_to_enb() requires the source eNB. The MME removes
     * enb_ue together with its eNB when the S1 association is lost
     * (mme_gtp_send_release_all_ue_in_enb()), so this is not expected
     * today; keep the same check as ngap_handle_path_switch_request()
     * rather than dereference a removed eNB.
     */
    if (!mme_enb_find_by_id(enb_ue->enb_id)) {
        ogs_error("[%d] eNB has already been removed : "
                "ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
                enb_ue->enb_id,
                enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

        r = s1ap_send_path_switch_failure(
                enb, *ENB_UE_S1AP_ID, *MME_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_info("    OLD ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    if (!EUTRAN_CGI) {
        ogs_error("No EUTRAN_CGI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TAI) {
        ogs_error("No TAI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(tai.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(tai.tac));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&tai.plmn_id, pLMNidentity->buf, sizeof(tai.plmn_id));
    memcpy(&tai.tac, tAC->buf, sizeof(tai.tac));
    tai.tac = be16toh(tai.tac);

    /* Check TAI */
    served_tai_index = mme_find_served_tai(&tai);
    if (served_tai_index < 0) {
        ogs_error("Cannot find Served TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&tai.plmn_id), tai.tac);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    ogs_debug("    SERVED_TAI_INDEX[%d]", served_tai_index);

    if (!E_RABToBeSwitchedDLList) {
        ogs_error("No E_RABToBeSwitchedDLList");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        r = s1ap_send_path_switch_failure(
                enb, *ENB_UE_S1AP_ID, *MME_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        return;
    }

    /*
     * An S1 handover leg can still reference the MME UE after the
     * active S1 connection has been released or moved to another leg.
     */
    if (mme_ue->enb_ue_id != enb_ue->id) {
        ogs_error("Inactive S1 context for path switch "
                "[MME_UE_S1AP_ID:%lld]", (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_path_switch_failure(
                enb, *ENB_UE_S1AP_ID, *MME_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        return;
    }

    mme_ue->send_ue_security_capability_in_path_switch_ack = false;

    if (!SECURITY_CONTEXT_IS_VALID(mme_ue)) {
        ogs_error("No Security Context");
        r = s1ap_send_path_switch_failure(
                enb, *ENB_UE_S1AP_ID, *MME_UE_S1AP_ID,
                S1AP_Cause_PR_nas, S1AP_CauseNas_authentication_failure);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_info("    OLD TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&mme_ue->tai.plmn_id),
            mme_ue->tai.tac);
    ogs_info("    OLD E_CGI[PLMN_ID:%06x,CELL_ID:0x%x]",
            ogs_plmn_id_hexdump(&mme_ue->e_cgi.plmn_id),
            mme_ue->e_cgi.cell_id);

    if (!UESecurityCapabilities) {
        ogs_error("No UESecurityCapabilities");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.tai.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(enb_ue->saved.tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(enb_ue->saved.tai.tac));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    pLMNidentity = &EUTRAN_CGI->pLMNidentity;
    if (pLMNidentity->size != sizeof(enb_ue->saved.e_cgi.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(enb_ue->saved.e_cgi.plmn_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    cell_ID = &EUTRAN_CGI->cell_ID;
    if (cell_ID->size != sizeof(enb_ue->saved.e_cgi.cell_id)) {
        ogs_error("Invalid cell_ID->size = %d (expected %d)",
                (int)cell_ID->size,
                (int)sizeof(enb_ue->saved.e_cgi.cell_id));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    encryptionAlgorithms =
        &UESecurityCapabilities->encryptionAlgorithms;
    integrityProtectionAlgorithms =
        &UESecurityCapabilities->integrityProtectionAlgorithms;

    if (encryptionAlgorithms->size != sizeof(eea)) {
        ogs_error("Invalid encryptionAlgorithms->size = %d (expected %d)",
                (int)encryptionAlgorithms->size,
                (int)sizeof(eea));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    /*
     * The MME shall verify that the UE security capabilities received
     * from the target eNB are the same as the UE security capabilities
     * locally stored in the MME.
     *
     * If there is a mismatch, the MME shall send its locally stored
     * UE security capabilities to the target eNB in the
     * Path Switch Request Acknowledge message.
     *
     * Therefore, do not overwrite mme_ue->ue_network_capability
     * with the value received in PathSwitchRequest.
     */
    memcpy(&eea, encryptionAlgorithms->buf, sizeof(eea));
    eea = be16toh(eea);
    received_eea = eea >> 9;

    if (integrityProtectionAlgorithms->size != sizeof(eia)) {
        ogs_error("Invalid integrityProtectionAlgorithms->size = %d "
                "(expected %d)",
                (int)integrityProtectionAlgorithms->size,
                (int)sizeof(eia));
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&eia, integrityProtectionAlgorithms->buf, sizeof(eia));
    eia = be16toh(eia);
    received_eia = eia >> 9;

    if (received_eea != (mme_ue->ue_network_capability.eea & 0x7f) ||
        received_eia != (mme_ue->ue_network_capability.eia & 0x7f)) {
        ue_security_capability_mismatch = true;
    }

    /* Validate all E-RABs before switching the serving eNB. */
    num_endpoints = OGS_ASN_LIST_COUNT(E_RABToBeSwitchedDLList);
    if (num_endpoints > (int)OGS_ARRAY_SIZE(endpoints)) {
        ogs_error("Too many E-RAB items [%d]", num_endpoints);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    for (i = 0; i < num_endpoints; i++) {
        S1AP_E_RABToBeSwitchedDLItemIEs_t *item = NULL;
        S1AP_E_RABToBeSwitchedDLItem_t *e_rab = NULL;

        mme_bearer_t *bearer = NULL;

        item = OGS_ASN_LIST_GET(E_RABToBeSwitchedDLList, i);
        if (!item) {
            ogs_error("No S1AP_E_RABToBeSwitchedDLItemIEs_t");
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID, S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        e_rab = item->value.choice.E_RABToBeSwitchedDLItem;
        if (!e_rab) {
            ogs_error("No E_RABToBeSwitchedDLItem");
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID, S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
        if (!bearer) {
            ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID, S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        if (e_rab->gTP_TEID.size != sizeof(endpoints[i].teid)) {
            ogs_error("Invalid e_rab->gTP_TEID.size = %d (expected %d)",
                    (int)e_rab->gTP_TEID.size,
                    (int)sizeof(endpoints[i].teid));
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID, S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        rv = ogs_asn_BIT_STRING_to_ip(
                &e_rab->transportLayerAddress, &endpoints[i].ip);
        if (rv != OGS_OK) {
            ogs_error("No transportLayerAddress [%d]",
                    (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID, S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        endpoints[i].bearer = bearer;
        memcpy(&endpoints[i].teid, e_rab->gTP_TEID.buf,
                sizeof(endpoints[i].teid));
        endpoints[i].teid = be32toh(endpoints[i].teid);

        ogs_log_hexdump(OGS_LOG_DEBUG,
                e_rab->transportLayerAddress.buf,
                e_rab->transportLayerAddress.size);
    }

    /* Update ENB-UE-S1AP-ID */
    enb_ue->enb_ue_s1ap_id = *ENB_UE_S1AP_ID;

    /* Change enb_ue to the NEW eNB after mandatory IE validation */
    enb_ue_switch_to_enb(enb_ue, enb);

    ogs_info("    NEW ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);

    pLMNidentity = &TAI->pLMNidentity;
    memcpy(&enb_ue->saved.tai.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.tai.plmn_id));
    tAC = &TAI->tAC;
    memcpy(&enb_ue->saved.tai.tac, tAC->buf, sizeof(enb_ue->saved.tai.tac));
    enb_ue->saved.tai.tac = be16toh(enb_ue->saved.tai.tac);

    pLMNidentity = &EUTRAN_CGI->pLMNidentity;
    memcpy(&enb_ue->saved.e_cgi.plmn_id, pLMNidentity->buf,
            sizeof(enb_ue->saved.e_cgi.plmn_id));
    cell_ID = &EUTRAN_CGI->cell_ID;
    memcpy(&enb_ue->saved.e_cgi.cell_id, cell_ID->buf,
            sizeof(enb_ue->saved.e_cgi.cell_id));
    enb_ue->saved.e_cgi.cell_id = (be32toh(enb_ue->saved.e_cgi.cell_id) >> 4);

    ogs_info("    TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&enb_ue->saved.tai.plmn_id),
            enb_ue->saved.tai.tac);
    ogs_info("    E_CGI[PLMN_ID:%06x,CELL_ID:0x%x]",
            ogs_plmn_id_hexdump(&enb_ue->saved.e_cgi.plmn_id),
            enb_ue->saved.e_cgi.cell_id);

    /* Copy Stream-No/TAI/ECGI from enb_ue */
    mme_ue->enb_ostream_id = enb_ue->enb_ostream_id;
    memcpy(&mme_ue->tai, &enb_ue->saved.tai, sizeof(ogs_eps_tai_t));
    memcpy(&mme_ue->e_cgi, &enb_ue->saved.e_cgi, sizeof(ogs_e_cgi_t));
    mme_ue->ue_location_timestamp = ogs_time_now();

    if (ue_security_capability_mismatch) {
        mme_ue->send_ue_security_capability_in_path_switch_ack = true;

        ogs_warn("[%s] UE Security Capability mismatch in "
                "PathSwitchRequest",
                MME_UE_HAVE_IMSI(mme_ue) ? mme_ue->imsi_bcd : "Unknown");
        ogs_warn("    Stored  EEA[0x%x] EIA[0x%x]",
                mme_ue->ue_network_capability.eea,
                mme_ue->ue_network_capability.eia);
        ogs_warn("    Received EEA[0x%x] EIA[0x%x]",
                received_eea, received_eia);
    }

    ogs_list_init(&mme_ue->bearer_to_modify_list);
    for (i = 0; i < num_endpoints; i++) {
        mme_bearer_t *bearer = endpoints[i].bearer;

        apply_enb_s1u_endpoint(mme_ue, &endpoints[i]);

        if (ogs_list_exists(
                    &mme_ue->bearer_to_modify_list,
                    &bearer->to_modify_node) == false)
            ogs_list_add(
                    &mme_ue->bearer_to_modify_list, &bearer->to_modify_node);
        else
            ogs_warn("Bearer [%d] Duplicated", bearer->ebi);
    }

    /*
     * Update Security Context (NextHop)
     *
     * Defer NH/NCC derivation until every E-RAB in the PathSwitchRequest
     * has been validated. An unknown E-RAB ID (or malformed GTP-TEID /
     * transportLayerAddress) returns an ErrorIndication in the loop above;
     * advancing the NextHop chain before that point would desynchronize
     * the {NH, NCC} with the eNB with no rollback (TS 33.401 7.2.8).
     */
    mme_ue->nhcc++;
    ogs_kdf_nh_enb(mme_ue->kasme, mme_ue->nh, mme_ue->nh);

    relocation = sgw_ue_check_if_relocated(mme_ue);
    if (relocation == SGW_WITHOUT_RELOCATION) {
        if (ogs_list_count(&mme_ue->bearer_to_modify_list)) {
            ogs_assert(OGS_OK == mme_gtp_send_modify_bearer_request(
                    enb_ue, mme_ue, 1, OGS_GTP_MODIFY_IN_PATH_SWITCH_REQUEST));
        }
    } else if (relocation == SGW_WITH_RELOCATION) {
        mme_sess_t *sess = NULL;

        ogs_list_for_each(&mme_ue->sess_list, sess) {
            GTP_COUNTER_INCREMENT(
                mme_ue, GTP_COUNTER_CREATE_SESSION_BY_PATH_SWITCH);

            ogs_assert(OGS_OK ==
                mme_gtp_send_create_session_request(
                    enb_ue, sess, OGS_GTP_CREATE_IN_PATH_SWITCH_REQUEST));
        }
    } else if (relocation == SGW_HAS_ALREADY_BEEN_RELOCATED) {
        ogs_error("SGW has already been relocated");
    }

}

void s1ap_handle_enb_configuration_transfer(
        mme_enb_t *enb, ogs_s1ap_message_t *message, ogs_pkbuf_t *pkbuf)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_ENBConfigurationTransfer_t *ENBConfigurationTransfer = NULL;

    S1AP_ENBConfigurationTransferIEs_t *ie = NULL;
    S1AP_SONConfigurationTransfer_t *SONConfigurationTransfer = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    ENBConfigurationTransfer =
        initiatingMessage->value.choice.ENBConfigurationTransfer;
    ogs_assert(ENBConfigurationTransfer);

    ogs_debug("ENBConfigurationTransfer");
    for (i = 0; i < OGS_ASN_LIST_COUNT(ENBConfigurationTransfer->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(ENBConfigurationTransfer->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_SONConfigurationTransferECT:
            SONConfigurationTransfer =
                ie->value.choice.SONConfigurationTransfer;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (SONConfigurationTransfer) {
        S1AP_TargeteNB_ID_t *targeteNB_ID =
            SONConfigurationTransfer->targeteNB_ID;
        S1AP_SourceeNB_ID_t *sourceeNB_ID =
            SONConfigurationTransfer->sourceeNB_ID;

        mme_enb_t *target_enb = NULL;
        uint32_t source_enb_id, target_enb_id;
        uint16_t source_tac, target_tac;

        if (!sourceeNB_ID || !targeteNB_ID ||
                !sourceeNB_ID->global_ENB_ID ||
                !sourceeNB_ID->global_ENB_ID->eNB_ID ||
                !sourceeNB_ID->selected_TAI ||
                !targeteNB_ID->global_ENB_ID ||
                !targeteNB_ID->global_ENB_ID->eNB_ID ||
                !targeteNB_ID->selected_TAI) {
            ogs_error("Invalid SONConfigurationTransfer");
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_targetID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        if (ogs_s1ap_ENB_ID_to_uint32(
                    sourceeNB_ID->global_ENB_ID->eNB_ID,
                    &source_enb_id) != OGS_OK ||
                ogs_s1ap_ENB_ID_to_uint32(
                    targeteNB_ID->global_ENB_ID->eNB_ID,
                    &target_enb_id) != OGS_OK) {
            ogs_error("Invalid or unsupported SONConfigurationTransfer eNB-ID");
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        /* TS 36.413 8.15.2.1: preserve the origin of the relayed SON
         * information by binding its source ID to the sending association. */
        if (!enb->enb_id_presence || source_enb_id != enb->enb_id ||
                sourceeNB_ID->global_ENB_ID->eNB_ID->present !=
                    enb->enb_id_type ||
                !sourceeNB_ID->global_ENB_ID->pLMNidentity.buf ||
                sourceeNB_ID->global_ENB_ID->pLMNidentity.size !=
                    sizeof(enb->plmn_id) ||
                memcmp(sourceeNB_ID->global_ENB_ID->pLMNidentity.buf,
                    &enb->plmn_id, sizeof(enb->plmn_id)) != 0) {
            ogs_error("Source Global eNB ID mismatch: "
                    "received ENB_ID[%d:0x%x] PLMN[0x%06x] "
                    "registered ENB_ID[%d:0x%x] PLMN[0x%06x]",
                    sourceeNB_ID->global_ENB_ID->eNB_ID->present,
                    source_enb_id,
                    sourceeNB_ID->global_ENB_ID->pLMNidentity.buf &&
                    sourceeNB_ID->global_ENB_ID->pLMNidentity.size ==
                        sizeof(enb->plmn_id) ?
                        ogs_plmn_id_hexdump(
                            sourceeNB_ID->global_ENB_ID->pLMNidentity.buf) :
                        0,
                    enb->enb_id_type, enb->enb_id,
                    ogs_plmn_id_hexdump(&enb->plmn_id));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            if (r != OGS_OK)
                ogs_error("s1ap_send_error_indication() failed [%d]", r);
            return;
        }

        if (sourceeNB_ID->selected_TAI->tAC.size != sizeof(source_tac)) {
            ogs_error("Invalid sourceeNB_ID->selected_TAI->tAC.size = %d "
                    "(expected %d)",
                    (int)sourceeNB_ID->selected_TAI->tAC.size,
                    (int)sizeof(source_tac));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_targetID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        if (targeteNB_ID->selected_TAI->tAC.size != sizeof(target_tac)) {
            ogs_error("Invalid targeteNB_ID->selected_TAI->tAC.size = %d "
                    "(expected %d)",
                    (int)targeteNB_ID->selected_TAI->tAC.size,
                    (int)sizeof(target_tac));
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_targetID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        memcpy(&source_tac, sourceeNB_ID->selected_TAI->tAC.buf,
                sizeof(source_tac));
        source_tac = be16toh(source_tac);
        memcpy(&target_tac, targeteNB_ID->selected_TAI->tAC.buf,
                sizeof(target_tac));
        target_tac = be16toh(target_tac);

        ogs_debug("    Source : ENB_ID[%s:%d], TAC[%d]",
                sourceeNB_ID->global_ENB_ID->eNB_ID->present ==
                    S1AP_ENB_ID_PR_homeENB_ID ? "Home" :
                sourceeNB_ID->global_ENB_ID->eNB_ID->present ==
                    S1AP_ENB_ID_PR_macroENB_ID ? "Macro" : "Others",
                source_enb_id, source_tac);
        ogs_debug("    Target : ENB_ID[%s:%d], TAC[%d]",
                targeteNB_ID->global_ENB_ID->eNB_ID->present ==
                    S1AP_ENB_ID_PR_homeENB_ID ? "Home" :
                targeteNB_ID->global_ENB_ID->eNB_ID->present ==
                    S1AP_ENB_ID_PR_macroENB_ID ? "Macro" : "Others",
                target_enb_id, target_tac);

        target_enb = mme_enb_find_by_enb_id(target_enb_id);
        if (target_enb == NULL) {
            ogs_error("eNB configuration transfer : "
                        "cannot find target eNB-id[0x%x]", target_enb_id);
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_targetID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        r = s1ap_send_mme_configuration_transfer(
                target_enb, SONConfigurationTransfer);
        ogs_expect(r == OGS_OK);
        /* ogs_asn_copy_ie() could be failed from received packet.
         * So we should not use ogs_assert(r != OGS_ERROR).*/
    }
}

static void s1ap_handle_handover_required_intralte(enb_ue_t *source_ue,
                S1AP_Cause_t *Cause, S1AP_TargetID_t *TargetID,
                S1AP_Source_ToTarget_TransparentContainer_t *Source_ToTarget_TransparentContainer)
{
    mme_enb_t *target_enb = NULL;
    uint32_t target_enb_id = 0;
    mme_ue_t *mme_ue = NULL;
    int r;

    ogs_assert(source_ue);
    ogs_assert(Cause);
    ogs_assert(TargetID);
    ogs_assert(Source_ToTarget_TransparentContainer);

    switch (TargetID->present) {
    case S1AP_TargetID_PR_targeteNB_ID:
        if (ogs_s1ap_ENB_ID_to_uint32(
                    TargetID->choice.targeteNB_ID->global_ENB_ID->eNB_ID,
                    &target_enb_id) != OGS_OK) {
            ogs_error("Invalid or unsupported target eNB-ID");
            r = s1ap_send_handover_preparation_failure(source_ue,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }
        break;
    default:
        ogs_error("Not implemented(%d)", TargetID->present);
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_enb = mme_enb_find_by_enb_id(target_enb_id);
    if (target_enb == NULL) {
        ogs_error("Handover required : cannot find target eNB-id[0x%x]",
                    target_enb_id);
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_targetID);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    mme_ue = mme_ue_find_by_id(source_ue->mme_ue_id);
    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    if (!SECURITY_CONTEXT_IS_VALID(mme_ue)) {
        ogs_error("No Security Context");
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_nas, S1AP_CauseNas_authentication_failure);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!SESSION_CONTEXT_IS_AVAILABLE(mme_ue)) {
        ogs_error("No Session Context : IMSI[%s]", mme_ue->imsi_bcd);
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_nas, S1AP_CauseNas_authentication_failure);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!ACTIVE_EPS_BEARERS_IS_AVAIABLE(mme_ue)) {
        ogs_error("No active EPS bearers : IMSI[%s]", mme_ue->imsi_bcd);
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_nas, S1AP_CauseNas_authentication_failure);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue->handover_type = S1AP_HandoverType_intralte;

    mme_ue->nhcc++;
    ogs_kdf_nh_enb(mme_ue->kasme, mme_ue->nh, mme_ue->nh);

    r = s1ap_send_handover_request(
            source_ue, target_enb, &source_ue->handover_type, Cause,
            Source_ToTarget_TransparentContainer);
    if (r == OGS_ERROR) {
        /*
         * HANDOVER REQUEST could not be built or sent to the target eNB,
         * e.g. a valid, opaque Source-ToTarget-TransparentContainer does
         * not fit in the local 32 KiB S1AP encode buffer.  Fail the
         * preparation towards the source with a target-side cause
         * instead of aborting the MME.
         */
        ogs_error("s1ap_send_handover_request() failed");
        r = s1ap_send_handover_preparation_failure(source_ue,
            S1AP_Cause_PR_radioNetwork,
            S1AP_CauseRadioNetwork_ho_failure_in_target_EPC_eNB_or_target_system);
        ogs_expect(r == OGS_OK);
        return;
    }
    ogs_expect(r == OGS_OK);
}

void s1ap_handle_handover_required(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_HandoverRequired_t *HandoverRequired = NULL;

    S1AP_HandoverRequiredIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_HandoverType_t *HandoverType = NULL;
    S1AP_Cause_t *Cause = NULL;
    S1AP_TargetID_t *TargetID = NULL;
    S1AP_Source_ToTarget_TransparentContainer_t
        *Source_ToTarget_TransparentContainer = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    HandoverRequired = initiatingMessage->value.choice.HandoverRequired;
    ogs_assert(HandoverRequired);

    enb_ue_t *source_ue = NULL;

    ogs_debug("HandoverRequired");
    for (i = 0; i < OGS_ASN_LIST_COUNT(HandoverRequired->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(HandoverRequired->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_HandoverType:
            HandoverType = ie->value.choice.HandoverType;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        case S1AP_ProtocolIE_ID_id_TargetID:
            TargetID = ie->value.choice.TargetID;
            break;
        case S1AP_ProtocolIE_ID_id_Source_ToTarget_TransparentContainer:
            Source_ToTarget_TransparentContainer =
                ie->value.choice.Source_ToTarget_TransparentContainer;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!source_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (source_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)source_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);

    if (!HandoverType) {
        ogs_error("No HandoverType");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TargetID) {
        ogs_error("No TargetID");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TargetID->choice.targeteNB_ID) {
        ogs_error("No TargetID->choice.targeteNB_ID");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TargetID->choice.targeteNB_ID->global_ENB_ID) {
        ogs_error("No TargetID->choice.targeteNB_ID->global_ENB_ID");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TargetID->choice.targeteNB_ID->global_ENB_ID->eNB_ID) {
        ogs_error("No TargetID->choice.targeteNB_ID->global_ENB_ID->eNB_ID");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!Source_ToTarget_TransparentContainer) {
        ogs_error("No Source_ToTarget_TransparentContainer");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    switch (*HandoverType) {
    case S1AP_HandoverType_intralte:
        s1ap_handle_handover_required_intralte(
                source_ue, Cause, TargetID,
                Source_ToTarget_TransparentContainer);
        break;
    case S1AP_HandoverType_ltetoutran:
    case S1AP_HandoverType_ltetogeran:
    case S1AP_HandoverType_utrantolte:
    case S1AP_HandoverType_gerantolte:
    case S1AP_HandoverType_eps_to_5gs:
    case S1AP_HandoverType_fivegs_to_eps:
    default: /* Enumeration is extensible */
        ogs_error("Rx Handover Required HandoverType=%ld not implemented!", *HandoverType);
        r = s1ap_send_handover_preparation_failure(source_ue,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        break;
    }
}

void s1ap_handle_handover_request_ack(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r, rv;
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_HandoverRequestAcknowledge_t *HandoverRequestAcknowledge = NULL;

    S1AP_HandoverRequestAcknowledgeIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    struct S1AP_E_RABAdmittedList *E_RABAdmittedList = NULL;
    S1AP_Target_ToSource_TransparentContainer_t
        *Target_ToSource_TransparentContainer = NULL;

    enb_ue_t *source_ue = NULL;
    enb_ue_t *target_ue = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    HandoverRequestAcknowledge =
        successfulOutcome->value.choice.HandoverRequestAcknowledge;
    ogs_assert(HandoverRequestAcknowledge);

    ogs_debug("HandoverRequestAcknowledge");
    for (i = 0; i < OGS_ASN_LIST_COUNT(HandoverRequestAcknowledge->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(HandoverRequestAcknowledge->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_E_RABAdmittedList:
            E_RABAdmittedList = ie->value.choice.E_RABAdmittedList;
            break;
        case S1AP_ProtocolIE_ID_id_Target_ToSource_TransparentContainer:
            Target_ToSource_TransparentContainer =
                ie->value.choice.Target_ToSource_TransparentContainer;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!target_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (target_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)target_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!E_RABAdmittedList) {
        ogs_error("No E_RABAdmittedList");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!Target_ToSource_TransparentContainer) {
        ogs_error("No Target_ToSource_TransparentContainer");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_id(target_ue->source_ue_id);
    if (!source_ue) {
        ogs_error("No Source UE");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    mme_ue = mme_ue_find_by_id(source_ue->mme_ue_id);
    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);
    ogs_debug("    Target : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

    /* TS 36.413 10.4: a second acknowledge answers no request; ignore it */
    if (target_ue->enb_ue_s1ap_id != INVALID_UE_S1AP_ID) {
        ogs_error("Handover already acknowledged "
                "[ENB_UE_S1AP_ID:%d, MME_UE_S1AP_ID:%d]",
                target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);
        return;
    }

    /* Validate all E-RABs first so a rejected ACK leaves every bearer unchanged. */
    for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABAdmittedList); i++) {
        S1AP_E_RABAdmittedItemIEs_t *item = NULL;
        S1AP_E_RABAdmittedItem_t *e_rab = NULL;

        mme_bearer_t *bearer = NULL;
        ogs_ip_t ip;

        item = OGS_ASN_LIST_GET(E_RABAdmittedList, i);
        if (!item) {
            ogs_error("No S1AP_E_RABAdmittedItemIEs_t");
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        e_rab = item->value.choice.E_RABAdmittedItem;
        if (!e_rab) {
            ogs_error("No E_RABAdmittedItem");
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);
        if (!bearer) {
            ogs_error("No Bearer [%d]", (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                    S1AP_Cause_PR_radioNetwork,
                    S1AP_CauseRadioNetwork_unknown_E_RAB_ID);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        if (e_rab->gTP_TEID.size != sizeof(bearer->enb_s1u_teid)) {
            ogs_error("Invalid e_rab->gTP_TEID.size = %d (expected %d)",
                    (int)e_rab->gTP_TEID.size,
                    (int)sizeof(bearer->enb_s1u_teid));
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                    S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        rv = ogs_asn_BIT_STRING_to_ip(
                &e_rab->transportLayerAddress, &ip);
        if (rv != OGS_OK) {
            ogs_error("No transportLayerAddress [%d]",
                    (int)e_rab->e_RAB_ID);
            r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                    S1AP_Cause_PR_protocol,
                    S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        if (e_rab->dL_transportLayerAddress && e_rab->dL_gTP_TEID) {
            if (e_rab->dL_gTP_TEID->size != sizeof(bearer->enb_dl_teid)) {
                ogs_error("Invalid e_rab->dL_gTP_TEID.size = %d (expected %d)",
                        (int)e_rab->dL_gTP_TEID->size,
                        (int)sizeof(bearer->enb_dl_teid));
                r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

            rv = ogs_asn_BIT_STRING_to_ip(
                    e_rab->dL_transportLayerAddress, &ip);
            if (rv != OGS_OK) {
                ogs_error("No dL_transportLayerAddress [%d]",
                        (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

        }

        if (e_rab->uL_TransportLayerAddress && e_rab->uL_GTP_TEID) {
            if (e_rab->uL_GTP_TEID->size != sizeof(bearer->enb_ul_teid)) {
                ogs_error("Invalid e_rab->uL_GTP_TEID.size = %d (expected %d)",
                        (int)e_rab->uL_GTP_TEID->size,
                        (int)sizeof(bearer->enb_ul_teid));
                r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_semantic_error);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }
            rv = ogs_asn_BIT_STRING_to_ip(
                    e_rab->uL_TransportLayerAddress, &ip);
            if (rv != OGS_OK) {
                ogs_error("No uL_transportLayerAddress [%d]",
                        (int)e_rab->e_RAB_ID);
                r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID,
                    ENB_UE_S1AP_ID,
                        S1AP_Cause_PR_protocol,
                        S1AP_CauseProtocol_abstract_syntax_error_falsely_constructed_message);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                return;
            }

        }
    }

    /* All tunnel endpoints are valid; apply them to the bearers. */
    for (i = 0; i < OGS_ASN_LIST_COUNT(E_RABAdmittedList); i++) {
        S1AP_E_RABAdmittedItemIEs_t *item = NULL;
        S1AP_E_RABAdmittedItem_t *e_rab = NULL;

        mme_bearer_t *bearer = NULL;

        item = OGS_ASN_LIST_GET(E_RABAdmittedList, i);

        e_rab = item->value.choice.E_RABAdmittedItem;

        bearer = mme_bearer_find_by_ue_ebi(mme_ue, e_rab->e_RAB_ID);

        memcpy(&bearer->target_s1u_teid, e_rab->gTP_TEID.buf,
                sizeof(bearer->target_s1u_teid));
        bearer->target_s1u_teid = be32toh(bearer->target_s1u_teid);

        ogs_debug("UE[%s] EBI[%d] Update target_s1u_teid = 0x%x",
                mme_ue->imsi_bcd, bearer->ebi, bearer->target_s1u_teid);

        rv = ogs_asn_BIT_STRING_to_ip(
                &e_rab->transportLayerAddress, &bearer->target_s1u_ip);
        ogs_assert(rv == OGS_OK);

        ogs_log_hexdump(OGS_LOG_DEBUG,
                e_rab->transportLayerAddress.buf,
                e_rab->transportLayerAddress.size);
        ogs_debug("    IPv4(%d): 0x%x",
                bearer->target_s1u_ip.ipv4, bearer->target_s1u_ip.addr);
        ogs_debug("    IPv6(%d):", bearer->target_s1u_ip.ipv6);
        ogs_log_hexdump(OGS_LOG_DEBUG,
                bearer->target_s1u_ip.addr6, OGS_IPV6_LEN);

        if (e_rab->dL_transportLayerAddress && e_rab->dL_gTP_TEID) {
            memcpy(&bearer->enb_dl_teid, e_rab->dL_gTP_TEID->buf,
                    sizeof(bearer->enb_dl_teid));
            bearer->enb_dl_teid = be32toh(bearer->enb_dl_teid);

            ogs_debug("UE[%s] EBI[%d] Update enb_dl_teid = 0x%x",
                    mme_ue->imsi_bcd, bearer->ebi, bearer->enb_dl_teid);

            rv = ogs_asn_BIT_STRING_to_ip(
                    e_rab->dL_transportLayerAddress, &bearer->enb_dl_ip);
            ogs_assert(rv == OGS_OK);

            ogs_log_hexdump(OGS_LOG_DEBUG,
                    e_rab->dL_transportLayerAddress->buf,
                    e_rab->dL_transportLayerAddress->size);
            ogs_debug("    IPv4(%d): 0x%x",
                    bearer->enb_dl_ip.ipv4, bearer->enb_dl_ip.addr);
            ogs_debug("    IPv6(%d):", bearer->enb_dl_ip.ipv6);
            ogs_log_hexdump(OGS_LOG_DEBUG,
                    bearer->enb_dl_ip.addr6, OGS_IPV6_LEN);
        }

        if (e_rab->uL_TransportLayerAddress && e_rab->uL_GTP_TEID) {
            memcpy(&bearer->enb_ul_teid, e_rab->uL_GTP_TEID->buf,
                    sizeof(bearer->enb_ul_teid));
            bearer->enb_ul_teid = be32toh(bearer->enb_ul_teid);
            rv = ogs_asn_BIT_STRING_to_ip(
                    e_rab->uL_TransportLayerAddress, &bearer->enb_ul_ip);
            ogs_assert(rv == OGS_OK);

            ogs_log_hexdump(OGS_LOG_DEBUG,
                    e_rab->uL_TransportLayerAddress->buf,
                    e_rab->uL_TransportLayerAddress->size);
            ogs_debug("    IPv4(%d): 0x%x",
                    bearer->enb_ul_ip.ipv4, bearer->enb_ul_ip.addr);
            ogs_debug("    IPv6(%d):", bearer->enb_ul_ip.ipv6);
            ogs_log_hexdump(OGS_LOG_DEBUG,
                    bearer->enb_ul_ip.addr6, OGS_IPV6_LEN);
        }
    }

    /*
     * A valid ENB_UE_S1AP_ID marks this request as acknowledged.
     * Keep it unset until validation succeeds so a rejected ACK does
     * not cause a subsequent ACK to be discarded as a duplicate.
     */
    target_ue->enb_ue_s1ap_id = *ENB_UE_S1AP_ID;

    OGS_ASN_STORE_DATA(&mme_ue->container,
            Target_ToSource_TransparentContainer);

    if (mme_ue_have_indirect_tunnel(mme_ue) == true) {
        ogs_assert(OGS_OK ==
            mme_gtp_send_create_indirect_data_forwarding_tunnel_request(
                source_ue, mme_ue));
    } else {
        r = s1ap_send_handover_command(source_ue);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
    }
}

void s1ap_handle_handover_failure(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_UnsuccessfulOutcome_t *unsuccessfulOutcome = NULL;
    S1AP_HandoverFailure_t *HandoverFailure = NULL;

    S1AP_HandoverFailureIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_Cause_t *Cause = NULL;

    enb_ue_t *target_ue = NULL;
    enb_ue_t *source_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    unsuccessfulOutcome = message->choice.unsuccessfulOutcome;
    ogs_assert(unsuccessfulOutcome);
    HandoverFailure = unsuccessfulOutcome->value.choice.HandoverFailure;
    ogs_assert(HandoverFailure);

    ogs_debug("HandoverFailure");
    for (i = 0; i < OGS_ASN_LIST_COUNT(HandoverFailure->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(HandoverFailure->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!target_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (target_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)target_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /*
     * TS 36.413 8.4.2.2, 10.4: the acknowledge ended the Handover Resource
     * Allocation; a HANDOVER FAILURE after it answers no request
     */
    if (target_ue->enb_ue_s1ap_id != INVALID_UE_S1AP_ID) {
        ogs_error("Handover already acknowledged "
                "[ENB_UE_S1AP_ID:%d, MME_UE_S1AP_ID:%d]",
                target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);
        return;
    }

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_id(target_ue->source_ue_id);
    if (!source_ue) {
        ogs_error("No Source UE");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);
    ogs_debug("    Target : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

    r = s1ap_send_handover_preparation_failure(
            source_ue, Cause->present, Cause->choice.radioNetwork);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    r = s1ap_send_ue_context_release_command(
        target_ue, S1AP_Cause_PR_radioNetwork,
        S1AP_CauseRadioNetwork_ho_failure_in_target_EPC_eNB_or_target_system,
        S1AP_UE_CTX_REL_S1_HANDOVER_FAILURE, 0);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
}

void s1ap_handle_error_indication(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_ErrorIndication_t *ErrorIndication = NULL;

    S1AP_ErrorIndicationIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;

    enb_ue_t *target_ue = NULL;
    enb_ue_t *source_ue = NULL;

    ogs_assert(enb);
    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    ErrorIndication = initiatingMessage->value.choice.ErrorIndication;
    ogs_assert(ErrorIndication);

    ogs_warn("ErrorIndication");
    for (i = 0; i < OGS_ASN_LIST_COUNT(ErrorIndication->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(ErrorIndication->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        default:
            break;
        }
    }

    if (!MME_UE_S1AP_ID)
        return;

    target_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!target_ue || target_ue->enb_id != enb->id)
        return;

    /*
     * TS 36.413 8.4.1.3: an ERROR INDICATION from a target that has not
     * acknowledged fails the Handover Preparation
     */
    source_ue = enb_ue_find_by_id(target_ue->source_ue_id);
    if (!source_ue || target_ue->enb_ue_s1ap_id != INVALID_UE_S1AP_ID)
        return;

    /* TS 36.413 10.6: the target answered its release; release it */
    if (target_ue->ue_ctx_rel_action != S1AP_UE_CTX_REL_INVALID_ACTION) {
        s1ap_handle_ue_context_release_action(target_ue);
        return;
    }

    ogs_warn("    Handover preparation failed in target "
            "[MME_UE_S1AP_ID:%d]", target_ue->mme_ue_s1ap_id);

    enb_ue_source_deassociate_target(target_ue);
    enb_ue_remove(target_ue);

    r = s1ap_send_handover_preparation_failure(source_ue,
            S1AP_Cause_PR_radioNetwork,
            S1AP_CauseRadioNetwork_ho_failure_in_target_EPC_eNB_or_target_system);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);
}

void s1ap_handle_handover_cancel(mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_HandoverCancel_t *HandoverCancel = NULL;

    S1AP_HandoverCancelIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_Cause_t *Cause = NULL;

    enb_ue_t *source_ue = NULL;
    enb_ue_t *target_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    HandoverCancel = initiatingMessage->value.choice.HandoverCancel;
    ogs_assert(HandoverCancel);

    ogs_debug("HandoverCancel");
    for (i = 0; i < OGS_ASN_LIST_COUNT(HandoverCancel->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(HandoverCancel->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!source_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (source_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)source_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_ue = enb_ue_find_by_id(source_ue->target_ue_id);
    if (!target_ue) {
        ogs_error("No Target UE");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);
    ogs_debug("    Target : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

    r = s1ap_send_ue_context_release_command(
            target_ue, S1AP_Cause_PR_radioNetwork,
            S1AP_CauseRadioNetwork_handover_cancelled,
            S1AP_UE_CTX_REL_S1_HANDOVER_CANCEL, 0);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    ogs_debug("Handover Cancel : UE[eNB-UE-S1AP-ID(%d)] --> eNB[%s:%d]",
            source_ue->enb_ue_s1ap_id,
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);
}

void s1ap_handle_enb_status_transfer(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_ENBStatusTransfer_t *ENBStatusTransfer = NULL;

    S1AP_ENBStatusTransferIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_ENB_StatusTransfer_TransparentContainer_t
        *ENB_StatusTransfer_TransparentContainer = NULL;

    enb_ue_t *source_ue = NULL, *target_ue = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    ENBStatusTransfer = initiatingMessage->value.choice.ENBStatusTransfer;
    ogs_assert(ENBStatusTransfer);

    ogs_debug("ENBStatusTransfer");
    for (i = 0; i < OGS_ASN_LIST_COUNT(ENBStatusTransfer->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(ENBStatusTransfer->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_StatusTransfer_TransparentContainer:
            ENB_StatusTransfer_TransparentContainer =
                ie->value.choice.ENB_StatusTransfer_TransparentContainer;
            break;
        default:
            break;
        }
    }
    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {

        /*
         * The test code is using this problem,
         * so we use WARN here instead of ERROR.
         */
        ogs_warn("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);

        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!source_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (source_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)source_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!ENB_StatusTransfer_TransparentContainer) {
        ogs_error("No ENB_StatusTransfer_TransparentContainer");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_ue = enb_ue_find_by_id(source_ue->target_ue_id);
    if (!target_ue) {
        ogs_error("No Target UE");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);
    ogs_debug("    Target : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

    r = s1ap_send_mme_status_transfer(target_ue,
            ENB_StatusTransfer_TransparentContainer);
    ogs_expect(r == OGS_OK);
    /* ogs_asn_copy_ie() could be failed from received packet.
     * So we should not use ogs_assert(r != OGS_ERROR).*/
}

void s1ap_handle_handover_notification(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_HandoverNotify_t *HandoverNotify = NULL;

    S1AP_HandoverNotifyIEs_t *ie = NULL;
    S1AP_MME_UE_S1AP_ID_t *MME_UE_S1AP_ID = NULL;
    S1AP_ENB_UE_S1AP_ID_t *ENB_UE_S1AP_ID = NULL;
    S1AP_EUTRAN_CGI_t *EUTRAN_CGI = NULL;
    S1AP_TAI_t *TAI = NULL;

    S1AP_PLMNidentity_t *pLMNidentity = NULL;
    S1AP_CellIdentity_t *cell_ID = NULL;
    S1AP_TAC_t *tAC = NULL;

    enb_ue_t *source_ue = NULL;
    enb_ue_t *target_ue = NULL;
    mme_ue_t *mme_ue = NULL;
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    HandoverNotify = initiatingMessage->value.choice.HandoverNotify;
    ogs_assert(HandoverNotify);

    ogs_debug("HandoverNotify");
    for (i = 0; i < OGS_ASN_LIST_COUNT(HandoverNotify->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(HandoverNotify->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_MME_UE_S1AP_ID:
            MME_UE_S1AP_ID = ie->value.choice.MME_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_eNB_UE_S1AP_ID:
            ENB_UE_S1AP_ID = ie->value.choice.ENB_UE_S1AP_ID;
            break;
        case S1AP_ProtocolIE_ID_id_EUTRAN_CGI:
            EUTRAN_CGI = ie->value.choice.EUTRAN_CGI;
            break;
        case S1AP_ProtocolIE_ID_id_TAI:
            TAI = ie->value.choice.TAI;
            break;
        default:
            break;
        }
    }
    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!ENB_UE_S1AP_ID) {
        ogs_error("No ENB_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (*ENB_UE_S1AP_ID > 0x00ffffff) {
        ogs_error("Invalid ENB_UE_S1AP_ID [%lx]", *ENB_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!MME_UE_S1AP_ID) {
        ogs_error("No MME_UE_S1AP_ID");
        r = s1ap_send_error_indication(enb, NULL, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    target_ue = enb_ue_find_by_mme_ue_s1ap_id(*MME_UE_S1AP_ID);
    if (!target_ue) {
        ogs_error("No eNB UE Context : MME_UE_S1AP_ID[%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, NULL,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (target_ue->enb_id != enb->id) {
        ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                (long long)*MME_UE_S1AP_ID,
                (unsigned long long)target_ue->enb_id,
                (unsigned long long)enb->id);
        r = s1ap_send_error_indication(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_radioNetwork,
                S1AP_CauseRadioNetwork_unknown_mme_ue_s1ap_id);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    /* TS 36.413 10.4: a target that has not acknowledged cannot notify */
    if (target_ue->enb_ue_s1ap_id == INVALID_UE_S1AP_ID) {
        ogs_error("Handover not acknowledged [MME_UE_S1AP_ID:%lld]",
                (long long)*MME_UE_S1AP_ID);
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_message_not_compatible_with_receiver_state);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!EUTRAN_CGI) {
        ogs_error("No EUTRAN_CGI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    if (!TAI) {
        ogs_error("No TAI");
        r = s1ap_send_error_indication(enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    source_ue = enb_ue_find_by_id(target_ue->source_ue_id);
    if (!source_ue) {
        ogs_error("No Source UE");
        /* TS 36.413 10.4: name the procedure of the logical error */
        r = s1ap_send_error_indication_with_diagnostics(
                enb, MME_UE_S1AP_ID, ENB_UE_S1AP_ID,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error,
                ogs_s1ap_build_criticality_diagnostics(initiatingMessage, -1));
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    mme_ue = mme_ue_find_by_id(source_ue->mme_ue_id);
    if (!mme_ue) {
        ogs_error("No UE(mme-ue) context");
        return;
    }

    ogs_debug("    Source : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);
    ogs_debug("    Target : ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
            target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

    enb_ue_associate_mme_ue(target_ue, mme_ue);
    ogs_debug("Mobile Reachable timer stopped for IMSI[%s]", mme_ue->imsi_bcd);
    CLEAR_MME_UE_TIMER(mme_ue->t_mobile_reachable);

    pLMNidentity = &TAI->pLMNidentity;
    if (pLMNidentity->size != sizeof(target_ue->saved.tai.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(target_ue->saved.tai.plmn_id));
        r = s1ap_send_error_indication2(
                mme_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    tAC = &TAI->tAC;
    if (tAC->size != sizeof(target_ue->saved.tai.tac)) {
        ogs_error("Invalid tAC->size = %d (expected %d)",
                (int)tAC->size, (int)sizeof(target_ue->saved.tai.tac));
        r = s1ap_send_error_indication2(
                mme_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&target_ue->saved.tai.plmn_id, pLMNidentity->buf,
            sizeof(target_ue->saved.tai.plmn_id));
    memcpy(&target_ue->saved.tai.tac,
            tAC->buf, sizeof(target_ue->saved.tai.tac));
    target_ue->saved.tai.tac = be16toh(target_ue->saved.tai.tac);

    pLMNidentity = &EUTRAN_CGI->pLMNidentity;
    if (pLMNidentity->size != sizeof(target_ue->saved.e_cgi.plmn_id)) {
        ogs_error("Invalid pLMNidentity->size = %d (expected %d)",
                (int)pLMNidentity->size,
                (int)sizeof(target_ue->saved.e_cgi.plmn_id));
        r = s1ap_send_error_indication2(
                mme_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    cell_ID = &EUTRAN_CGI->cell_ID;
    if (cell_ID->size != sizeof(target_ue->saved.e_cgi.cell_id)) {
        ogs_error("Invalid cell_ID->size = %d (expected %d)",
                (int)cell_ID->size,
                (int)sizeof(target_ue->saved.e_cgi.cell_id));
        r = s1ap_send_error_indication1(
                target_ue,
                S1AP_Cause_PR_protocol,
                S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }
    memcpy(&target_ue->saved.e_cgi.plmn_id, pLMNidentity->buf,
            sizeof(target_ue->saved.e_cgi.plmn_id));
    memcpy(&target_ue->saved.e_cgi.cell_id, cell_ID->buf,
            sizeof(target_ue->saved.e_cgi.cell_id));
    target_ue->saved.e_cgi.cell_id =
        (be32toh(target_ue->saved.e_cgi.cell_id) >> 4);

    ogs_debug("    OLD TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&mme_ue->tai.plmn_id),
            mme_ue->tai.tac);
    ogs_debug("    OLD E_CGI[PLMN_ID:%06x,CELL_ID:0x%x]",
            ogs_plmn_id_hexdump(&mme_ue->e_cgi.plmn_id),
            mme_ue->e_cgi.cell_id);
    ogs_debug("    TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&target_ue->saved.tai.plmn_id),
            target_ue->saved.tai.tac);
    ogs_debug("    E_CGI[PLMN_ID:%06x,CELL_ID:0x%x]",
            ogs_plmn_id_hexdump(&target_ue->saved.e_cgi.plmn_id),
            target_ue->saved.e_cgi.cell_id);

    /* Copy Stream-No/TAI/ECGI from enb_ue */
    mme_ue->enb_ostream_id = target_ue->enb_ostream_id;
    memcpy(&mme_ue->tai, &target_ue->saved.tai, sizeof(ogs_eps_tai_t));
    memcpy(&mme_ue->e_cgi, &target_ue->saved.e_cgi, sizeof(ogs_e_cgi_t));
    mme_ue->ue_location_timestamp = ogs_time_now();

    r = s1ap_send_ue_context_release_command(source_ue,
            S1AP_Cause_PR_radioNetwork,
            S1AP_CauseRadioNetwork_successful_handover,
            S1AP_UE_CTX_REL_S1_HANDOVER_COMPLETE,
            ogs_local_conf()->time.handover.duration);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    ogs_list_init(&mme_ue->bearer_to_modify_list);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        ogs_list_for_each(&sess->bearer_list, bearer) {
            if (bearer->target_s1u_ip.ipv4 || bearer->target_s1u_ip.ipv6) {
                bearer->enb_s1u_teid = bearer->target_s1u_teid;
                ogs_debug("UE[%s] EBI[%d] Update enb_s1u_teid = 0x%x",
                        mme_ue->imsi_bcd, bearer->ebi, bearer->enb_s1u_teid);

                memcpy(&bearer->enb_s1u_ip, &bearer->target_s1u_ip,
                        sizeof(ogs_ip_t));

                ogs_debug("    IPv4(%d): 0x%x",
                        bearer->enb_s1u_ip.ipv4, bearer->enb_s1u_ip.addr);
                ogs_debug("    IPv6(%d):", bearer->enb_s1u_ip.ipv6);
                ogs_log_hexdump(OGS_LOG_DEBUG,
                        bearer->enb_s1u_ip.addr6, OGS_IPV6_LEN);

                ogs_list_add(
                        &mme_ue->bearer_to_modify_list,
                        &bearer->to_modify_node);
            }
        }
    }

    if (ogs_list_count(&mme_ue->bearer_to_modify_list)) {
        ogs_assert(OGS_OK == mme_gtp_send_modify_bearer_request(
                    target_ue, mme_ue, 1, 0));
    }
}

void s1ap_handle_s1_reset(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];
    int i, r;

    S1AP_InitiatingMessage_t *initiatingMessage = NULL;
    S1AP_Reset_t *Reset = NULL;

    S1AP_ResetIEs_t *ie = NULL;
    S1AP_Cause_t *Cause = NULL;
    S1AP_ResetType_t *ResetType = NULL;
    S1AP_UE_associatedLogicalS1_ConnectionListRes_t *partOfS1_Interface = NULL;

    mme_s1_reset_t *s1_reset = NULL;
    ogs_pkbuf_t *s1apbuf = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    initiatingMessage = message->choice.initiatingMessage;
    ogs_assert(initiatingMessage);
    Reset = initiatingMessage->value.choice.Reset;
    ogs_assert(Reset);

    ogs_warn("Reset");

    for (i = 0; i < OGS_ASN_LIST_COUNT(Reset->protocolIEs); i++) {
        ie = OGS_ASN_LIST_GET(Reset->protocolIEs, i);
        switch (ie->id) {
        case S1AP_ProtocolIE_ID_id_Cause:
            Cause = ie->value.choice.Cause;
            break;
        case S1AP_ProtocolIE_ID_id_ResetType:
            ResetType = ie->value.choice.ResetType;
            break;
        default:
            break;
        }
    }

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

    if (!Cause) {
        ogs_error("No Cause");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    ogs_warn("    Cause[Group:%d Cause:%d]",
            Cause->present, (int)Cause->choice.radioNetwork);

    if (!ResetType) {
        ogs_error("No ResetType");
        r = s1ap_send_error_indication(enb, NULL, NULL,
                S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return;
    }

    switch (ResetType->present) {
    case S1AP_ResetType_PR_s1_Interface:
        ogs_warn("    S1AP_ResetType_PR_s1_Interface");

        mme_gtp_send_release_all_ue_in_enb(
                enb, OGS_GTP_RELEASE_S1_CONTEXT_REMOVE_BY_RESET_ALL);

        /*
         * TS36.413
         * 8.7.1.2.1 Reset Procedure Initiated from the MME
         *
         * The eNB does not need to wait for the release of radio resources
         * to be completed before returning the RESET ACKNOWLEDGE message.
         *
         * 8.7.1.2.2 Reset Procedure Initiated from the E-UTRAN
         * After the MME has released all assigned S1 resources and
         * the UE S1AP IDs for all indicated UE associations which can be used
         * for new UE-associated logical S1-connections over the S1 interface,
         * the MME shall respond with the RESET ACKNOWLEDGE message.
         */
        if (ogs_list_count(&enb->enb_ue_list) == 0) {
            r = s1ap_send_s1_reset_ack(enb, NULL);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }

        break;

    case S1AP_ResetType_PR_partOfS1_Interface:
        ogs_warn("    S1AP_ResetType_PR_partOfS1_Interface");

        partOfS1_Interface = ResetType->choice.partOfS1_Interface;
        if (!partOfS1_Interface) {
            ogs_error("No partOfS1_Interface");
            r = s1ap_send_error_indication(enb, NULL, NULL,
                    S1AP_Cause_PR_protocol, S1AP_CauseProtocol_semantic_error);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return;
        }

        /*
         * [Issue #5337] Keep a separate acknowledgement for each partial
         * S1 Reset. An earlier partial S1 Reset may still be waiting for
         * the SGW-C, and replacing its acknowledgement here would leave
         * that request without RESET ACKNOWLEDGE.
         *
         * Reject a new request when too many are already pending, before
         * releasing any eNB UE context it lists. Earlier requests are kept.
         */
        if (ogs_list_count(&enb->s1_reset_list) >=
                MME_MAX_NUM_OF_PENDING_S1_RESET) {
            ogs_error("Too many pending partial S1 Resets [%d] [eNB-ID:%llu]",
                    ogs_list_count(&enb->s1_reset_list),
                    (unsigned long long)enb->id);
            return;
        }

        s1apbuf = ogs_s1ap_build_s1_reset_ack(partOfS1_Interface);
        if (!s1apbuf) {
            ogs_error("ogs_s1ap_build_s1_reset_ack() failed");
            return;
        }

        s1_reset = mme_s1_reset_add(enb, s1apbuf);
        if (!s1_reset) {
            ogs_error("mme_s1_reset_add() failed [eNB-ID:%llu]",
                    (unsigned long long)enb->id);
            ogs_pkbuf_free(s1apbuf);
            return;
        }

        for (i = 0; i < OGS_ASN_LIST_COUNT(partOfS1_Interface); i++) {
            S1AP_UE_associatedLogicalS1_ConnectionItemRes_t *ie2 = NULL;
            S1AP_UE_associatedLogicalS1_ConnectionItem_t *item = NULL;

            enb_ue_t *enb_ue = NULL;
            mme_ue_t *mme_ue = NULL;

            ie2 = OGS_ASN_LIST_GET(partOfS1_Interface, i);
            if (!ie2) {
                ogs_error("No S1AP_UE_associatedLogicalS1_ConnectionItemRes_t");
                continue;
            }

            item = ie2->value.choice.UE_associatedLogicalS1_ConnectionItem;
            if (!item) {
                ogs_error("No UE_associatedLogicalS1_ConnectionItem");
                continue;
            }

            ogs_warn("    MME_UE_S1AP_ID[%d] ENB_UE_S1AP_ID[%d]",
                    item->mME_UE_S1AP_ID ? (int)*item->mME_UE_S1AP_ID : -1,
                    item->eNB_UE_S1AP_ID ? (int)*item->eNB_UE_S1AP_ID : -1);

            if (item->mME_UE_S1AP_ID)
                enb_ue = enb_ue_find_by_mme_ue_s1ap_id( *item->mME_UE_S1AP_ID);
            else if (item->eNB_UE_S1AP_ID)
                enb_ue = enb_ue_find_by_enb_ue_s1ap_id(enb,
                        *item->eNB_UE_S1AP_ID);

            if (enb_ue == NULL) {
                ogs_error("Cannot find S1 Context "
                    "(MME_UE_S1AP_ID[%d] ENB_UE_S1AP_ID[%d])",
                    item->mME_UE_S1AP_ID ? (int)*item->mME_UE_S1AP_ID : -1,
                    item->eNB_UE_S1AP_ID ? (int)*item->eNB_UE_S1AP_ID : -1);
                continue;
            }

            if (enb_ue->enb_id != enb->id) {
                ogs_error("MME_UE_S1AP_ID[%lld] does not belong to this eNB "
                        "[UE:eNB-ID:%llu, Message:eNB-ID:%llu]",
                        (long long)enb_ue->mme_ue_s1ap_id,
                        (unsigned long long)enb_ue->enb_id,
                        (unsigned long long)enb->id);
                continue;
            }

            if (item->mME_UE_S1AP_ID && item->eNB_UE_S1AP_ID &&
                    enb_ue->enb_ue_s1ap_id != *item->eNB_UE_S1AP_ID) {
                ogs_error("Invalid ENB_UE_S1AP_ID[%lld] for "
                        "MME_UE_S1AP_ID[%lld] [expected:%u]",
                        (long long)*item->eNB_UE_S1AP_ID,
                        (long long)enb_ue->mme_ue_s1ap_id,
                        enb_ue->enb_ue_s1ap_id);
                continue;
            }

            /*
             * [Issue #5337] An earlier partial S1 Reset already listed this
             * eNB UE and its release is in progress. Leave it to that
             * release: do not send Release Access Bearers Request again.
             *
             * The eNB UE keeps the earlier ID. Because
             * s1ap_send_completed_s1_reset_ack() acknowledges S1 Resets in
             * arrival order, this S1 Reset is still not acknowledged before
             * the eNB UE context is removed.
             */
            if (enb_ue->s1_reset_id != MME_S1_RESET_ID_NONE) {
                ogs_warn("eNB UE already in partial S1 Reset "
                        "MME_UE_S1AP_ID[%lld] ENB_UE_S1AP_ID[%lld]",
                        (long long)enb_ue->mme_ue_s1ap_id,
                        (long long)enb_ue->enb_ue_s1ap_id);
                continue;
            }

            /* ENB_UE Context where PartOfS1_interface was requested */
            enb_ue->s1_reset_id = s1_reset->id;

            mme_ue = mme_ue_find_by_id(enb_ue->mme_ue_id);
            if (mme_ue) {
                ogs_assert(OGS_OK ==
                    mme_gtp_send_release_access_bearers_request(enb_ue, mme_ue,
                        OGS_GTP_RELEASE_S1_CONTEXT_REMOVE_BY_RESET_PARTIAL));
            } else {
                enb_ue_remove(enb_ue);
            }
        }

        /*
         * TS36.413
         * 8.7.1.2.1 Reset Procedure Initiated from the MME
         *
         * The eNB does not need to wait for the release of radio resources
         * to be completed before returning the RESET ACKNOWLEDGE message.
         *
         * 8.7.1.2.2 Reset Procedure Initiated from the E-UTRAN
         * After the MME has released all assigned S1 resources and
         * the UE S1AP IDs for all indicated UE associations which can be used
         * for new UE-associated logical S1-connections over the S1 interface,
         * the MME shall respond with the RESET ACKNOWLEDGE message.
         *
         * Send RESET ACKNOWLEDGE now if no listed eNB UE context remains.
         * Otherwise it is sent when the Release Access Bearers exchange of
         * the last one finishes (mme_s11_complete_partial_s1_reset()).
         */
        r = s1ap_send_completed_s1_reset_ack(enb);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        break;
    default:
        ogs_warn("Invalid ResetType[%d]", ResetType->present);
        break;
    }
}

void s1ap_handle_write_replace_warning_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_WriteReplaceWarningResponse_t *WriteReplaceWarningResponse = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    WriteReplaceWarningResponse =
        successfulOutcome->value.choice.WriteReplaceWarningResponse;
    ogs_assert(WriteReplaceWarningResponse);

    ogs_debug("WriteReplaceWarningResponse");

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);

}

void s1ap_handle_kill_response(
        mme_enb_t *enb, ogs_s1ap_message_t *message)
{
    char buf[OGS_ADDRSTRLEN];

    S1AP_SuccessfulOutcome_t *successfulOutcome = NULL;
    S1AP_KillResponse_t *KillResponse = NULL;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    ogs_assert(message);
    successfulOutcome = message->choice.successfulOutcome;
    ogs_assert(successfulOutcome);
    KillResponse =
        successfulOutcome->value.choice.KillResponse;
    ogs_assert(KillResponse);

    ogs_debug("KillResponse");

    ogs_debug("    IP[%s] ENB_ID[%d]",
            OGS_ADDR(enb->sctp.addr, buf), enb->enb_id);
}
