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

#include "nas-security.h"

#include "ngap-path.h"
#include "nas-path.h"
#include "sbi-path.h"

#include "gmm-handler.h"

#undef OGS_LOG_DOMAIN
#define OGS_LOG_DOMAIN __gmm_log_domain

static ogs_nas_5gmm_cause_t gmm_handle_nas_message_container(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue, uint8_t message_type,
        ogs_nas_message_container_t *nas_message_container);

static uint8_t gmm_cause_from_access_control(ogs_plmn_id_t *plmn_id);

/* NAS decode can succeed without checking a MAC. Callers that rely on
 * successful verification must also ensure the message was decoded. */
bool gmm_has_integrity_protection(
        const amf_ue_t *amf_ue, ogs_nas_security_header_type_t h)
{
    return h.integrity_protected && SECURITY_CONTEXT_IS_VALID(amf_ue) &&
        amf_ue->selected_int_algorithm != OGS_NAS_SECURITY_ALGORITHMS_NIA0;
}

/* Compare the current message's ngKSI without changing the stored context. */
bool gmm_check_ngksi(const amf_ue_t *amf_ue, uint8_t tsc, uint8_t ksi)
{
    ogs_assert(amf_ue);

    if (ksi == OGS_NAS_KSI_NO_KEY_IS_AVAILABLE) {
        ogs_debug("UE indicates no NAS security context");
        return false;
    }

    if (tsc != amf_ue->nas.amf.tsc || ksi != amf_ue->nas.amf.ksi) {
        ogs_warn("[%s] ngKSI mismatch "
                "TSC[UE:%d,AMF:%d] KSI[UE:%d,AMF:%d]",
                AMF_UE_HAVE_SUCI(amf_ue) ? amf_ue->suci : "Unknown UE",
                tsc, amf_ue->nas.amf.tsc, ksi, amf_ue->nas.amf.ksi);
        return false;
    }

    return true;
}

ogs_nas_5gmm_cause_t gmm_handle_registration_request(amf_ue_t *amf_ue,
        ogs_nas_security_header_type_t h, NGAP_ProcedureCode_t ngap_code,
        ogs_nas_5gs_registration_request_t *registration_request,
        ogs_pkbuf_t *pkbuf)
{
    int served_tai_index = 0;
    int i;
    uint8_t gmm_cause;

    ran_ue_t *ran_ue = NULL;
    ogs_nas_5gs_registration_type_t *registration_type = NULL;
    ogs_nas_5gs_mobile_identity_t *mobile_identity = NULL;
    ogs_nas_5gs_mobile_identity_header_t *mobile_identity_header = NULL;
    ogs_nas_5gs_mobile_identity_suci_t *mobile_identity_suci = NULL;
    ogs_nas_5gs_mobile_identity_guti_t *mobile_identity_guti = NULL;
    ogs_nas_ue_security_capability_t *ue_security_capability = NULL;

    ogs_assert(amf_ue);
    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    ogs_assert(ran_ue);

    ogs_assert(registration_request);
    registration_type = &registration_request->registration_type;
    ogs_assert(registration_type);
    mobile_identity = &registration_request->mobile_identity;
    ogs_assert(mobile_identity);
    ue_security_capability = &registration_request->ue_security_capability;
    ogs_assert(ue_security_capability);

    /*
     * TS33.501
     * Ch 6.4.6. Protection of initial NAS message
     *
     * If non-cleartext IEs is received, Open5GS will send Registration reject.
     *
     * Step 1: The UE shall send the initial NAS message to the AMF.
     * If the UE has no NAS security context, the initial NAS message
     * shall only contain the cleartext IEs, i.e. subscription identifiers
     * (e.g. SUCI or GUTIs), UE security capabilities, ngKSI, indication
     * that the UE is moving from EPC, Additional GUTI, and IE containing
     * the TAU Request in the case idle mobility from LTE.
     *
     * If the UE has a NAS security context, the message sent shall contain
     * the information given above in cleartext and the complete initial
     * NAS message ciphered in a NAS container which is ciphered.
     * With a NAS security context, the sent message shall also be
     * integrity protected. In the case that the initial NAS message
     * was protected and the AMF has the same security context,
     * then steps 2 to 4 may be omitted In this case the AMF shall
     * use the complete initial NAS message that is in the NAS container
     * as the message to respond to.
     *
     * TS24.501
     * Ch 4.4.6 Protection of initial NAS signalling messages
     *
     * When the initial NAS message is a REGISTRATION REQUEST message,
     * the cleartext IEs are:
     *
     *   - Extended protocol discriminator;
     *   - Security header type;
     *   - Spare half octet;
     *   - Registration request message identity;
     *   - 5GS registration type;
     *   - ngKSI;
     *   - 5GS mobile identity;
     *   - UE security capability;
     *   - Additional GUTI;
     *   - UE status; and
     *   - EPS NAS message container.
     */

#define OGS_REGISTRATION_CLEARTEXT_PRESENT \
        (OGS_NAS_5GS_REGISTRATION_REQUEST_UE_SECURITY_CAPABILITY_PRESENT| \
        OGS_NAS_5GS_REGISTRATION_REQUEST_UE_STATUS_PRESENT| \
        OGS_NAS_5GS_REGISTRATION_REQUEST_EPS_NAS_MESSAGE_CONTAINER_PRESENT| \
        OGS_NAS_5GS_REGISTRATION_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT| \
        OGS_NAS_5GS_REGISTRATION_REQUEST_ADDITIONAL_GUTI_PRESENT)

    if (ngap_code == NGAP_ProcedureCode_id_InitialUEMessage &&
        registration_request->presencemask &
        ~OGS_REGISTRATION_CLEARTEXT_PRESENT) {
        ogs_error("Non cleartext IEs is included [0x%llx]",
                (long long)registration_request->presencemask);
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    if (!h.integrity_protected &&
        (registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT)) {
        ogs_error("NAS container present without Integrity-protected");
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    if (!mobile_identity->length || !mobile_identity->buffer) {
        ogs_error("No Mobile Identity");
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    mobile_identity_header =
            (ogs_nas_5gs_mobile_identity_header_t *)mobile_identity->buffer;

    memset(&amf_ue->old_guti, 0, sizeof(ogs_nas_5gs_guti_t));

    switch (mobile_identity_header->type) {
    case OGS_NAS_5GS_MOBILE_IDENTITY_SUCI:
        if (mobile_identity->length <
                (OGS_NAS_5GS_MOBILE_IDENTITY_SUCI_MIN_SIZE + 1)) {
            ogs_error("Too short SUCI Mobile Identity [%d:%d]",
                    mobile_identity->length,
                    OGS_NAS_5GS_MOBILE_IDENTITY_SUCI_MIN_SIZE + 1);
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }

        mobile_identity_suci =
            (ogs_nas_5gs_mobile_identity_suci_t *)mobile_identity->buffer;
        ogs_assert(mobile_identity_suci);
        if (mobile_identity_suci->h.supi_format !=
                OGS_NAS_5GS_SUPI_FORMAT_IMSI) {
            ogs_error("Not implemented SUPI format [%d]",
                mobile_identity_suci->h.supi_format);
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        if (mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_NULL &&
            mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_PROFILE_A &&
            mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_PROFILE_B) {
            ogs_error("Invalid ProtectionSchemeID(%d) in SUCI",
                mobile_identity_suci->protection_scheme_id);
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        ogs_nas_to_plmn_id(&amf_ue->home_plmn_id,
                &mobile_identity_suci->nas_plmn_id);

        for (i = 0; i < amf_self()->num_of_served_guami; i++) {
            if (!memcmp(&amf_ue->home_plmn_id,
                        &amf_self()->served_guami[i].plmn_id,
                        sizeof(amf_ue->home_plmn_id))) {
                amf_ue->guami = &amf_self()->served_guami[i];
            }
        }

        gmm_cause = gmm_cause_from_access_control(&amf_ue->home_plmn_id);
        if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
            ogs_error("Rejected by PLMN-ID access control");
            return gmm_cause;
        }

        if (amf_ue_set_suci(amf_ue, mobile_identity) != OGS_OK) {
            ogs_error("Invalid SUCI");
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        ogs_info("[%s]    SUCI", amf_ue->suci);
        break;
    case OGS_NAS_5GS_MOBILE_IDENTITY_GUTI:
        if (mobile_identity->length <
                sizeof(ogs_nas_5gs_mobile_identity_guti_t)) {
            ogs_error("Too short 5G-GUTI Mobile Identity [%d:%d]",
                    mobile_identity->length,
                    (int)sizeof(ogs_nas_5gs_mobile_identity_guti_t));
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }

        mobile_identity_guti =
            (ogs_nas_5gs_mobile_identity_guti_t *)mobile_identity->buffer;
        ogs_assert(mobile_identity_guti);

        ogs_nas_5gs_mobile_identity_guti_to_nas_guti(
            mobile_identity_guti, &amf_ue->old_guti);

        ogs_info("[%s]    5G-S_GUTI[AMF_ID:0x%x,M_TMSI:0x%x]",
            AMF_UE_HAVE_SUCI(amf_ue) ? amf_ue->suci : "Unknown ID",
            ogs_amf_id_hexdump(&amf_ue->old_guti.amf_id),
            amf_ue->old_guti.m_tmsi);
        break;
    default:
        ogs_error("Unknown SUCI type [%d]", mobile_identity_header->type);
        break;
    }

    ogs_assert(pkbuf);
    ogs_assert(pkbuf->data);
    ogs_assert(pkbuf->len);

    /* Used to recognize a repeated request during authentication */
    ogs_sha256(pkbuf->data, pkbuf->len, amf_ue->registration_request_digest);

    /* Set 5GS Registration Type */
    memcpy(&amf_ue->nas.registration, registration_type,
            sizeof(ogs_nas_5gs_registration_type_t));
    amf_ue->nas.message_type = OGS_NAS_5GS_REGISTRATION_REQUEST;

    /*
     * TS 24.501 Table 9.11.3.7.1:
     * Unused registration-type encodings shall be interpreted as
     * "initial registration" by the network.
     *
     * Normalize here so subsequent transfer logic has a stable basis.
     */
    if (amf_ue->nas.registration.value == 0) {
        ogs_error("Normalize reg_type[0] to INITIAL");
        amf_ue->nas.registration.value = OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL;
    }

    if (amf_ue->nas.registration.value ==
            OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL) {
        /*
         * Issue #2040
         *
         * TS23.501
         * 5.4.4 UE Radio Capability handling
         * 5.4.4.1 UE radio capability information storage in the AMF
         *
         * The AMF deletes the UE radio capability when the UE RM state
         * in the AMF transitions to RM-DEREGISTERED. When the AMF receives
         * Registration Request with the Registration type set to Initial
         * Registration or when it receives the first Registration Request
         * after E-UTRA/EPC Attach with Registration type set to Mobility
         * Registration Update, the AMF deletes the UE radio capability.
         *
         * TS24.501
         * 5.5.2 De-registration procedure
         * 5.5.2.1 General
         *
         * When the AMF enters the state 5GMM-DEREGISTERED for 3GPP access,
         * the AMF shall delete the stored UE radio capability information
         * or the UE radio capability ID, if any.
         *
         * (DEPRECATED) Issue #1917 (from Switch-Off to De-Registration)
         *
         * When the UE sends a De-registration Request with Switch-Off,
         * AMF should remove the the stored UE Radio Capability.
         *
         * Otherwise, the Radio Capability will not match
         * because the gNB will not query the Radio Capability
         * when the UE changes USIM.
         */
        OGS_ASN_CLEAR_DATA(&amf_ue->ueRadioCapability);
    }

    amf_ue->nas.ue.tsc = registration_type->tsc;
    amf_ue->nas.ue.ksi = registration_type->ksi;
    ogs_debug("    TSC[UE:%d,AMF:%d] KSI[UE:%d,AMF:%d]",
            amf_ue->nas.ue.tsc, amf_ue->nas.amf.tsc,
            amf_ue->nas.ue.ksi, amf_ue->nas.amf.ksi);

    /*
     * TS24.501 4.4.2.5: Check the received ngKSI before reusing
     * the stored NAS security context.
     */
    if (SECURITY_CONTEXT_IS_VALID(amf_ue) &&
        !gmm_check_ngksi(amf_ue, registration_type->tsc,
            registration_type->ksi)) {
        CLEAR_SECURITY_CONTEXT(amf_ue);
    }

    /*
     * REGISTRATION_REQUEST
     * SERVICE_REQUEST
     *   Clear N2 Transfer
     *   Clear Timer and Message
     */
    AMF_UE_CLEAR_PAGING_INFO(amf_ue);
    AMF_UE_CLEAR_N2_TRANSFER(amf_ue, pdu_session_resource_setup_request);
    AMF_UE_CLEAR_5GSM_MESSAGE(amf_ue);
    CLEAR_AMF_UE_ALL_TIMERS(amf_ue);

    if (SECURITY_CONTEXT_IS_VALID(amf_ue)) {
        ogs_kdf_kgnb_and_kn3iwf(
                amf_ue->kamf, amf_ue->ul_count.i32,
                amf_ue->nas.access_type, amf_ue->kgnb);
        ogs_kdf_nh_gnb(amf_ue->kamf, amf_ue->kgnb, amf_ue->nh);
        amf_ue->nhcc = 1;
    }

    ogs_debug("    OLD TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&amf_ue->nr_tai.plmn_id), amf_ue->nr_tai.tac.v);
    ogs_debug("    OLD NR_CGI[PLMN_ID:%06x,CELL_ID:0x%llx]",
            ogs_plmn_id_hexdump(&amf_ue->nr_cgi.plmn_id),
            (long long)amf_ue->nr_cgi.cell_id);
    ogs_debug("    TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&ran_ue->saved.nr_tai.plmn_id),
            ran_ue->saved.nr_tai.tac.v);
    ogs_debug("    NR_CGI[PLMN_ID:%06x,CELL_ID:0x%llx]",
            ogs_plmn_id_hexdump(&ran_ue->saved.nr_cgi.plmn_id),
            (long long)ran_ue->saved.nr_cgi.cell_id);

    /* Copy Stream-No/NR-TAI/NR-CGI from ran_ue */
    amf_ue->gnb_ostream_id = ran_ue->gnb_ostream_id;
    memcpy(&amf_ue->nr_tai, &ran_ue->saved.nr_tai, sizeof(ogs_5gs_tai_t));
    memcpy(&amf_ue->nr_cgi, &ran_ue->saved.nr_cgi, sizeof(ogs_nr_cgi_t));
    amf_ue->ue_location_timestamp = ogs_time_now();

    /* Check TAI */
    served_tai_index = amf_find_served_tai(&amf_ue->nr_tai);
    if (served_tai_index < 0) {
        ogs_error("Cannot find Served TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&amf_ue->nr_tai.plmn_id), amf_ue->nr_tai.tac.v);
        return OGS_5GMM_CAUSE_TRACKING_AREA_NOT_ALLOWED;
    }
    ogs_debug("    SERVED_TAI_INDEX[%d]", served_tai_index);

    if (registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_UE_SECURITY_CAPABILITY_PRESENT) {
        /*
         * Issue #5363
         *
         * This IE replaces the stored capability. Clear the stored one
         * first, since the copy below covers only the received octets.
         *
         * TS 24.501 9.11.3.54: octets 5 and 6 (E-UTRA algorithms) are
         * omitted if the UE does not support them. For example, a UE sends
         * four octets, disables E-UTRA, and then sends only the two 5GS
         * octets. Without the clear, the E-UTRA algorithms of the earlier
         * request stay here. The AMF then replays them in the SECURITY
         * MODE COMMAND, which the UE rejects with cause #23 (UE security
         * capabilities mismatch), and also sends them to the gNB.
         *
         * If the request does not contain this IE at all, keep the stored
         * capability. TS 24.501 8.2.6.4: a UE omits this IE in a periodic
         * registration update, although its capability has not changed.
         * Clearing it then would leave no integrity algorithm to select,
         * and the periodic update would be rejected below.
         */
        memset(&amf_ue->ue_security_capability, 0,
                sizeof(amf_ue->ue_security_capability));
        memcpy(&amf_ue->ue_security_capability,
                &registration_request->ue_security_capability,
                registration_request->ue_security_capability.length +
                sizeof(registration_request->ue_security_capability.length));
    }

    /*
     * TS 24.501 5.5.1.2.8 i): no 5GS encryption algorithm (all bits zero)
     * is rejected; no 5GS integrity algorithm selects NIA0, rejected below
     */
    if (amf_ue->nas.registration.value ==
            OGS_NAS_5GS_REGISTRATION_TYPE_INITIAL &&
        (registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_UE_SECURITY_CAPABILITY_PRESENT) &&
        ue_security_capability->nr_ea == 0) {
        ogs_error("[UE:0x%x:0x%x] No 5GS encryption algorithm",
            ue_security_capability->nr_ea, ue_security_capability->nr_ia);
        return OGS_5GMM_CAUSE_UE_SECURITY_CAPABILITIES_MISMATCH;
    }

    if (amf_selected_int_algorithm(amf_ue) ==
            OGS_NAS_SECURITY_ALGORITHMS_NIA0) {
        ogs_error("[UE:0x%x:0x%x], NEA0 can be used in Encrypt[0x%x], "
            "but Integrity[0x%x] cannot be bypassed with NIA0",
            ue_security_capability->nr_ea, ue_security_capability->nr_ia,
            amf_selected_enc_algorithm(amf_ue),
            amf_selected_int_algorithm(amf_ue));
        return OGS_5GMM_CAUSE_UE_SECURITY_CAPABILITIES_MISMATCH;
    }

    if (amf_ue_is_rat_restricted(amf_ue)) {
        ogs_error("Registration rejected due to RAT restrictions");
        return OGS_5GMM_CAUSE_5GS_SERVICES_NOT_ALLOWED;
    }

    /*
     * TS24.501
     * 5.3.3 Temporary identities
     *
     * The AMF shall assign a new 5G-GUTI for a particular UE:
     *
     * a) during a successful initial registration procedure;
     * b) during a successful registration procedure
     *    for mobility registration update; and
     * c) after a successful service request procedure invoked
     *    as a response to a paging request from the network and
     *    before the release of the N1 NAS signalling connection
     *    as specified in subclause 5.4.4.1.
     *
     * The AMF should assign a new 5G-GUTI for a particular UE
     * during a successful registration procedure
     * for periodic registration update.
     *
     * The AMF may assign a new 5G-GUTI at any time for a particular UE
     * by performing the generic UE configuration update procedure.
     *
     * TS 24.501 5.5.1.2.8 g) and 5.5.1.3.4: a verified update can show
     * that the UE received the last GUTI even if Registration Complete
     * was lost. Confirm it before allocating the GUTI for this update.
     */
    switch (registration_type->value) {
    case OGS_NAS_5GS_REGISTRATION_TYPE_MOBILITY_UPDATING:
    case OGS_NAS_5GS_REGISTRATION_TYPE_PERIODIC_UPDATING:
        /* An ngKSI mismatch has already cleared the security context above. */
        if (gmm_has_integrity_protection(amf_ue, h) &&
            amf_ue_is_pending_guti(amf_ue, &amf_ue->old_guti))
            amf_ue_confirm_guti(amf_ue);
        break;
    }
    amf_ue_new_guti(amf_ue);

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

ogs_nas_5gmm_cause_t gmm_handle_registration_update(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue,
        ogs_nas_5gs_registration_request_t *registration_request)
{
    amf_sess_t *sess = NULL;
    uint16_t psimask;
    int i = 0, served_tai_index = 0, r;

    ogs_nas_5gs_tracking_area_identity_t *last_visited_registered_tai = NULL;
    ogs_nas_uplink_data_status_t *uplink_data_status = NULL;
    ogs_nas_pdu_session_status_t *pdu_session_status = NULL;
    ogs_nas_5gs_update_type_t *update_type = NULL;

    ogs_assert(amf_ue);
    ogs_assert(ran_ue);
    ogs_assert(registration_request);

    last_visited_registered_tai =
        &registration_request->last_visited_registered_tai;
    ogs_assert(last_visited_registered_tai);
    uplink_data_status = &registration_request->uplink_data_status;
    ogs_assert(uplink_data_status);
    pdu_session_status = &registration_request->pdu_session_status;
    ogs_assert(pdu_session_status);
    update_type = &registration_request->update_type;
    ogs_assert(update_type);

    served_tai_index = amf_find_served_tai(&amf_ue->nr_tai);
    if (served_tai_index < 0) {
        ogs_error("Cannot find Served TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&amf_ue->nr_tai.plmn_id), amf_ue->nr_tai.tac.v);
        return OGS_5GMM_CAUSE_TRACKING_AREA_NOT_ALLOWED;
    }
    ogs_debug("    SERVED_TAI_INDEX[%d]", served_tai_index);

    if (registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT) {

        return gmm_handle_nas_message_container(
                ran_ue, amf_ue, OGS_NAS_5GS_REGISTRATION_REQUEST,
                &registration_request->nas_message_container);
    }

    if (registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_5GMM_CAPABILITY_PRESENT) {
        ogs_nas_5gmm_capability_t *gmm_capability =
            &registration_request->gmm_capability;

        amf_ue->gmm_capability.lte_positioning_protocol_capability
            = gmm_capability->lte_positioning_protocol_capability;
        amf_ue->gmm_capability.ho_attach = gmm_capability->ho_attach;
        amf_ue->gmm_capability.s1_mode = gmm_capability->s1_mode;

        ogs_debug("    5GMM Capability:[LPP:%d, HO_ATTACH:%d, S1_MODE:%d]",
            amf_ue->gmm_capability.lte_positioning_protocol_capability,
            amf_ue->gmm_capability.ho_attach,
            amf_ue->gmm_capability.s1_mode);
    }

    if (registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_S1_UE_NETWORK_CAPABILITY_PRESENT) {
        memcpy(&amf_ue->ue_network_capability,
                &registration_request->s1_ue_network_capability,
                registration_request->s1_ue_network_capability.length +
                sizeof(registration_request->s1_ue_network_capability.length));
    }

    if (registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_NSSAI_PRESENT) {

        amf_ue->requested_nssai.num_of_s_nssai =
            ogs_nas_parse_nssai(
                    amf_ue->requested_nssai.s_nssai,
                    &registration_request->requested_nssai);

        for (i = 0; i < amf_ue->requested_nssai.num_of_s_nssai; i++) {
            if (amf_find_s_nssai(
                    &amf_ue->nr_tai.plmn_id,
                    (ogs_s_nssai_t *)&amf_ue->requested_nssai.s_nssai[i]))
                break;
        }

        if (i == amf_ue->requested_nssai.num_of_s_nssai) {
            ogs_error("Cannot find Requested NSSAI [%d]",
                    amf_ue->requested_nssai.num_of_s_nssai);
            for (i = 0; i < amf_ue->requested_nssai.num_of_s_nssai; i++) {
                ogs_error("    PLMN_ID[MCC:%d MNC:%d]",
                        ogs_plmn_id_mcc(&amf_ue->nr_tai.plmn_id),
                        ogs_plmn_id_mnc(&amf_ue->nr_tai.plmn_id));
                ogs_error("    S_NSSAI[SST:%d SD:0x%x]",
                        amf_ue->requested_nssai.s_nssai[i].sst,
                        amf_ue->requested_nssai.s_nssai[i].sd.v);
            }
            return OGS_5GMM_CAUSE_NO_NETWORK_SLICES_AVAILABLE;
        }
    }

    if (registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_LAST_VISITED_REGISTERED_TAI_PRESENT) {

        ogs_nas_to_plmn_id(&amf_ue->last_visited_plmn_id,
            &last_visited_registered_tai->nas_plmn_id);
    }

    if (registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_UE_USAGE_SETTING_PRESENT) {
        memcpy(&amf_ue->ue_usage_setting,
                &registration_request->ue_usage_setting,
                registration_request->ue_usage_setting.length +
                sizeof(registration_request->ue_usage_setting.length));
    }

    if ((registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_ALLOWED_PDU_SESSION_STATUS_PRESENT)
            == 0) {
        amf_ue->nas.present.allowed_pdu_session_status = 0;
    } else {
        amf_ue->nas.present.allowed_pdu_session_status = 1;
        ogs_error("Not implemented for Allowed PDU Session Status IE");
    }

    if ((registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_PDU_SESSION_STATUS_PRESENT) == 0) {
        amf_ue->nas.present.pdu_session_status = 0;
    } else {
        amf_ue->nas.present.pdu_session_status = 1;

        psimask = 0;
        psimask |= pdu_session_status->psi << 8;
        psimask |= pdu_session_status->psi >> 8;

        if (!amf_ue->registration_session_release_after_authentication) {
            ogs_list_for_each(&amf_ue->sess_list, sess) {
                if ((psimask & (1 << sess->psi)) == 0) {
                    if (SESSION_CONTEXT_IN_SMF(sess)) {
                        amf_nsmf_pdusession_sm_context_param_t param;

                        memset(&param, 0, sizeof(param));
                        param.ue_location = true;
                        param.ue_timezone = true;

                        r = amf_sbi_send_release_session(
                            ran_ue, sess,
                            AMF_RELEASE_SM_CONTEXT_REGISTRATION_ACCEPT, &param);
                        if (r != OGS_OK)
                            ogs_error("[%s:%d] Cannot release SM context for "
                                    "Registration Request [%d]",
                                    amf_ue->supi, sess->psi, r);
                    }
                }
            }
        }
    }

    if ((registration_request->presencemask &
        OGS_NAS_5GS_REGISTRATION_REQUEST_UPLINK_DATA_STATUS_PRESENT) == 0) {
        amf_ue->nas.present.uplink_data_status = 0;
    } else {
        amf_ue->nas.present.uplink_data_status = 1;

        psimask = 0;
        psimask |= uplink_data_status->psi << 8;
        psimask |= uplink_data_status->psi >> 8;

        if (!amf_ue->registration_session_release_after_authentication) {
            ogs_list_for_each(&amf_ue->sess_list, sess) {
                if (psimask & (1 << sess->psi)) {
                    if (SESSION_CONTEXT_IN_SMF(sess))
                        amf_sbi_send_activating_session(
                                ran_ue, sess,
                                AMF_UPDATE_SM_CONTEXT_REGISTRATION_REQUEST);
                }
            }
        }
    }

    if (registration_request->presencemask &
            OGS_NAS_5GS_REGISTRATION_REQUEST_5GS_UPDATE_TYPE_PRESENT) {
        if (update_type->ng_ran_radio_capability_update_needed == 1) {
            /*
             * Issue #2040
             *
             * TS23.501
             * 5.4.4 UE Radio Capability handling
             * 5.4.4.1 UE radio capability information storage in the AMF
             *
             * The AMF deletes the UE radio capability when the UE RM state
             * in the AMF transitions to RM-DEREGISTERED. When the AMF receives
             * Registration Request with the Registration type set to Initial
             * Registration or when it receives the first Registration Request
             * after E-UTRA/EPC Attach with Registration type set to Mobility
             * Registration Update, the AMF deletes the UE radio capability.
             *
             * TS24.501
             * 5.5.2 De-registration procedure
             * 5.5.2.1 General
             *
             * When the AMF enters the state 5GMM-DEREGISTERED for 3GPP access,
             * the AMF shall delete the stored UE radio capability information
             * or the UE radio capability ID, if any.
             *
             * (DEPRECATED) Issue #1917 (from Switch-Off to De-Registration)
             *
             * When the UE sends a De-registration Request with Switch-Off,
             * AMF should remove the the stored UE Radio Capability.
             *
             * Otherwise, the Radio Capability will not match
             * because the gNB will not query the Radio Capability
             * when the UE changes USIM.
             */
            OGS_ASN_CLEAR_DATA(&amf_ue->ueRadioCapability);
        }
    }

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

bool gmm_registration_request_from_old_amf(amf_ue_t *amf_ue,
        ogs_nas_5gs_registration_request_t *registration_request)
{
    ogs_nas_5gs_mobile_identity_t *mobile_identity = NULL;
    ogs_nas_5gs_mobile_identity_header_t *mobile_identity_header = NULL;

    int i;
    ogs_plmn_id_t plmn_id;

    ogs_assert(amf_ue);
    ogs_assert(registration_request);
    mobile_identity = &registration_request->mobile_identity;
    mobile_identity_header =
            (ogs_nas_5gs_mobile_identity_header_t *)mobile_identity->buffer;

    if (mobile_identity_header->type != OGS_NAS_5GS_MOBILE_IDENTITY_GUTI) {
        return false;
    }

    /* Robustness: many devices (and fuzzers) send a "placeholder" 5G-GUTI
     * (AMF-ID zero + M-TMSI zero). Treat it as non-actionable for context
     * transfer regardless of PLMN digits, and fall back to Identity Request /
     * normal registration handling.
     */
    if (amf_ue->old_guti.amf_id.region == 0 &&
        amf_ue->old_guti.amf_id.set2 == 0 &&
        amf_ue->old_guti.m_tmsi == 0) {
        return false;
    }

    /*
     * TS 23.502
     * 4.2.2.2.2 General Registration
     * (Without UDSF Deployment): If the UE's 5G-GUTI was included in the
     * Registration Request and the serving AMF has changed since last
     * Registration procedure, the new AMF may invoke the
     * Namf_Communication_UEContextTransfer service operation on the
     * old AMF including the complete Registration Request NAS message,
     * which may be integrity protected, as well as the Access Type,
     * to request the UE's SUPI and UE Context. See clause 5.2.2.2.2
     * for details of this service operation.
     */
    ogs_nas_to_plmn_id(&plmn_id, &amf_ue->old_guti.nas_plmn_id);

    ogs_info("[%s]    5G-S_GUTI[PLMN_ID:0x%x,AMF_ID:0x%x,M_TMSI:0x%x]",
        AMF_UE_HAVE_SUCI(amf_ue) ? amf_ue->suci : "Unknown ID",
        ogs_plmn_id_hexdump(&plmn_id),
        ogs_amf_id_hexdump(&amf_ue->old_guti.amf_id),
        amf_ue->old_guti.m_tmsi);

    for (i = 0; i < amf_self()->num_of_served_guami; i++) {
        if (memcmp(&amf_self()->served_guami[i].plmn_id,
                    &plmn_id, OGS_PLMN_ID_LEN) == 0 &&
            memcmp(&amf_self()->served_guami[i].amf_id,
                &amf_ue->old_guti.amf_id, sizeof(ogs_amf_id_t)) == 0) {
            return false;
        }
    }

    ogs_info("Serving AMF Changed [NumberOfServedGuami:%d]",
            amf_self()->num_of_served_guami);
    for (i = 0; i < amf_self()->num_of_served_guami; i++) {
        ogs_info("Served Guami[PLMN_ID:0x%x,AMF_ID:0x%x]",
            ogs_plmn_id_hexdump(&amf_self()->served_guami[i].plmn_id),
            ogs_amf_id_hexdump(&amf_self()->served_guami[i].amf_id));
    }

    return true;
}

ogs_nas_5gmm_cause_t gmm_handle_service_request(amf_ue_t *amf_ue,
        ogs_nas_security_header_type_t h, NGAP_ProcedureCode_t ngap_code,
        ogs_nas_5gs_service_request_t *service_request)
{
    int served_tai_index = 0;

    ran_ue_t *ran_ue = NULL;
    ogs_nas_key_set_identifier_t *ngksi = NULL;

    ogs_assert(amf_ue);
    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    ogs_assert(ran_ue);

    ngksi = &service_request->ngksi;
    ogs_assert(ngksi);

    if (ngksi->type == OGS_NAS_SERVICE_TYPE_MOBILE_TERMINATED_SERVICES)
        amf_metrics_inst_global_inc(AMF_METR_GLOB_CTR_MM_PAGING_5G_SUCC);

    /*
     * TS24.501
     * Ch 4.4.6 Protection of initial NAS signalling messages
     *
     * When the initial NAS message is a SERVICE REQUEST message,
     * the cleartext IEs are:
     *
     *   - Extended protocol discriminator;
     *   - Security header type;
     *   - Spare half octet;
     *   - ngKSI;
     *   - Service request message identity;
     *   - Service type; and
     *   - 5G-S-TMSI.
     */
#define OGS_SERVICE_CLEARTEXT_PRESENT \
        (OGS_NAS_5GS_SERVICE_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT)

    if (ngap_code == NGAP_ProcedureCode_id_InitialUEMessage &&
        service_request->presencemask & ~OGS_SERVICE_CLEARTEXT_PRESENT) {
        ogs_error("Non cleartext IEs is included [0x%llx]",
                (long long)service_request->presencemask);
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    if (!h.integrity_protected &&
        (service_request->presencemask &
        OGS_NAS_5GS_SERVICE_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT)) {
        ogs_error("NAS container present without Integrity-protected");
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    amf_ue->nas.message_type = OGS_NAS_5GS_SERVICE_REQUEST;

    amf_ue->nas.ue.tsc = ngksi->tsc;
    amf_ue->nas.ue.ksi = ngksi->value;
    ogs_debug("    TSC[UE:%d,AMF:%d] KSI[UE:%d,AMF:%d]",
            amf_ue->nas.ue.tsc, amf_ue->nas.amf.tsc,
            amf_ue->nas.ue.ksi, amf_ue->nas.amf.ksi);

    /*
     * REGISTRATION_REQUEST
     * SERVICE_REQUEST
     *   Clear Timer and Message
     */
    CLEAR_AMF_UE_ALL_TIMERS(amf_ue);

    if (SECURITY_CONTEXT_IS_VALID(amf_ue) &&
        !gmm_check_ngksi(amf_ue, ngksi->tsc, ngksi->value)) {
        return OGS_5GMM_CAUSE_UE_IDENTITY_CANNOT_BE_DERIVED_BY_THE_NETWORK;
    }

    if (SECURITY_CONTEXT_IS_VALID(amf_ue)) {
        ogs_kdf_kgnb_and_kn3iwf(
                amf_ue->kamf, amf_ue->ul_count.i32,
                amf_ue->nas.access_type, amf_ue->kgnb);
        ogs_kdf_nh_gnb(amf_ue->kamf, amf_ue->kgnb, amf_ue->nh);
        amf_ue->nhcc = 1;
    }

    ogs_debug("    OLD TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&amf_ue->nr_tai.plmn_id), amf_ue->nr_tai.tac.v);
    ogs_debug("    OLD NR_CGI[PLMN_ID:%06x,CELL_ID:0x%llx]",
            ogs_plmn_id_hexdump(&amf_ue->nr_cgi.plmn_id),
            (long long)amf_ue->nr_cgi.cell_id);
    ogs_debug("    TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&ran_ue->saved.nr_tai.plmn_id),
            ran_ue->saved.nr_tai.tac.v);
    ogs_debug("    NR_CGI[PLMN_ID:%06x,CELL_ID:0x%llx]",
            ogs_plmn_id_hexdump(&ran_ue->saved.nr_cgi.plmn_id),
            (long long)ran_ue->saved.nr_cgi.cell_id);

    /* Copy Stream-No/NR-TAI/NR-CGI from ran_ue */
    amf_ue->gnb_ostream_id = ran_ue->gnb_ostream_id;
    memcpy(&amf_ue->nr_tai, &ran_ue->saved.nr_tai, sizeof(ogs_5gs_tai_t));
    memcpy(&amf_ue->nr_cgi, &ran_ue->saved.nr_cgi, sizeof(ogs_nr_cgi_t));
    amf_ue->ue_location_timestamp = ogs_time_now();

    /* Check TAI */
    served_tai_index = amf_find_served_tai(&amf_ue->nr_tai);
    if (served_tai_index < 0) {
        ogs_error("Cannot find Served TAI[PLMN_ID:%06x,TAC:%d]",
            ogs_plmn_id_hexdump(&amf_ue->nr_tai.plmn_id), amf_ue->nr_tai.tac.v);
        return OGS_5GMM_CAUSE_TRACKING_AREA_NOT_ALLOWED;
    }
    ogs_debug("    SERVED_TAI_INDEX[%d]", served_tai_index);

    ogs_info("[%s]    5G-S_GUTI[AMF_ID:0x%x,M_TMSI:0x%x]",
        AMF_UE_HAVE_SUCI(amf_ue) ? amf_ue->suci : "Unknown ID",
        ogs_amf_id_hexdump(&amf_ue->current.guti.amf_id),
        amf_ue->current.guti.m_tmsi);

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

ogs_nas_5gmm_cause_t gmm_handle_service_update(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue,
        ogs_nas_5gs_service_request_t *service_request)
{
    amf_sess_t *sess = NULL;
    uint16_t psimask = 0;
    int xact_count = 0, r;

    ogs_nas_uplink_data_status_t *uplink_data_status = NULL;
    ogs_nas_pdu_session_status_t *pdu_session_status = NULL;
    ogs_nas_allowed_pdu_session_status_t *allowed_pdu_session_status = NULL;

    ogs_assert(amf_ue);
    ogs_assert(ran_ue);
    ogs_assert(service_request);

    uplink_data_status = &service_request->uplink_data_status;
    ogs_assert(uplink_data_status);
    pdu_session_status = &service_request->pdu_session_status;
    ogs_assert(pdu_session_status);
    allowed_pdu_session_status = &service_request->allowed_pdu_session_status;
    ogs_assert(allowed_pdu_session_status);

    if (service_request->presencemask &
        OGS_NAS_5GS_SERVICE_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT) {

        return gmm_handle_nas_message_container(
                ran_ue, amf_ue, OGS_NAS_5GS_SERVICE_REQUEST,
                &service_request->nas_message_container);
    } else {
        /*
        * 3GPPTS 24.501, 5.6.1 Service request procedure
        * c) the UE, in 5GMM-IDLE mode over 3GPP access,
        *    has uplink signalling pending:
        *    the Uplink data status IE shall not be included,
        *    the UE shall set the service type IE to "signalling".
        * d) the UE, in 5GMM-IDLE mode over 3GPP access,
        *    has uplink user data pending:
        *    the Uplink data status IE shall be included, the service type IE
        *    in the SERVICE REQUEST message shall be set to "data".
        */
        if (service_request->ngksi.type == OGS_NAS_SERVICE_TYPE_DATA &&
                !(service_request->presencemask &
                OGS_NAS_5GS_SERVICE_REQUEST_UPLINK_DATA_STATUS_PRESENT)) {
            ogs_info("Service type data, but no Uplink user data pending");
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        if (service_request->ngksi.type == OGS_NAS_SERVICE_TYPE_SIGNALLING &&
                (service_request->presencemask &
                OGS_NAS_5GS_SERVICE_REQUEST_UPLINK_DATA_STATUS_PRESENT)) {
            ogs_info("Service type signalling, but Uplink user data pending");
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
    }

    xact_count = amf_sess_xact_count(amf_ue);

    /*
     * TS24.501
     * 5.6.1.5 Service request procedure not accepted by the network
     *
     * If the AMF needs to initiate PDU session status synchronisation
     * or a PDU session status IE was included in the SERVICE REQUEST message,
     * the AMF shall include a PDU session status IE in the SERVICE REJECT
     * message to indicate which PDU sessions associated with the access type
     * the SERVICE REJECT message is sent over are active in the AMF.
     * If the PDU session status IE is included in the SERVICE REJECT message
     * and if the message is integrity protected, then the UE shall perform
     * a local release of all those PDU sessions which are active
     * on the UE side associated with the access type the SERVICE REJECT
     * message is sent over, but are indicated by the AMF as being inactive.
     */
    if ((service_request->presencemask &
            OGS_NAS_5GS_SERVICE_REQUEST_PDU_SESSION_STATUS_PRESENT) == 0) {
        amf_ue->nas.present.pdu_session_status = 0;
    } else {
        amf_ue->nas.present.pdu_session_status = 1;

        psimask = 0;
        psimask |= pdu_session_status->psi << 8;
        psimask |= pdu_session_status->psi >> 8;

        ogs_list_for_each(&amf_ue->sess_list, sess) {
            if ((psimask & (1 << sess->psi)) == 0) {
                if (SESSION_CONTEXT_IN_SMF(sess)) {
                    amf_nsmf_pdusession_sm_context_param_t param;

                    memset(&param, 0, sizeof(param));
                    param.ue_location = true;
                    param.ue_timezone = true;

                    r = amf_sbi_send_release_session(
                        ran_ue, sess,
                        AMF_RELEASE_SM_CONTEXT_SERVICE_ACCEPT, &param);
                    if (r != OGS_OK)
                        ogs_error("[%s:%d] Cannot release SM context for "
                                "Service Request [%d]",
                                amf_ue->supi, sess->psi, r);
                }
            }
        }
    }

    if ((service_request->presencemask &
        OGS_NAS_5GS_SERVICE_REQUEST_ALLOWED_PDU_SESSION_STATUS_PRESENT) == 0) {
        amf_ue->nas.present.allowed_pdu_session_status = 0;
    } else {
        amf_ue->nas.present.allowed_pdu_session_status = 1;
        ogs_error("Not implemented for Allowed PDU Session Status IE");
    }

    if ((service_request->presencemask &
            OGS_NAS_5GS_SERVICE_REQUEST_UPLINK_DATA_STATUS_PRESENT) == 0) {
        amf_ue->nas.present.uplink_data_status = 0;
    } else {
        amf_ue->nas.present.uplink_data_status = 1;

        psimask = 0;
        psimask |= uplink_data_status->psi << 8;
        psimask |= uplink_data_status->psi >> 8;

        ogs_list_for_each(&amf_ue->sess_list, sess) {
            if (psimask & (1 << sess->psi)) {
                if (SESSION_CONTEXT_IN_SMF(sess))
                    amf_sbi_send_activating_session(
                            ran_ue, sess,
                            AMF_UPDATE_SM_CONTEXT_SERVICE_REQUEST);
            }
        }
    }

    if (amf_sess_xact_count(amf_ue) == xact_count) {
        r = nas_5gs_send_service_accept(amf_ue);
        /* A local send failure does not invalidate the Service Request. */
        if (r != OGS_OK)
            ogs_error("[%s] Cannot send Service Accept", amf_ue->supi);

        /* The Accept can carry setup transfers saved before paging.
         * A later Service Request must not send them again. */
        AMF_UE_CLEAR_N2_TRANSFER(amf_ue, pdu_session_resource_setup_request);
    }

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

int gmm_handle_deregistration_request(amf_ue_t *amf_ue,
        ogs_nas_5gs_deregistration_request_from_ue_t *deregistration_request)
{
    int r, state, xact_count = 0;
    ran_ue_t *ran_ue = NULL;
    ogs_nas_de_registration_type_t *de_registration_type = NULL;
    amf_nsmf_pdusession_sm_context_param_t param;

    ogs_assert(amf_ue);
    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    ogs_assert(ran_ue);
    ogs_assert(deregistration_request);

    de_registration_type = &deregistration_request->de_registration_type;

    /* Set 5GS De-registration Type */
    memcpy(&amf_ue->nas.de_registration,
            de_registration_type, sizeof(ogs_nas_de_registration_type_t));
    amf_ue->nas.message_type = OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE;

    amf_ue->nas.ue.tsc = de_registration_type->tsc;
    amf_ue->nas.ue.ksi = de_registration_type->ksi;
    ogs_debug("    TSC[UE:%d,AMF:%d] KSI[UE:%d,AMF:%d]",
            amf_ue->nas.ue.tsc, amf_ue->nas.amf.tsc,
            amf_ue->nas.ue.ksi, amf_ue->nas.amf.ksi);

    if (deregistration_request->de_registration_type.switch_off)
        ogs_debug("    Switch-Off");

    ogs_info("[%s]    SUCI", amf_ue->suci);

    xact_count = amf_sess_xact_count(amf_ue);

    state = AMF_UE_INITIATED_DE_REGISTERED;

    memset(&param, 0, sizeof(param));
    param.cause = OpenAPI_cause_REL_DUE_TO_UNSPECIFIED_REASON;
    param.ngApCause.group = NGAP_Cause_PR_nas;
    param.ngApCause.value = NGAP_CauseNas_deregister;
    param.gmm_cause = OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
    param.ue_location = true;
    param.ue_timezone = true;

    r = amf_sbi_send_release_all_sessions(ran_ue, amf_ue, state, &param);
    if (r != OGS_OK)
        ogs_error("[UE:%d] Cannot release all SM contexts during "
                "UE-initiated deregistration [%d]", amf_ue->id, r);

    /* A pending SMF release can resume deregistration on its response.
     * If none is pending and no request was started, continue here. */
    if (!AMF_SESSION_RELEASE_PENDING(amf_ue) &&
        amf_sess_xact_count(amf_ue) == xact_count) {
        r = amf_sbi_send_de_registration_cleanup(amf_ue, state);
        if (r == OGS_DONE) {
            /* Nothing left to clean up: finish the de-registration */
            r = nas_5gs_send_de_registration_accept(amf_ue);
            if (r != OGS_OK)
                ogs_error("[UE:%d] nas_5gs_send_de_registration_accept() "
                        "failed [%d]", amf_ue->id, r);
        } else if (r != OGS_OK) {
            ogs_error("[UE:%d] Cannot continue UE-initiated "
                    "de-registration cleanup [%d]", amf_ue->id, r);
        }
    }

    return r;
}

int gmm_handle_authentication_response(amf_ue_t *amf_ue,
        ogs_nas_5gs_authentication_response_t *authentication_response)
{
    ogs_nas_authentication_response_parameter_t
        *authentication_response_parameter = NULL;
    uint8_t hxres_star[OGS_MAX_RES_LEN];

    ogs_assert(amf_ue);
    ogs_assert(authentication_response);

    authentication_response_parameter = &authentication_response->
                authentication_response_parameter;

    ogs_debug("[%s] Authentication response", amf_ue->suci);

    CLEAR_AMF_UE_TIMER(amf_ue->t3560);

    if (authentication_response_parameter->length != OGS_MAX_RES_LEN) {
        ogs_error("[%s] Invalid length [%d]",
                amf_ue->suci, authentication_response_parameter->length);
        return OGS_ERROR;
    }

    ogs_kdf_hxres_star(
            amf_ue->rand, authentication_response_parameter->res, hxres_star);

    if (memcmp(hxres_star, amf_ue->hxres_star, OGS_MAX_RES_LEN) != 0) {
        ogs_warn("[%s] MAC failure", amf_ue->suci);
        ogs_log_hexdump(OGS_LOG_WARN,
                authentication_response_parameter->res,
                authentication_response_parameter->length);
        ogs_log_hexdump(OGS_LOG_WARN, hxres_star, OGS_MAX_RES_LEN);
        ogs_log_hexdump(OGS_LOG_WARN,
                amf_ue->hxres_star, OGS_MAX_RES_LEN);
        return OGS_ERROR;
    }

    memcpy(amf_ue->xres_star, authentication_response_parameter->res,
            authentication_response_parameter->length);

    return OGS_OK;
}

ogs_nas_5gmm_cause_t gmm_handle_identity_response(amf_ue_t *amf_ue,
        ogs_nas_5gs_identity_response_t *identity_response)
{
    ran_ue_t *ran_ue = NULL;
    uint8_t gmm_cause;

    ogs_nas_5gs_mobile_identity_t *mobile_identity = NULL;
    ogs_nas_5gs_mobile_identity_suci_t *mobile_identity_suci = NULL;
    ogs_nas_5gs_mobile_identity_header_t *mobile_identity_header = NULL;

    ogs_assert(identity_response);

    ogs_assert(amf_ue);
    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    ogs_assert(ran_ue);
    ogs_assert(identity_response);

    mobile_identity = &identity_response->mobile_identity;

    if (!mobile_identity->length || !mobile_identity->buffer) {
        ogs_error("No Mobile Identity");
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    mobile_identity_header =
            (ogs_nas_5gs_mobile_identity_header_t *)mobile_identity->buffer;

    if (mobile_identity_header->type == OGS_NAS_5GS_MOBILE_IDENTITY_SUCI) {
        if (mobile_identity->length <
                (OGS_NAS_5GS_MOBILE_IDENTITY_SUCI_MIN_SIZE + 1)) {
            ogs_error("Too short SUCI Mobile Identity [%d:%d]",
                    mobile_identity->length,
                    OGS_NAS_5GS_MOBILE_IDENTITY_SUCI_MIN_SIZE + 1);
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }

        mobile_identity_suci =
            (ogs_nas_5gs_mobile_identity_suci_t *)mobile_identity->buffer;
        ogs_assert(mobile_identity_suci);
        if (mobile_identity_suci->h.supi_format !=
                OGS_NAS_5GS_SUPI_FORMAT_IMSI) {
            ogs_error("Not implemented SUPI format [%d]",
                mobile_identity_suci->h.supi_format);
            return OGS_ERROR;
        }
        if (mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_NULL &&
            mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_PROFILE_A &&
            mobile_identity_suci->protection_scheme_id !=
                OGS_PROTECTION_SCHEME_PROFILE_B) {
            ogs_error("Invalid ProtectionSchemeID(%d) in SUCI",
                mobile_identity_suci->protection_scheme_id);
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        ogs_nas_to_plmn_id(&amf_ue->home_plmn_id,
                &mobile_identity_suci->nas_plmn_id);

        gmm_cause = gmm_cause_from_access_control(&amf_ue->home_plmn_id);
        if (gmm_cause != OGS_5GMM_CAUSE_REQUEST_ACCEPTED) {
            ogs_error("Rejected by PLMN-ID access control");
            return gmm_cause;
        }

        if (amf_ue_set_suci(amf_ue, mobile_identity) != OGS_OK) {
            ogs_error("Invalid SUCI");
            return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
        }
        ogs_info("[%s]    SUCI", amf_ue->suci);
    } else {
        ogs_error("Not supported Identity type[%d]",
                mobile_identity_header->type);
    }

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

ogs_nas_5gmm_cause_t gmm_handle_security_mode_complete(amf_ue_t *amf_ue,
        ogs_nas_5gs_security_mode_complete_t *security_mode_complete)
{
    ran_ue_t *ran_ue = NULL;
    ogs_nas_5gs_mobile_identity_t *imeisv = NULL;
    ogs_nas_mobile_identity_imeisv_t *mobile_identity_imeisv = NULL;

    ogs_assert(amf_ue);
    ran_ue = ran_ue_find_by_id(amf_ue->ran_ue_id);
    ogs_assert(ran_ue);
    ogs_assert(security_mode_complete);

    /*
     * TS33.501
     * Ch 6.4.6. Protection of initial NAS message
     *
     * UE should send NAS Container in Security mode complete message.
     * Otherwise, Open5GS will send Registration reject message.
     *
     * Step 4: The UE shall send the NAS Security Mode Complete message
     * to the network in response to a NAS Security Mode Command message.
     * The NAS Security Mode Complete message shall be ciphered and
     * integrity protected. Furthermore the NAS Security Mode Complete message
     * shall include the complete initial NAS message in a NAS Container
     * if either requested by the AMF or the UE sent the initial NAS message
     * unprotected. The AMF shall use the complete initial NAS message
     * that is in the NAS container as the message to respond to.
     */
    if ((security_mode_complete->presencemask &
        OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NAS_MESSAGE_CONTAINER_PRESENT)
            == 0) {
        ogs_error("No NAS Message Container in Security mode complete message");
        return OGS_5GMM_CAUSE_MESSAGE_NOT_COMPATIBLE_WITH_THE_PROTOCOL_STATE;
    }

    if (security_mode_complete->presencemask &
        OGS_NAS_5GS_SECURITY_MODE_COMPLETE_IMEISV_PRESENT) {

        imeisv = &security_mode_complete->imeisv;
        ogs_assert(imeisv);
        mobile_identity_imeisv =
            (ogs_nas_mobile_identity_imeisv_t *)imeisv->buffer;
        ogs_assert(mobile_identity_imeisv);

        /*
         * Forget the IMEISV of an earlier procedure first. If the new one is
         * invalid, the 5G-EIR check must see no PEI instead of checking the
         * previous equipment, and the SMF, UDM and PCF must not get it.
         */
        if (amf_ue->pei) {
            ogs_free(amf_ue->pei);
            amf_ue->pei = NULL;
        }
        amf_ue->imeisv_bcd[0] = 0;
        amf_ue->masked_imeisv_len = 0;
        memset(&amf_ue->nas_mobile_identity_imeisv, 0,
                sizeof(amf_ue->nas_mobile_identity_imeisv));

        /* Check the container before reading even its identity type. */
        if (imeisv->length != sizeof(*mobile_identity_imeisv)) {
            ogs_error("[%s] Invalid IMEISV length [%d]",
                    amf_ue->supi, imeisv->length);
            ogs_log_hexdump(OGS_LOG_ERROR, imeisv->buffer, imeisv->length);
        } else {
            switch (mobile_identity_imeisv->type) {
            case OGS_NAS_5GS_MOBILE_IDENTITY_IMEISV:
                /* TS23.003 6.2.2 Composition of IMEISV
                 *
                 * The International Mobile station Equipment Identity and
                 * Software Version Number (IMEISV) is composed.
                 *
                 * TAC(8 digits) - SNR(6 digits) - SVN(2 digits)
                 * IMEISV(16 digits) ==> 8bytes
                 */
                if (ogs_nas_imeisv_to_bcd(mobile_identity_imeisv,
                            imeisv->length, amf_ue->imeisv_bcd) != OGS_OK) {
                    ogs_error("[%s] Invalid IMEISV encoding", amf_ue->supi);
                    ogs_log_hexdump(OGS_LOG_ERROR,
                            imeisv->buffer, imeisv->length);
                    break;
                }
                memcpy(&amf_ue->nas_mobile_identity_imeisv,
                    mobile_identity_imeisv, imeisv->length);
                ogs_nas_imeisv_bcd_to_buffer(amf_ue->imeisv_bcd,
                        amf_ue->masked_imeisv, &amf_ue->masked_imeisv_len);
                amf_ue->masked_imeisv[5] = 0xff;
                amf_ue->masked_imeisv[6] = 0xff;
                amf_ue->pei = ogs_msprintf("imeisv-%s", amf_ue->imeisv_bcd);
                ogs_assert(amf_ue->pei);
                break;
            default:
                ogs_error("[%s] Invalid IMEISV Type [%d]",
                        amf_ue->supi, mobile_identity_imeisv->type);
                break;
            }
        }
    }

    if (security_mode_complete->presencemask &
        OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NAS_MESSAGE_CONTAINER_PRESENT) {

        return gmm_handle_nas_message_container(
                ran_ue, amf_ue, OGS_NAS_5GS_SECURITY_MODE_COMPLETE,
                &security_mode_complete->nas_message_container);
    }

    return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
}

/*
 * Return the N1 SM message that the UE has just sent, because the AMF does
 * not accept it. The 5GSM layer of the UE then learns of the refusal.
 *
 * TS 24.501 7.3.2 c): cause #90 for a reserved PDU session ID and for an ID
 * without a session. The clause does not name an initial request with the
 * unassigned ID 0. The AMF answers it in the same way.
 *
 * TS 24.501 5.4.5.3.1 e): cause #91 if the DNN is the reason, otherwise #90.
 */
static void send_back_received_gsm_message(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue, uint8_t psi,
        ogs_nas_payload_container_t *payload_container,
        ogs_nas_5gmm_cause_t cause)
{
    int rv;
    ogs_pkbuf_t *gsmbuf = NULL;

    gsmbuf = ogs_pkbuf_alloc(NULL, payload_container->length);
    if (!gsmbuf) {
        ogs_error("[%s:%d] ogs_pkbuf_alloc() failed [%d]",
                amf_ue->supi, psi, payload_container->length);
        return;
    }
    ogs_pkbuf_put_data(gsmbuf,
            payload_container->buffer, payload_container->length);

    rv = nas_5gs_send_dl_nas_transport(ran_ue, amf_ue, psi,
            OGS_NAS_PAYLOAD_CONTAINER_N1_SM_INFORMATION, gsmbuf, cause, 0);
    if (rv != OGS_OK)
        ogs_error("[%s:%d] nas_5gs_send_dl_nas_transport() failed [%d]",
                amf_ue->supi, psi, rv);
}

int gmm_handle_ul_nas_transport(ran_ue_t *ran_ue, amf_ue_t *amf_ue,
        ogs_nas_5gs_ul_nas_transport_t *ul_nas_transport)
{
    int r;
    ogs_slice_data_t *selected_slice = NULL;
    amf_sess_t *sess = NULL;
    bool new_session = false;

    ogs_nas_payload_container_type_t *payload_container_type = NULL;
    ogs_nas_payload_container_t *payload_container = NULL;
    ogs_nas_pdu_session_identity_2_t *pdu_session_id = NULL;
    ogs_nas_request_type_t *request_type = NULL;
    ogs_nas_s_nssai_t *nas_s_nssai = NULL;
    ogs_nas_dnn_t *dnn = NULL;
    ogs_nas_5gsm_header_t *gsm_header = NULL;

    ogs_assert(amf_ue);
    ogs_assert(ran_ue);
    ogs_assert(ul_nas_transport);

    payload_container_type = &ul_nas_transport->payload_container_type;
    ogs_assert(payload_container_type);
    payload_container = &ul_nas_transport->payload_container;
    ogs_assert(payload_container);

    if (!payload_container_type->value) {
        ogs_error("[%s] No Payload container type", amf_ue->supi);
        r = nas_5gs_send_gmm_status(
                amf_ue, OGS_5GMM_CAUSE_INVALID_MANDATORY_INFORMATION);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return OGS_ERROR;
    }

    if (!payload_container->length) {
        ogs_error("[%s] No Payload container length", amf_ue->supi);
        r = nas_5gs_send_gmm_status(
                amf_ue, OGS_5GMM_CAUSE_INVALID_MANDATORY_INFORMATION);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return OGS_ERROR;
    }

    if (!payload_container->buffer) {
        ogs_error("[%s] No Payload container buffer", amf_ue->supi);
        r = nas_5gs_send_gmm_status(
                amf_ue, OGS_5GMM_CAUSE_INVALID_MANDATORY_INFORMATION);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return OGS_ERROR;
    }

    if ((ul_nas_transport->presencemask &
        OGS_NAS_5GS_UL_NAS_TRANSPORT_PDU_SESSION_ID_PRESENT) == 0) {
        ogs_error("[%s] No PDU session ID", amf_ue->supi);
        r = nas_5gs_send_gmm_status(
                amf_ue, OGS_5GMM_CAUSE_INVALID_MANDATORY_INFORMATION);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return OGS_ERROR;
    }

    pdu_session_id = &ul_nas_transport->pdu_session_id;
    request_type = &ul_nas_transport->request_type;

    switch (payload_container_type->value) {
    case OGS_NAS_PAYLOAD_CONTAINER_N1_SM_INFORMATION:
        if (payload_container->length < sizeof(ogs_nas_5gsm_header_t)) {
            ogs_error("[%s] Payload container too short [%d]",
                    amf_ue->supi, payload_container->length);
            r = nas_5gs_send_gmm_status(
                    amf_ue, OGS_5GMM_CAUSE_INVALID_MANDATORY_INFORMATION);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return OGS_ERROR;
        }

        /*
         * A UE can use only 1 to 15. PDU session status and the other
         * session lists in NAS have no bit for a higher ID, so the AMF
         * would release such a session at the next Service request.
         */
        if (*pdu_session_id == OGS_NAS_PDU_SESSION_IDENTITY_UNASSIGNED ||
            *pdu_session_id > OGS_NAS_5GS_PDU_SESSION_IDENTITY_MAX) {
            ogs_warn("[%s] Invalid PDU session identity [%d]",
                    amf_ue->supi, *pdu_session_id);
            send_back_received_gsm_message(
                    ran_ue, amf_ue, *pdu_session_id, payload_container,
                    OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED);
            return OGS_ERROR;
        }

        gsm_header = (ogs_nas_5gsm_header_t *)payload_container->buffer;
        ogs_assert(gsm_header);

        if (gsm_header->message_type ==
                OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST) {
            sess = amf_sess_find_by_psi(amf_ue, *pdu_session_id);
            if (!sess) {
                sess = amf_sess_add(amf_ue, *pdu_session_id);
                ogs_assert(sess);
                new_session = true;
            } else {
            /*
             * These are variables that should be initialized
             * when a PDU session establishment message is received
             * for an existing session.
             *
             * Keep the NAS message types until the previous release
             * finishes so it can recognize the re-establishment request.
             */
                sess->pdu_session_resource_release_complete = false;
                sess->pdu_session_release_complete_received = false;
            }
        } else {
            sess = amf_sess_find_by_psi(amf_ue, *pdu_session_id);
            if (!sess) {
                ogs_warn("[%s:%d] No Session Context [%d]",
                    amf_ue->supi, *pdu_session_id, gsm_header->message_type);
                send_back_received_gsm_message(
                        ran_ue, amf_ue, *pdu_session_id, payload_container,
                        OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED);
                return OGS_ERROR;
            }
        }

        sess->request_type = request_type->value;

        /*
         * To check if Reactivation Request has been used.
         *
         * During the PFCP recovery process,
         * when a Reactivation Request is sent to PDU session release command,
         * the UE simultaneously sends PDU session release complete and
         * PDU session establishment request.
         *
         * In this case, old_gsm_type is PDU session release command and
         * current_gsm_type is PDU session establishment request.
         */
        sess->old_gsm_type = sess->current_gsm_type;
        sess->current_gsm_type = gsm_header->message_type;

        if (sess->payload_container)
            ogs_pkbuf_free(sess->payload_container);

        sess->payload_container_type = payload_container_type->value;
        sess->payload_container =
            ogs_pkbuf_alloc(NULL, payload_container->length);
        ogs_assert(sess->payload_container);
        ogs_pkbuf_put_data(sess->payload_container,
                payload_container->buffer, payload_container->length);

        if (gsm_header->message_type ==
                OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST) {

            int i, j, k;
            ogs_nas_5gmm_cause_t cause =
                OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED;

            nas_s_nssai = &ul_nas_transport->s_nssai;
            ogs_assert(nas_s_nssai);
            dnn = &ul_nas_transport->dnn;
            ogs_assert(dnn);


            for (i = 0; i < amf_ue->num_of_slice; i++) {
                if (i >= OGS_MAX_NUM_OF_SLICE) {
                    ogs_warn("Ignore max slice count overflow [%d>=%d]",
                            amf_ue->num_of_slice, OGS_MAX_NUM_OF_SLICE);
                    break;
                }
                if (ul_nas_transport->presencemask &
                        OGS_NAS_5GS_UL_NAS_TRANSPORT_S_NSSAI_PRESENT) {
                    ogs_nas_s_nssai_ie_t ie;
                    if (ogs_nas_parse_s_nssai(&ie, nas_s_nssai) != 0) {
                        if (ie.sst == amf_ue->slice[i].s_nssai.sst &&
                            ie.sd.v == amf_ue->slice[i].s_nssai.sd.v) {

                            if (ie.mapped_hplmn_sst_presence) {
                                sess->mapped_hplmn_presence = true;
                                sess->mapped_hplmn.sst = ie.mapped_hplmn_sst;
                                sess->mapped_hplmn.sd.v = ie.mapped_hplmn_sd.v;
                            }

                            /* PASS */

                        } else {
                            continue;
                        }
                    }
                }
                for (j = 0; j < amf_ue->allowed_nssai.num_of_s_nssai; j++) {
                    if (j >= OGS_MAX_NUM_OF_SLICE) {
                        ogs_warn("Ignore max slice count overflow [%d>=%d]",
                                amf_ue->allowed_nssai.num_of_s_nssai,
                                OGS_MAX_NUM_OF_SLICE);
                        break;
                    }
                    if (amf_ue->slice[i].s_nssai.sst ==
                            amf_ue->allowed_nssai.s_nssai[j].sst &&
                        amf_ue->slice[i].s_nssai.sd.v ==
                            amf_ue->allowed_nssai.s_nssai[j].sd.v) {

                        /* The slice is allowed. Only the DNN can fail now. */
                        cause = OGS_5GMM_CAUSE_DNN_NOT_SUPPORTED_OR_NOT_SUBSCRIBED_IN_THE_SLICE;

                        if (ul_nas_transport->presencemask &
                                OGS_NAS_5GS_UL_NAS_TRANSPORT_DNN_PRESENT) {
                            for (k = 0;
                                    k < amf_ue->slice[i].num_of_session; k++) {
                                if (k >= OGS_MAX_NUM_OF_SESS) {
                                    ogs_warn("Ignore max session "
                                        "count overflow [%d>=%d]",
                                        amf_ue->slice[i].num_of_session,
                                        OGS_MAX_NUM_OF_SESS);
                                    break;
                                }
                                if (!ogs_strcasecmp(dnn->value,
                                            amf_ue->slice[i].session[k].name)) {

                                    selected_slice = amf_ue->slice + i;
                                    ogs_assert(selected_slice);

                                    if (sess->dnn)
                                        ogs_free(sess->dnn);
                                    sess->dnn = ogs_strdup(dnn->value);
                                    ogs_assert(sess->dnn);

                                    sess->lbo_roaming_allowed =
                                        amf_ue->slice[i].
                                        session[k].lbo_roaming_allowed;
                                } else {
                                    continue;
                                }
                            }

                        } else {
                            selected_slice = amf_ue->slice + i;
                            ogs_assert(selected_slice);

                            if (selected_slice->num_of_session) {
                                if (sess->dnn)
                                    ogs_free(sess->dnn);
                                sess->dnn = ogs_strdup(
                                        selected_slice->session[0].name);
                                ogs_assert(sess->dnn);
                                sess->lbo_roaming_allowed =
                                    amf_ue->slice[i].
                                    session[0].lbo_roaming_allowed;
                            }
                        }
                    }
                }
            }

            if (!selected_slice || !sess->dnn) {
                ogs_warn("[%s] Ue requested DNN \"%s\" Not Supported OR "
                            "Not Subscribed in the Slice", amf_ue->supi, dnn->value);
                send_back_received_gsm_message(
                        ran_ue, amf_ue, *pdu_session_id, payload_container,
                        cause);

                /*
                 * If this function created the session context,
                 * it should be removed before returning. Otherwise,
                 * the session context remains in amf_ue->sess_list
                 * until the UE context is released.
                 */
                if (new_session)
                    amf_sess_remove(sess);

                return OGS_ERROR;
            }

            /* Store S-NSSAI */
            sess->s_nssai.sst = selected_slice->s_nssai.sst;
            sess->s_nssai.sd.v = selected_slice->s_nssai.sd.v;

            ogs_info("UE SUPI[%s] DNN[%s] LBO[%d] S_NSSAI[SST:%d SD:0x%x] "
                    "smContextRef[%s] smContextResourceURI[%s]",
                amf_ue->supi, sess->dnn, sess->lbo_roaming_allowed,
                sess->s_nssai.sst, sess->s_nssai.sd.v,
                sess->sm_context_ref ? sess->sm_context_ref : "NULL",
                sess->sm_context_resource_uri ?
                    sess->sm_context_resource_uri : "NULL");

            if (!SESSION_CONTEXT_IN_SMF(sess)) {
                ogs_sbi_nf_instance_t *v_smf_instance = NULL;
                ogs_sbi_nf_instance_t *h_smf_instance = NULL;
                ogs_sbi_discovery_option_t *v_discovery_option = NULL;

                amf_nnssf_nsselection_param_t param;

                OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;
                OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
                OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;

                service_name = OpenAPI_service_name_nsmf_pdusession;
                target_nf_type = ogs_sbi_service_name_to_nf_type(service_name);
                ogs_assert(target_nf_type);
                requester_nf_type = NF_INSTANCE_TYPE(
                        ogs_sbi_self()->nf_instance);
                ogs_assert(requester_nf_type);

                int state = AMF_CREATE_SM_CONTEXT_NO_STATE;

                /********************************************
                 * Visited Discovery Option
                 *******************************************/
                v_discovery_option = ogs_sbi_discovery_option_new();
                ogs_assert(v_discovery_option);

                ogs_sbi_discovery_option_add_snssais(
                        v_discovery_option, &sess->s_nssai);
                ogs_sbi_discovery_option_set_dnn(
                        v_discovery_option, sess->dnn);
                ogs_sbi_discovery_option_set_tai(
                        v_discovery_option, &amf_ue->nr_tai);

                /********************************************
                 * Parameter for nnssf-nsselection build
                 *******************************************/
                memset(&param, 0, sizeof(param));
                param.slice_info_for_pdu_session.presence = true;
                param.slice_info_for_pdu_session.snssai = &sess->s_nssai;

                if (ogs_sbi_plmn_id_in_vplmn(&amf_ue->home_plmn_id) == true) {

                    if (sess->lbo_roaming_allowed == true)
                        param.slice_info_for_pdu_session.roaming_indication =
                            OpenAPI_roaming_indication_LOCAL_BREAKOUT;
                    else
                        param.slice_info_for_pdu_session.roaming_indication =
                            OpenAPI_roaming_indication_HOME_ROUTED_ROAMING;

                    param.home_plmn_id = &amf_ue->home_plmn_id;

                } else
                    param.slice_info_for_pdu_session.roaming_indication =
                        OpenAPI_roaming_indication_NON_ROAMING;

                param.tai = &amf_ue->nr_tai;

                /********************************************
                 * Check Visited SMF Instance
                 *******************************************/
                v_smf_instance = OGS_SBI_GET_NF_INSTANCE(
                        sess->sbi.service_name_array[service_name]);
                if (!v_smf_instance) {
                    v_smf_instance =
                        ogs_sbi_nf_instance_find_by_discovery_param(
                                target_nf_type,
                                requester_nf_type,
                                v_discovery_option);
                    if (v_smf_instance) {
                        ogs_info("V-SMF Instance [%s](LIST)",
                                v_smf_instance->id);
                        OGS_SBI_SETUP_NF_INSTANCE(
                                sess->sbi.service_name_array[service_name],
                                v_smf_instance);
                    } else
                        ogs_info("No V-SMF Instance");
                } else
                    ogs_info("V-SMF Instance [%s](SESSION)",
                            v_smf_instance->id);

                if (v_smf_instance) {
                    ogs_info("V-SMF Instance [%s]", v_smf_instance->id);
                    if (param.slice_info_for_pdu_session.roaming_indication ==
                            OpenAPI_roaming_indication_HOME_ROUTED_ROAMING) {

                /********************************************
                 * Check Home SMF Instance
                 *******************************************/
                        /* Home-Routed roaming */
                        ogs_info("Home-Routed Roaming");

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

                            ogs_assert(ogs_local_conf()->
                                    num_of_serving_plmn_id);
                            for (i = 0; i <
                                    ogs_local_conf()->num_of_serving_plmn_id;
                                    i++) {
                                ogs_sbi_discovery_option_add_requester_plmn_list(
                                        h_discovery_option,
                                        &ogs_local_conf()->serving_plmn_id[i]);
                            }

                            h_smf_instance =
                                ogs_sbi_nf_instance_find_by_discovery_param(
                                        target_nf_type,
                                        requester_nf_type,
                                        h_discovery_option);
                            if (h_smf_instance) {
                                ogs_info("H-SMF Instance [%s](LIST)",
                                        h_smf_instance->id);
                                OGS_SBI_SETUP_NF_INSTANCE(
                                        sess->sbi.home_nsmf_pdusession,
                                        h_smf_instance);
                            } else
                                ogs_info("No H-SMF Instance");

                            ogs_sbi_discovery_option_free(h_discovery_option);

                        } else
                            ogs_info("H-SMF Instance [%s](SESSION)",
                                    h_smf_instance->id);

                        if (h_smf_instance) {
                            /* Both V-SMF and H-SMF Discovered */
                            ogs_info("H-SMF Instance [%s]", h_smf_instance->id);
                        } else {
                            /* No H-SMF Instance */
                            ogs_info("H-SMF not discovered");
                            state = AMF_SMF_SELECTION_IN_VPLMN_IN_HOME_ROUTED;
                        }

                    } else {
                        /* Non-roaming or LBO roaming */
                        ogs_info("V-SMF discovered in "
                                "Non-Roaming or LBO-Roaming[%d]",
                                sess->lbo_roaming_allowed);
                    }
                } else {
                    /* No V-SMF Instance */
                    if (param.slice_info_for_pdu_session.roaming_indication ==
                            OpenAPI_roaming_indication_HOME_ROUTED_ROAMING) {
                        ogs_info("V-SMF not discovered in HOME-ROUTED");
                        state = AMF_SMF_SELECTION_IN_VPLMN_IN_HOME_ROUTED;
                    } else {
                        ogs_info("V-SMF not discovered in NON-ROAMING OR LBO");
                        state =
                            AMF_SMF_SELECTION_IN_VPLMN_IN_NON_ROAMING_OR_LBO;
                    }
                }

                if (state == AMF_SMF_SELECTION_IN_VPLMN_IN_NON_ROAMING_OR_LBO ||
                        state == AMF_SMF_SELECTION_IN_VPLMN_IN_HOME_ROUTED) {
                    /********************************************
                     * Send nnssf-nsselection (GET)
                     *******************************************/
                    ogs_info("nnssf-nsselection[%d:%d:%p:%p]",
                            state,
                            param.slice_info_for_pdu_session.roaming_indication,
                            v_smf_instance,
                            h_smf_instance);
                    r = amf_sess_sbi_discover_and_send(
                            OpenAPI_service_name_nnssf_nsselection, NULL,
                            amf_nnssf_nsselection_build_get,
                            ran_ue, sess, state, &param);
                    ogs_sbi_discovery_option_free(v_discovery_option);
                    if (r != OGS_OK) {
                        ogs_error("[%s:%d] Cannot request SMF selection "
                                "from NSSF [state:%d,rv:%d]",
                                amf_ue->supi, sess->psi, state, r);
                        goto payload_not_forwarded;
                    }

                } else if (state == AMF_CREATE_SM_CONTEXT_NO_STATE) {
                    /********************************************
                     * Send nsmf-pdusession (CREATE SM CONTEXT)
                     *******************************************/
                    ogs_info("nsmf_pdusession [%d:%p:%p]",
                            param.slice_info_for_pdu_session.roaming_indication,
                            v_smf_instance,
                            h_smf_instance);
                    r = amf_sess_sbi_discover_and_send(
                            OpenAPI_service_name_nsmf_pdusession,
                            v_discovery_option,
                            amf_nsmf_pdusession_build_create_sm_context,
                            ran_ue, sess, state, NULL);
                    if (r != OGS_OK) {
                        ogs_error("[%s:%d] Cannot send Create SM Context "
                                "to SMF [%d]", amf_ue->supi, sess->psi, r);
                        goto payload_not_forwarded;
                    }

                } else {
                    ogs_error("Invalid state [%d]", state);
                    ogs_assert_if_reached();
                }

            } else {
                amf_nsmf_pdusession_sm_context_param_t param;

                memset(&param, 0, sizeof(param));
                param.release = 1;
                param.cause = OpenAPI_cause_REL_DUE_TO_DUPLICATE_SESSION_ID;

                r = amf_sess_sbi_discover_and_send(
                        OpenAPI_service_name_nsmf_pdusession, NULL,
                        amf_nsmf_pdusession_build_update_sm_context,
                        ran_ue, sess,
                        AMF_UPDATE_SM_CONTEXT_DUPLICATED_PDU_SESSION_ID,
                        &param);
                if (r != OGS_OK) {
                    ogs_error("[%s:%d] Cannot request SM context release "
                            "for duplicate PSI [%d]", amf_ue->supi, sess->psi, r);
                    goto payload_not_forwarded;
                }
            }

        } else {
            if (!SESSION_CONTEXT_IN_SMF(sess)) {
                ogs_error("[%s:%d] Session Context is not in SMF [%d]",
                    amf_ue->supi, sess->psi, gsm_header->message_type);
                r = nas_5gs_send_back_gsm_message(ran_ue, sess,
                        OGS_5GMM_CAUSE_DNN_NOT_SUPPORTED_OR_NOT_SUBSCRIBED_IN_THE_SLICE, 0);
                if (r != OGS_OK)
                    ogs_error("nas_5gs_send_back_gsm_message() failed [%d]", r);
                return OGS_ERROR;
            }

            if (gsm_header->message_type ==
                    OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE) {
                amf_nsmf_pdusession_sm_context_param_t param;

                memset(&param, 0, sizeof(param));
                param.n1smbuf = sess->payload_container;

                param.ue_location = true;
                param.ue_timezone = true;

                r = amf_sess_sbi_discover_and_send(
                        OpenAPI_service_name_nsmf_pdusession, NULL,
                        amf_nsmf_pdusession_build_update_sm_context,
                        ran_ue, sess,
                        AMF_UPDATE_SM_CONTEXT_N1_RELEASED, &param);
                if (r != OGS_OK) {
                    ogs_error("[%s:%d] Cannot forward PDU Session Release "
                            "Complete to SMF [%d]", amf_ue->supi, sess->psi, r);
                    goto payload_not_forwarded;
                }
            } else {
                amf_nsmf_pdusession_sm_context_param_t param;

                memset(&param, 0, sizeof(param));
                param.n1smbuf = sess->payload_container;

                r = amf_sess_sbi_discover_and_send(
                        OpenAPI_service_name_nsmf_pdusession, NULL,
                        amf_nsmf_pdusession_build_update_sm_context,
                        ran_ue, sess, AMF_UPDATE_SM_CONTEXT_MODIFIED, &param);
                if (r != OGS_OK) {
                    ogs_error("[%s:%d] Cannot forward N1 SM message to SMF "
                            "[type:%d,rv:%d]", amf_ue->supi, sess->psi,
                            gsm_header->message_type, r);
                    goto payload_not_forwarded;
                }
            }

            switch (gsm_header->message_type) {
            case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE:
            case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_REJECT:
                if (PAGING_ONGOING(amf_ue) == true) {

                    gmm_configuration_update_command_param_t param;
                /*
                 * TS24.501
                 * 5.4.4 Generic UE configuration update procedure
                 * 5.4.4.1 General
                 *
                 * This procedure shall be initiated by the network to assign
                 * a new 5G-GUTI to the UE after a successful service request
                 * procedure invoked as a response to a paging request
                 * from the network and before the release
                 * of the N1 NAS signalling connection.
                 *
                 * If the service request procedure was triggered
                 * due to 5GSM downlink signalling pending, the procedure
                 * for assigning a new 5G-GUTI can be initiated by the network
                 * after the transport of the 5GSM downlink signalling.
                 */
                    amf_ue_new_guti(amf_ue);

                    memset(&param, 0, sizeof(param));
                    param.acknowledgement_requested = 1;
                    param.guti = 1;
                    r = nas_5gs_send_configuration_update_command(
                            amf_ue, &param);
                    ogs_expect(r == OGS_OK);
                    ogs_assert(r != OGS_ERROR);

                    AMF_UE_CLEAR_PAGING_INFO(amf_ue);
                }
                break;
            case OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE:
                sess->pdu_session_release_complete_received = true;
                if (sess->pdu_session_resource_release_complete == true)
                    CLEAR_SESSION_CONTEXT(sess);
                break;
            default:
                break;
            }
        }
        break;

    default:
        ogs_error("[%s] Unknown Payload container type [%d]",
            amf_ue->supi, payload_container_type->value);
        r = nas_5gs_send_gmm_status(amf_ue,
                OGS_5GMM_CAUSE_MESSAGE_TYPE_NON_EXISTENT_OR_NOT_IMPLEMENTED);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return OGS_ERROR;
    }

    return OGS_OK;

payload_not_forwarded:
    /* TS 24.501 5.4.5.3.2: return the original N1 SM payload to the UE
     * when the AMF cannot forward it. */
    r = nas_5gs_send_back_gsm_message(ran_ue, sess,
            OGS_5GMM_CAUSE_PAYLOAD_WAS_NOT_FORWARDED, AMF_NAS_BACKOFF_TIME);
    if (r != OGS_OK)
        ogs_error("[%s:%d] Cannot return N1 SM message to UE [%d]",
                amf_ue->supi, sess->psi, r);
    /* A new local session has no SMF context to keep. An existing
     * session can still be used when the UE retries the N1 message. */
    if (new_session)
        amf_sess_remove(sess);
    return OGS_ERROR;
}

static ogs_nas_5gmm_cause_t gmm_handle_nas_message_container(
        ran_ue_t *ran_ue, amf_ue_t *amf_ue, uint8_t message_type,
        ogs_nas_message_container_t *nas_message_container)
{
    int gmm_cause;
    uint8_t expected_message_type = 0;

    ogs_pkbuf_t *nasbuf = NULL;
    ogs_nas_5gs_message_t nas_message;

    ogs_assert(amf_ue);
    ogs_assert(ran_ue);
    ogs_assert(nas_message_container);

    if (!nas_message_container->buffer || !nas_message_container->length) {
        ogs_error("No NAS message container [%p:%d]",
            nas_message_container->buffer,nas_message_container->length);
        return OGS_5GMM_CAUSE_MESSAGE_NOT_COMPATIBLE_WITH_THE_PROTOCOL_STATE;
    }

    nasbuf = ogs_pkbuf_alloc(NULL, nas_message_container->length);
    ogs_assert(nasbuf);
    ogs_pkbuf_put_data(nasbuf,
            nas_message_container->buffer, nas_message_container->length);

    /*
     * 3GPP TS 24.501 version 16.6.0 Release 16
     * 4.4 NAS security
     * 4.4.6 Protection of initial NAS signalling messages
     *
     * 1) the UE needs to send non-cleartext IEs in a REGISTRATION REQUEST
     * or SERVICE REQUEST message, the UE includes the entire REGISTRATION
     * REQUEST or SERVICE REQUEST message (i.e. containing both cleartext IEs
     * and non-cleartext IEs) in the NAS message container IE and shall cipher
     * the value part of the NAS message container IE. The UE shall then send
     * a REGISTRATION REQUEST or SERVICE REQUEST message containing
     * the cleartext IEs and the NAS message container IE;
     */
    switch (message_type) {
    case OGS_NAS_5GS_REGISTRATION_REQUEST:
    case OGS_NAS_5GS_SERVICE_REQUEST:
        switch (amf_ue->selected_enc_algorithm) {
        case OGS_NAS_SECURITY_ALGORITHMS_128_NEA1:
        case OGS_NAS_SECURITY_ALGORITHMS_128_NEA2:
        case OGS_NAS_SECURITY_ALGORITHMS_128_NEA3:
            ogs_nas_encrypt(amf_ue->selected_enc_algorithm,
                amf_ue->knas_enc, amf_ue->ul_count.i32,
                amf_ue->nas.access_type,
                OGS_NAS_SECURITY_UPLINK_DIRECTION, nasbuf);
        default:
            break;
        }
    default:
        break;
    }

    if (ogs_nas_5gmm_decode(&nas_message, nasbuf) != OGS_OK) {
        ogs_error("ogs_nas_5gmm_decode() failed");
        ogs_pkbuf_free(nasbuf);
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    /*
     * 3GPP TS 24.501 4.4.6 / TS 33.501 6.4.6
     *
     * Only an initial NAS message (REGISTRATION REQUEST or SERVICE REQUEST)
     * may be carried in the NAS message container IE. Reject any other
     * inner message type with SEMANTICALLY_INCORRECT_MESSAGE rather than
     * dispatching it.
     */
    switch (nas_message.gmm.h.message_type) {
    case OGS_NAS_5GS_REGISTRATION_REQUEST:
    case OGS_NAS_5GS_SERVICE_REQUEST:
        break;
    default:
        ogs_error("[%s] Unexpected NAS message type [%d] in "
                "NAS message container [outer:%d]",
                amf_ue->supi,
                nas_message.gmm.h.message_type, message_type);
        ogs_pkbuf_free(nasbuf);
        return OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;
    }

    /*
     * The protected NAS message must match the procedure being resumed.
     * In SecurityModeComplete, the procedure is the previously stored
     * initial NAS message. Otherwise, it is the current outer message.
     *
     * Without this check, a SECURITY MODE COMPLETE container can carry an
     * initial NAS message of a different type than the one that triggered
     * the security mode control procedure. The AMF would then resume on
     * the other path, bypassing per-procedure preconditions (e.g.
     * allowed_nssai is populated only on the registration path) and reach
     * ngap_ue_build_initial_context_setup_request() with an empty
     * allowed_nssai, hitting ogs_assert(amf_ue->allowed_nssai.num_of_s_nssai)
     * and aborting open5gs-amfd (issue #4422).
     */
    expected_message_type =
        (message_type == OGS_NAS_5GS_SECURITY_MODE_COMPLETE) ?
            amf_ue->nas.message_type : message_type;
    if (nas_message.gmm.h.message_type != expected_message_type) {
        ogs_error("[%s] NAS message type mismatch in NAS message container "
                "[expected:%d, received:%d, outer:%d]",
                amf_ue->supi,
                expected_message_type,
                nas_message.gmm.h.message_type,
                message_type);
        ogs_pkbuf_free(nasbuf);
        return OGS_5GMM_CAUSE_MESSAGE_NOT_COMPATIBLE_WITH_THE_PROTOCOL_STATE;
    }

    gmm_cause = OGS_5GMM_CAUSE_SEMANTICALLY_INCORRECT_MESSAGE;

    switch (nas_message.gmm.h.message_type) {
        case OGS_NAS_5GS_REGISTRATION_REQUEST:
            ogs_debug("Registration request in NAS message container");
            gmm_cause = gmm_handle_registration_update(
                    ran_ue, amf_ue, &nas_message.gmm.registration_request);
            break;
        case OGS_NAS_5GS_SERVICE_REQUEST:
            ogs_debug("Service request in NAS message container");
            gmm_cause = gmm_handle_service_update(
                    ran_ue, amf_ue, &nas_message.gmm.service_request);
            break;
        default:
            ogs_error("Unknown message [%d]", nas_message.gmm.h.message_type);
    }

    ogs_pkbuf_free(nasbuf);
    return gmm_cause;
}

static uint8_t gmm_cause_from_access_control(ogs_plmn_id_t *plmn_id)
{
    int i;

    ogs_assert(plmn_id);

    /* No Access Control */
    if (amf_self()->num_of_access_control == 0)
        return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;

    for (i = 0; i < amf_self()->num_of_access_control; i++) {
        if (memcmp(&amf_self()->access_control[i].plmn_id,
                        plmn_id, OGS_PLMN_ID_LEN) == 0) {
            if (amf_self()->access_control[i].reject_cause)
                return amf_self()->access_control[i].reject_cause;
            else
                return OGS_5GMM_CAUSE_REQUEST_ACCEPTED;
        }
    }

    if (amf_self()->default_reject_cause)
        return amf_self()->default_reject_cause;

    return OGS_5GMM_CAUSE_PLMN_NOT_ALLOWED;
}
