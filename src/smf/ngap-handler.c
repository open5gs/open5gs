/*
 * Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>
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

#include "ngap-handler.h"
#include "sbi-path.h"
#include "pfcp-path.h"
#include "ngap-path.h"

int ngap_handle_pdu_session_resource_setup_response_transfer(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *qos_flow = NULL;

    int rv, i, r;

    uint32_t remote_dl_teid;
    ogs_ip_t remote_dl_ip;
    ogs_pfcp_outer_header_creation_t outer_header_creation;
    int outer_header_creation_len;

    bool far_update = false;
    int num_of_qos_flow_modified = 0;

    NGAP_PDUSessionResourceSetupResponseTransfer_t message;

    NGAP_QosFlowPerTNLInformation_t *dLQosFlowPerTNLInformation = NULL;

    NGAP_UPTransportLayerInformation_t *uPTransportLayerInformation = NULL;
    NGAP_GTPTunnel_t *gTPTunnel = NULL;

    NGAP_AssociatedQosFlowList_t *associatedQosFlowList = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("PDUSessionResourceSetupResponseTransfer");

    rv = ogs_asn_decode(
            &asn_DEF_NGAP_PDUSessionResourceSetupResponseTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    rv = OGS_ERROR;

    dLQosFlowPerTNLInformation = message.dLQosFlowPerTNLInformation;
    if (!dLQosFlowPerTNLInformation) {
        ogs_error("[%s:%d] No DLQosFlowPerTNLInformation",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No DLQosFlowPerTNLInformation", smf_ue->supi);
        goto cleanup;
    }

    uPTransportLayerInformation =
        dLQosFlowPerTNLInformation->uPTransportLayerInformation;
    if (!uPTransportLayerInformation) {
        ogs_error("[%s:%d] No UPTransportLayerInformation",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No UPTransportLayerInformation", smf_ue->supi);
        goto cleanup;
    }

    if (uPTransportLayerInformation->present !=
        NGAP_UPTransportLayerInformation_PR_gTPTunnel) {
        ogs_error(
            "[%s:%d] Unknown NGAP_UPTransportLayerInformation.present [%d]",
            smf_ue->supi, sess->psi,
            uPTransportLayerInformation->present);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Unknown NGAP_UPTransportLayerInformation.present",
                smf_ue->supi);
        goto cleanup;
    }

    gTPTunnel = uPTransportLayerInformation->choice.gTPTunnel;
    if (!gTPTunnel) {
        ogs_error("[%s:%d] No GTPTunnel", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No GTPTunnel", smf_ue->supi);
        goto cleanup;
    }

    rv = ogs_asn_BIT_STRING_to_ip(
            &gTPTunnel->transportLayerAddress, &remote_dl_ip);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] No transportLayerAddress", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No transportLayerAddress", smf_ue->supi);
        goto cleanup;
    }

    /* All QoS flows share the same downlink tunnel. */
    rv = ogs_pfcp_ip_to_outer_header_creation(&remote_dl_ip,
            &outer_header_creation, &outer_header_creation_len);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Invalid downlink tunnel address",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Invalid downlink tunnel address", smf_ue->supi);
        goto cleanup;
    }
    ogs_asn_OCTET_STRING_to_uint32(&gTPTunnel->gTP_TEID, &remote_dl_teid);
    outer_header_creation.teid = remote_dl_teid;

    /* Need to Update? */
    if (memcmp(&sess->remote_dl_ip,
                &remote_dl_ip, sizeof(sess->remote_dl_ip)) != 0 ||
        sess->remote_dl_teid != remote_dl_teid)
        far_update = true;

    /*
     * Do NOT commit sess->remote_dl_ip/teid here.
     * They are committed below, atomically with the PFCP Session
     * Modification Request, only after we confirm at least one
     * matching qos_flow exists. Otherwise an incomplete or stale
     * PDUSessionResourceSetupResponseTransfer would leave SMF
     * pointing at a new endpoint that UPF never learned about.
     * See issue #4413.
     */

    if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
        ogs_list_for_each(&sess->bearer_list, qos_flow) {
            ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
            ogs_assert(dl_far);
            if (dl_far->apply_action != OGS_PFCP_APPLY_ACTION_FORW) {
                far_update = true;
            }

            dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
            dl_far->outer_header_creation = outer_header_creation;
            dl_far->outer_header_creation_len = outer_header_creation_len;
            num_of_qos_flow_modified++;
        }
    } else {
        associatedQosFlowList =
            dLQosFlowPerTNLInformation->associatedQosFlowList;
        if (!associatedQosFlowList) {
            ogs_error("[%s:%d] No AssociatedQosFlowList",
                    smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "No AssociatedQosFlowList", smf_ue->supi);
            goto cleanup;
        }

        for (i = 0; i < OGS_ASN_LIST_COUNT(associatedQosFlowList); i++) {
            NGAP_AssociatedQosFlowItem_t *associatedQosFlowItem = NULL;
            associatedQosFlowItem = OGS_ASN_LIST_GET(associatedQosFlowList, i);

            if (associatedQosFlowItem) {
                qos_flow = smf_qos_flow_find_by_qfi(
                        sess, associatedQosFlowItem->qosFlowIdentifier);

                if (qos_flow) {
                    ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
                    ogs_assert(dl_far);
                    if (dl_far->apply_action != OGS_PFCP_APPLY_ACTION_FORW) {
                        far_update = true;
                    }

                    dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
                    dl_far->outer_header_creation = outer_header_creation;
                    dl_far->outer_header_creation_len =
                            outer_header_creation_len;
                    num_of_qos_flow_modified++;
                }
            }
        }
    }

    /*
     * Guard: if the session-level remote DL endpoint changed but no
     * per-flow FAR was actually touched (e.g. AssociatedQosFlowList
     * references QFIs that match no qos_flow in sess->bearer_list),
     * sending a PFCP Session Modification Request would build an
     * empty modify list and abort smf_n4_build_pdr_to_modify_list().
     * Bail out without mutating sess state. See issue #4413.
     */
    if (far_update && num_of_qos_flow_modified == 0) {
        ogs_error("[%s:%d] No matching QoS flow to modify - "
                "skipping PFCP Session Modification",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No matching QoS flow", smf_ue->supi);
        goto cleanup;
    }

    /* A network-triggered Service Request can restore the user plane
     * without an ACTIVATING update from the AMF. */
    if (num_of_qos_flow_modified &&
        sess->up_cnx_state == OpenAPI_up_cnx_state_DEACTIVATED)
        sess->up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;

    if (far_update) {
        uint64_t pfcp_flags = OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_ACTIVATE;

        /* Atomically commit session state with the PFCP send below. */
        memcpy(&sess->remote_dl_ip, &remote_dl_ip, sizeof(sess->remote_dl_ip));
        sess->remote_dl_teid = remote_dl_teid;
    /*
     * UE-requested PDU Session Modification(ACTIVATED)
     *
     * 1.  V: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_DL_ONLY|
     *        OGS_PFCP_MODIFY_OUTER_HEADER_REMOVAL|OGS_PFCP_MODIFY_ACTIVATE
     * 2.  V*: if (sess->up_cnx_state == OpenAPI_up_cnx_state_ACTIVATING)
     *            pfcp_flags |= OGS_PFCP_MODIFY_FROM_ACTIVATING;
     * 3.  V: flags & OGS_PFCP_MODIFY_FROM_ACTIVATING ?
     *           SMF_UPDATE_STATE_HR_ACTIVATED_FROM_ACTIVATING :
     *           SMF_UPDATE_STATE_HR_ACTIVATED_FROM_NON_ACTIVATING,
     * 4.  V: OpenAPI_request_indication_UE_REQ_PDU_SES_MOD
     * 5.  V: smf_nsmf_pdusession_build_hsmf_update_data
     * 6.  H: smf_nsmf_handle_update_data_in_hsmf
     * 7.  H: OpenAPI_request_indication_UE_REQ_PDU_SES_MOD
     * 8.  H: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_DL_ONLY|
     *        OGS_PFCP_MODIFY_ACTIVATE
     * 9.  H: ogs_sbi_send_http_status_no_content
     * 10. V: case SMF_UPDATE_STATE_HR_ACTIVATED_FROM_ACTIVATING:
     *           sess->up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;
     *           smf_sbi_send_sm_context_updated_data_up_cnx_state(
     *               OpenAPI_up_cnx_state_ACTIVATED);
     *        case SMF_UPDATE_STATE_HR_ACTIVATED_FROM_NON_ACTIVATING:
     *           ogs_sbi_send_http_status_no_content
     */
        if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
            pfcp_flags |= OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING;
            pfcp_flags |= OGS_PFCP_MODIFY_OUTER_HEADER_REMOVAL;

            if (sess->up_cnx_state == OpenAPI_up_cnx_state_ACTIVATING)
                pfcp_flags |= OGS_PFCP_MODIFY_FROM_ACTIVATING;
        }

        ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_all_pdr_modification_request(
                sess, stream, pfcp_flags, 0, 0));
    } else {
#if 0 /* Modified by pull request #1729 */
        /* ACTIVATED Is NOT Included in RESPONSE */
        ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));
#else
        if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
            sess->nsmf_param.request_indication =
                OpenAPI_request_indication_UE_REQ_PDU_SES_MOD;

            sess->nsmf_param.up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;

            sess->nsmf_param.serving_network = true;

            ogs_assert(OGS_OK ==
                    ogs_sockaddr_to_ip(
                        sess->local_dl_addr, sess->local_dl_addr6,
                        &sess->nsmf_param.dl_ip));
            sess->nsmf_param.dl_teid = sess->local_dl_teid;

            sess->nsmf_param.an_type = sess->an_type;
            sess->nsmf_param.rat_type = sess->sbi_rat_type;

            r = smf_sbi_discover_and_send(
                    OpenAPI_service_name_nsmf_pdusession, NULL,
                    smf_nsmf_pdusession_build_hsmf_update_data, sess, stream,
                    sess->up_cnx_state == OpenAPI_up_cnx_state_ACTIVATING ?
                        SMF_UPDATE_STATE_ACTIVATED_FROM_ACTIVATING :
                        SMF_UPDATE_STATE_ACTIVATED_FROM_NON_ACTIVATING,
                    NULL);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else {
            if (sess->up_cnx_state == OpenAPI_up_cnx_state_ACTIVATING) {
                sess->up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;
                smf_sbi_send_sm_context_updated_data_up_cnx_state(
                        sess, stream, OpenAPI_up_cnx_state_ACTIVATED);
            } else {
                ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));
            }
        }
#endif
    }

    rv = OGS_OK;
cleanup:
    ogs_asn_free(
            &asn_DEF_NGAP_PDUSessionResourceSetupResponseTransfer, &message);
    return rv;
}

int ngap_handle_pdu_session_resource_setup_unsuccessful_transfer(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    int r, rv;

    NGAP_PDUSessionResourceSetupUnsuccessfulTransfer_t message;
    NGAP_Cause_t *Cause = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("PDUSessionResourceSetupUnsuccessfulTransfer");

    rv = ogs_asn_decode(
            &asn_DEF_NGAP_PDUSessionResourceSetupUnsuccessfulTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    rv = OGS_ERROR;

    Cause = message.cause;
    if (!Cause) {
        ogs_error("[%s:%d] No Cause", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No Cause", smf_ue->supi);
        goto cleanup;
    }

    if (Cause->present == NGAP_Cause_PR_radioNetwork &&
        Cause->choice.radioNetwork ==
            NGAP_CauseRadioNetwork_multiple_PDU_session_ID_instances) {
        ogs_warn("    Cause[Group:%d Cause:%d]",
                Cause->present, (int)Cause->choice.radioNetwork);
    } else {
        ogs_error("    Cause[Group:%d Cause:%d]",
                Cause->present, (int)Cause->choice.radioNetwork);
    }

    sess->up_cnx_state = OpenAPI_up_cnx_state_DEACTIVATED;

    if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
    /*
     * UE-requested PDU Session Modification(DEACTIVATED)
     *
     * For Home Routed Roaming, delegate PFCP deactivation to H-SMF by
     * sending UP_CNX_STATE=DEACTIVATED via HsmfUpdateData.
     *
     * 1.  V*: OpenAPI_request_indication_UE_REQ_PDU_SES_MOD
     * 2.  V*: smf_nsmf_pdusession_build_hsmf_update_data
     *         SMF_UPDATE_STATE_HR_DEACTIVATED
     * 3.  H: smf_nsmf_handle_update_data_in_hsmf
     * 4.  H: OpenAPI_request_indication_UE_REQ_PDU_SES_MOD
     * 5.  H: OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING|OGS_PFCP_MODIFY_DL_ONLY|
     *        OGS_PFCP_MODIFY_DEACTIVATE
     * 6.  H: ogs_sbi_send_http_status_no_content
     * 7.  V: case SMF_UPDATE_STATE_HR_DEACTIVATED:
     * 8.  V: smf_sbi_send_sm_context_updated_data_up_cnx_state(
     *          OpenAPI_up_cnx_state_DEACTIVATED)
     */
        sess->nsmf_param.request_indication =
            OpenAPI_request_indication_UE_REQ_PDU_SES_MOD;

        sess->nsmf_param.up_cnx_state = OpenAPI_up_cnx_state_DEACTIVATED;

        sess->nsmf_param.ngap_cause.group = Cause->present;
        sess->nsmf_param.ngap_cause.value = (int)Cause->choice.radioNetwork;

        r = smf_sbi_discover_and_send(
                OpenAPI_service_name_nsmf_pdusession, NULL,
                smf_nsmf_pdusession_build_hsmf_update_data,
                sess, stream, SMF_UPDATE_STATE_DEACTIVATED, NULL);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
    } else {
    /*
     * TS23.502
     * 4.2.3 Service Request procedures
     * 4.2.3.2 UE Triggered Service Request
     *
     * 15. ...
     * If a PDU Session is rejected by the serving NG-RAN
     * with an indication that the PDU Session was rejected
     * because User Plane Security Enforcement is not supported
     * in the serving NG-RAN and the User Plane Enforcement Policy
     * indicates "Required" as described in clause 5.10.3
     * of TS 23.501 [2], the SMF shall trigger the release
     * of this PDU Session.
     *
     * In all other cases of PDU Session rejection,
     * the SMF can decide whether to release the PDU Session
     * or to deactivate the UP connection of this PDU Session.
     *
     *
     * TS29.502
     *
     * 5.2.2.3.2
     * Activation and Deactivation of the User Plane connection
     * of a PDU session
     * 5.2.2.3.2.2
     * Activation of User Plane connectivity of a PDU session
     *
     * 3. ...
     * N2 SM information received from the 5G-AN
     * (see PDU Session Resource Setup Unsuccessful Transfer IE
     * in clause 9.3.4.16 of 3GPP TS 38.413 [9]),
     * including the Cause of the failure, if resources failed
     * to be established for the PDU session.
     *
     * Upon receipt of this request, the SMF shall:
     * - consider that the activation of the User Plane connection
     *   has failed and set the upCnxState attribute to DEACTIVATED"
     *   otherwise.
     */
        ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_all_pdr_modification_request(
                sess, stream,
                OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_DEACTIVATE, 0, 0));
    }

    rv = OGS_OK;
cleanup:
    ogs_asn_free(
        &asn_DEF_NGAP_PDUSessionResourceSetupUnsuccessfulTransfer, &message);
    return rv;
}

int ngap_handle_pdu_session_resource_modify_response_transfer(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *qos_flow = NULL;
    int r, rv, i;

    ogs_pfcp_far_t *dl_far = NULL;
    ogs_pfcp_outer_header_creation_t outer_header_creation;
    int outer_header_creation_len;

    NGAP_PDUSessionResourceModifyResponseTransfer_t message;

    NGAP_QosFlowAddOrModifyResponseList_t *qosFlowAddOrModifyResponseList;
    NGAP_QosFlowListWithCause_t *qosFlowFailedToAddOrModifyList = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("PDUSessionResourceModifyResponseTransfer");

    rv = ogs_asn_decode(
            &asn_DEF_NGAP_PDUSessionResourceModifyResponseTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    rv = OGS_ERROR;

    if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
        /* Home Routed Roaming */
        rv = OGS_OK;

        if (sess->up_cnx_state == OpenAPI_up_cnx_state_ACTIVATING) {
            sess->up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;
            smf_sbi_send_sm_context_updated_data_up_cnx_state(
                    sess, stream, OpenAPI_up_cnx_state_ACTIVATED);
        } else {
            ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));
        }

        goto cleanup;
    }

    qosFlowAddOrModifyResponseList = message.qosFlowAddOrModifyResponseList;
    qosFlowFailedToAddOrModifyList = message.qosFlowFailedToAddOrModifyList;

    if (qosFlowFailedToAddOrModifyList) {
    /*
     * TS38.413
     * 8.2.3.2 Successful Operation
     *
     * If the NAS-PDU IE is received for the PDU session, the NG-RAN node
     * shall pass it to the UE only if at least one of the requests
     * included in the PDU Session Resource Modify Request Transfer IE
     * is successful
     *
     * For a PDU session or a QoS flow which failed to be modified,
     * the NG-RAN node shall fall back to the configuration of
     * the PDU session or the QoS flow as it was configured prior to
     * the reception of the PDU SESSION RESOURCE MODIFY REQUEST message.
     *
     * When no QoS flow was added or modified, none of the requests is
     * successful and the UE has not received the QoS rules. The QoS flows
     * the NG-RAN node never established are then removed from the SMF
     * and the UPF without N1/N2 signalling, and are not requested again.
     * A QoS flow which failed to be modified is kept as it is.
     */
        if (!qosFlowAddOrModifyResponseList)
            ogs_list_init(&sess->qos_flow_to_modify_list);

        for (i = 0; i < OGS_ASN_LIST_COUNT(qosFlowFailedToAddOrModifyList);
                i++) {
            NGAP_QosFlowWithCauseItem_t *qosFlowWithCauseItem = NULL;
            qosFlowWithCauseItem =
                OGS_ASN_LIST_GET(qosFlowFailedToAddOrModifyList, i);
            if (!qosFlowWithCauseItem)
                continue;

            if (qosFlowWithCauseItem->cause)
                ogs_warn("[%s:%d] QoS flow failed to add or modify [QFI:%d] "
                        "Cause[Group:%d Cause:%d]",
                        smf_ue->supi, sess->psi,
                        (int)qosFlowWithCauseItem->qosFlowIdentifier,
                        qosFlowWithCauseItem->cause->present,
                        (int)qosFlowWithCauseItem->cause->choice.radioNetwork);
            else
                ogs_warn("[%s:%d] QoS flow failed to add or modify [QFI:%d]",
                        smf_ue->supi, sess->psi,
                        (int)qosFlowWithCauseItem->qosFlowIdentifier);

            if (qosFlowAddOrModifyResponseList)
                continue;

            qos_flow = smf_qos_flow_find_by_qfi(
                    sess, qosFlowWithCauseItem->qosFlowIdentifier);
            if (!qos_flow || qos_flow == smf_default_bearer_in_sess(sess))
                continue;

            dl_far = qos_flow->dl_far;
            ogs_assert(dl_far);
            if (dl_far->apply_action & OGS_PFCP_APPLY_ACTION_FORW)
                continue;

            if (ogs_list_exists(&sess->qos_flow_to_modify_list,
                        &qos_flow->to_modify_node))
                continue;

            ogs_list_add(&sess->qos_flow_to_modify_list,
                            &qos_flow->to_modify_node);
        }

        if (!qosFlowAddOrModifyResponseList) {
            rv = OGS_OK;

            if (ogs_list_count(&sess->qos_flow_to_modify_list) == 0)
                ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));
            else
                ogs_assert(OGS_OK ==
                        smf_5gc_pfcp_send_qos_flow_list_modification_request(
                            sess, stream, OGS_PFCP_MODIFY_REMOVE, 0));

            goto cleanup;
        }
    }

    if (!qosFlowAddOrModifyResponseList) {
        /* QosFlow Release */
        rv = OGS_OK;

        ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));

        goto cleanup;
    }

    /* All QoS flows share the same downlink tunnel. */
    r = ogs_pfcp_ip_to_outer_header_creation(&sess->remote_dl_ip,
            &outer_header_creation, &outer_header_creation_len);
    if (r != OGS_OK) {
        ogs_error("[%s:%d] Invalid downlink tunnel address",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Invalid downlink tunnel address", smf_ue->supi);
        goto cleanup;
    }
    outer_header_creation.teid = sess->remote_dl_teid;

    ogs_list_init(&sess->qos_flow_to_modify_list);

    if (qosFlowAddOrModifyResponseList) {
        for (i = 0; i < OGS_ASN_LIST_COUNT(qosFlowAddOrModifyResponseList);
                i++) {
            NGAP_QosFlowAddOrModifyResponseItem_t
                *qosFlowAddOrModifyResponseItem = NULL;
            qosFlowAddOrModifyResponseItem =
                OGS_ASN_LIST_GET(qosFlowAddOrModifyResponseList, i);

            if (qosFlowAddOrModifyResponseItem) {
                qos_flow = smf_qos_flow_find_by_qfi(sess,
                        qosFlowAddOrModifyResponseItem->qosFlowIdentifier);
                if (qos_flow) {
                    /* Adding the same node twice makes the list circular */
                    if (ogs_list_exists(&sess->qos_flow_to_modify_list,
                                &qos_flow->to_modify_node)) {
                        ogs_error("[%s:%d] Duplicate QFI [%d]",
                                smf_ue->supi, sess->psi, qos_flow->qfi);
                        continue;
                    }

                    dl_far = qos_flow->dl_far;
                    ogs_assert(dl_far);

                    dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
                    dl_far->outer_header_creation = outer_header_creation;
                    dl_far->outer_header_creation_len =
                            outer_header_creation_len;

                    ogs_list_add(&sess->qos_flow_to_modify_list,
                                    &qos_flow->to_modify_node);
                }
            }
        }
    }

    if (ogs_list_count(&sess->qos_flow_to_modify_list) == 0) {
        ogs_error("[%s:%d] No QoS flow", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No QoS flow", smf_ue->supi);
        goto cleanup;
    }

    ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_qos_flow_list_modification_request(
                sess, stream,
                OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_ACTIVATE, 0));

    rv = OGS_OK;

cleanup:
    ogs_asn_free(
            &asn_DEF_NGAP_PDUSessionResourceModifyResponseTransfer, &message);
    return rv;
}

int ngap_handle_path_switch_request_transfer(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *qos_flow = NULL;
    int r, rv, i;

    uint32_t remote_dl_teid;
    ogs_ip_t remote_dl_ip;
    ogs_pfcp_outer_header_creation_t outer_header_creation;
    int outer_header_creation_len;

    bool far_update = false;
    int num_of_qos_flow_modified = 0;

    NGAP_PathSwitchRequestTransfer_t message;

    NGAP_UPTransportLayerInformation_t *dL_NGU_UP_TNLInformation = NULL;
    NGAP_QosFlowAcceptedItem_t *acceptedQosFlowItem = NULL;
    NGAP_GTPTunnel_t *gTPTunnel = NULL;

    NGAP_QosFlowAcceptedList_t *qosFlowAcceptedList = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("PathSwitchRequestTransfer");

    rv = ogs_asn_decode(&asn_DEF_NGAP_PathSwitchRequestTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    rv = OGS_ERROR;

    dL_NGU_UP_TNLInformation = message.dL_NGU_UP_TNLInformation;
    if (!dL_NGU_UP_TNLInformation) {
        ogs_error("[%s:%d] No DL-NGU-UP-TNLInformation",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No DL-NGU-UP-TNLInformation", smf_ue->supi);
        goto cleanup;
    }

    if (dL_NGU_UP_TNLInformation->present !=
        NGAP_UPTransportLayerInformation_PR_gTPTunnel) {
        ogs_error(
            "[%s:%d] Unknown dL_NGU_UP_TNLInformation->present [%d]",
            smf_ue->supi, sess->psi, dL_NGU_UP_TNLInformation->present);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Unknown dL_NGU_UP_TNLInformation->present", smf_ue->supi);
        goto cleanup;
    }

    gTPTunnel = dL_NGU_UP_TNLInformation->choice.gTPTunnel;
    if (!gTPTunnel) {
        ogs_error("[%s:%d] No GTPTunnel", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No GTPTunnel", smf_ue->supi);
        goto cleanup;
    }

    rv = ogs_asn_BIT_STRING_to_ip(
            &gTPTunnel->transportLayerAddress, &remote_dl_ip);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] No transportLayerAddress", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No transportLayerAddress", smf_ue->supi);
        goto cleanup;
    }

    /* All QoS flows share the same downlink tunnel. */
    rv = ogs_pfcp_ip_to_outer_header_creation(&remote_dl_ip,
            &outer_header_creation, &outer_header_creation_len);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Invalid downlink tunnel address",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Invalid downlink tunnel address", smf_ue->supi);
        goto cleanup;
    }
    ogs_asn_OCTET_STRING_to_uint32(&gTPTunnel->gTP_TEID, &remote_dl_teid);
    outer_header_creation.teid = remote_dl_teid;

    /* Need to Update? */
    if (memcmp(&sess->remote_dl_ip, &remote_dl_ip, sizeof(sess->remote_dl_ip)) != 0 ||
        sess->remote_dl_teid != remote_dl_teid)
        far_update = true;

    /* sess->remote_dl_ip/teid are committed atomically below, see #4413 */

    if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
        ogs_list_for_each(&sess->bearer_list, qos_flow) {
            ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
            ogs_assert(dl_far);
            if (dl_far->apply_action != OGS_PFCP_APPLY_ACTION_FORW) {
                far_update = true;
            }

            dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
            dl_far->outer_header_creation = outer_header_creation;
            dl_far->outer_header_creation_len = outer_header_creation_len;
            num_of_qos_flow_modified++;
        }
    } else {
        qosFlowAcceptedList = message.qosFlowAcceptedList;
        if (!qosFlowAcceptedList) {
            ogs_error("[%s:%d] No QosFlowAcceptedList",
                    smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "No QosFlowAcceptedList", smf_ue->supi);
            goto cleanup;
        }

        for (i = 0; i < OGS_ASN_LIST_COUNT(qosFlowAcceptedList); i++) {
            acceptedQosFlowItem = OGS_ASN_LIST_GET(qosFlowAcceptedList, i);
            if (acceptedQosFlowItem) {
                smf_bearer_t *qos_flow = smf_qos_flow_find_by_qfi(
                        sess, acceptedQosFlowItem->qosFlowIdentifier);

                if (qos_flow) {
                    ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
                    ogs_assert(dl_far);
                    if (dl_far->apply_action != OGS_PFCP_APPLY_ACTION_FORW) {
                        far_update = true;
                    }

                    dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
                    dl_far->outer_header_creation = outer_header_creation;
                    dl_far->outer_header_creation_len =
                            outer_header_creation_len;
                    num_of_qos_flow_modified++;
                }
            }
        }
    }

    /* See issue #4413 - same guard as in setup_response_transfer */
    if (far_update && num_of_qos_flow_modified == 0) {
        ogs_error("[%s:%d] No matching QoS flow to modify - "
                "skipping PFCP Session Modification",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No matching QoS flow", smf_ue->supi);
        goto cleanup;
    }

    if (far_update) {
        uint64_t pfcp_flags =
            OGS_PFCP_MODIFY_DL_ONLY|OGS_PFCP_MODIFY_ACTIVATE|
            OGS_PFCP_MODIFY_XN_HANDOVER|OGS_PFCP_MODIFY_END_MARKER;

        /* Atomically commit session state with the PFCP send below. */
        memcpy(&sess->remote_dl_ip, &remote_dl_ip, sizeof(sess->remote_dl_ip));
        sess->remote_dl_teid = remote_dl_teid;

        if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
            pfcp_flags |= OGS_PFCP_MODIFY_HOME_ROUTED_ROAMING;
            pfcp_flags |= OGS_PFCP_MODIFY_OUTER_HEADER_REMOVAL;
        }

        ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_all_pdr_modification_request(
                sess, stream, pfcp_flags, 0, 0));
    } else {
        if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
            sess->nsmf_param.request_indication =
                OpenAPI_request_indication_UE_REQ_PDU_SES_MOD;

            sess->nsmf_param.up_cnx_state = OpenAPI_up_cnx_state_ACTIVATED;

            sess->nsmf_param.serving_network = true;

            ogs_assert(OGS_OK ==
                    ogs_sockaddr_to_ip(
                        sess->local_dl_addr, sess->local_dl_addr6,
                        &sess->nsmf_param.dl_ip));
            sess->nsmf_param.dl_teid = sess->local_dl_teid;

            sess->nsmf_param.an_type = sess->an_type;
            sess->nsmf_param.rat_type = sess->sbi_rat_type;

            r = smf_sbi_discover_and_send(
                    OpenAPI_service_name_nsmf_pdusession, NULL,
                    smf_nsmf_pdusession_build_hsmf_update_data, sess, stream,
                    SMF_UPDATE_STATE_ACTIVATED_FROM_XN_HANDOVER,
                    NULL);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        } else {
            ogs_pkbuf_t *n2smbuf =
                ngap_build_path_switch_request_ack_transfer(sess);
            ogs_assert(n2smbuf);

            smf_sbi_send_sm_context_updated_data_n2smbuf(sess, stream,
                OpenAPI_n2_sm_info_type_PATH_SWITCH_REQ_ACK, n2smbuf);
        }
    }

    rv = OGS_OK;

cleanup:
    ogs_asn_free(&asn_DEF_NGAP_PathSwitchRequestTransfer, &message);
    return rv;
}

int ngap_handle_handover_required_transfer(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    int rv;

    NGAP_HandoverRequiredTransfer_t message;

    ogs_pkbuf_t *n2smbuf = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("HandoverRequiredTransfer");

    rv = ogs_asn_decode(&asn_DEF_NGAP_HandoverRequiredTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    /*
     * Always re-evaluate per HO prep: the flag must not carry state from a
     * previous handover.
     *
     * The optional directForwardingPathAvailability IE states that a direct
     * path between source and target exists. Its absence is the normal
     * trigger for indirect forwarding through the UPF, not a statement that
     * forwarding is impossible, so it must not raise DataForwardingNotPossible
     * towards the target: that stops the target allocating a forwarding tunnel
     * and loses everything the source had buffered for the UE.
     *
     * What this SMF builds is indirect forwarding either way, since the tunnel
     * it hands the source is the UPF's, so forwarding is offered whichever way
     * the IE reads. A target that cannot accept it still says so by answering
     * without dataForwardingAccepted.
     */
    ogs_debug("    Direct forwarding path [%s]",
            message.directForwardingPathAvailability ?
                "available" : "not offered");
    sess->handover.data_forwarding_not_possible = false;

    n2smbuf = ngap_build_pdu_session_resource_setup_request_transfer(sess);
    ogs_assert(n2smbuf);

    smf_sbi_send_sm_context_updated_data(
        sess, stream, 0, OpenAPI_ho_state_PREPARING,
        NULL, OpenAPI_n2_sm_info_type_PDU_RES_SETUP_REQ, n2smbuf);

    rv = OGS_OK;

cleanup:
    ogs_asn_free(&asn_DEF_NGAP_HandoverRequiredTransfer, &message);
    return rv;
}

int ngap_handle_handover_request_ack(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_pkbuf_t *pkbuf)
{
    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *qos_flow = NULL;
    int rv, i;
    ogs_ip_t remote_dl_ip;

    NGAP_HandoverRequestAcknowledgeTransfer_t message;

    NGAP_UPTransportLayerInformation_t *dL_NGU_UP_TNLInformation = NULL;
    NGAP_UPTransportLayerInformation_t *dLForwardingUP_TNLInformation = NULL;
    NGAP_QosFlowListWithDataForwarding_t *qosFlowSetupResponseList = NULL;
    NGAP_QosFlowItemWithDataForwarding_t *qosFlowSetupResponseItem = NULL;
    NGAP_GTPTunnel_t *gTPTunnel = NULL;

    ogs_assert(pkbuf);
    ogs_assert(stream);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_debug("HandoverRequestAcknowledgeTransfer");

    rv = ogs_asn_decode(&asn_DEF_NGAP_HandoverRequestAcknowledgeTransfer,
            &message, sizeof(message), pkbuf);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot decode NGAP message",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No N2 SM Info Type", smf_ue->supi);
        goto cleanup;
    }

    rv = OGS_ERROR;

    dL_NGU_UP_TNLInformation = message.dL_NGU_UP_TNLInformation;
    if (!dL_NGU_UP_TNLInformation) {
        ogs_error("[%s:%d] No DL-NGU-UP-TNLInformation",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No DL-NGU-UP-TNLInformation", smf_ue->supi);
        goto cleanup;
    }

    if (dL_NGU_UP_TNLInformation->present !=
        NGAP_UPTransportLayerInformation_PR_gTPTunnel) {
        ogs_error(
            "[%s:%d] Unknown dL_NGU_UP_TNLInformation->present [%d]",
            smf_ue->supi, sess->psi, dL_NGU_UP_TNLInformation->present);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Unknown dL_NGU_UP_TNLInformation->present", smf_ue->supi);
        goto cleanup;
    }

    gTPTunnel = dL_NGU_UP_TNLInformation->choice.gTPTunnel;
    if (!gTPTunnel) {
        ogs_error("[%s:%d] No GTPTunnel", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No GTPTunnel", smf_ue->supi);
        goto cleanup;
    }

    rv = ogs_asn_BIT_STRING_to_ip(&gTPTunnel->transportLayerAddress,
            &remote_dl_ip);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] No transportLayerAddress", smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "No transportLayerAddress", smf_ue->supi);
        goto cleanup;
    }
    if (!remote_dl_ip.ipv4 && !remote_dl_ip.ipv6) {
        ogs_error("[%s:%d] Invalid GTP Tunnel IP (IPv4/IPv6 all zero)",
                smf_ue->supi, sess->psi);
        smf_sbi_send_sm_context_update_error_log(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                "Invalid GTP Tunnel IP (IPv4/IPv6 all zero)", smf_ue->supi);
        goto cleanup;
    }
    /* The tunnel the target serves the UE on once the handover completes.
     * It is kept apart from the indirect forwarding tunnel below, which is
     * optional and would otherwise overwrite it. */
    memcpy(&sess->handover.gnb_n3_ip, &remote_dl_ip,
            sizeof(sess->handover.gnb_n3_ip));
    ogs_asn_OCTET_STRING_to_uint32(&gTPTunnel->gTP_TEID,
            &sess->handover.gnb_n3_teid);

    if (HOME_ROUTED_ROAMING_IN_VSMF(sess)) {
        ogs_list_for_each(&sess->bearer_list, qos_flow) {
            ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
            ogs_assert(dl_far);

            dl_far->handover.prepared = true;
        }
    } else {
        qosFlowSetupResponseList = message.qosFlowSetupResponseList;
        if (!qosFlowSetupResponseList) {
            ogs_error("[%s:%d] No QosFlowSetupResponseList",
                    smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "No QosFlowSetupResponseList", smf_ue->supi);
            goto cleanup;
        }

        for (i = 0; i < OGS_ASN_LIST_COUNT(qosFlowSetupResponseList); i++) {
            qosFlowSetupResponseItem =
                OGS_ASN_LIST_GET(qosFlowSetupResponseList, i);
            if (qosFlowSetupResponseItem) {
                smf_bearer_t *qos_flow = smf_qos_flow_find_by_qfi(
                        sess, qosFlowSetupResponseItem->qosFlowIdentifier);

                if (qos_flow) {
                    ogs_pfcp_far_t *dl_far = qos_flow->dl_far;
                    ogs_assert(dl_far);

                    dl_far->handover.prepared = true;
                }
            }
        }
    }

    dLForwardingUP_TNLInformation = message.dLForwardingUP_TNLInformation;
    if (dLForwardingUP_TNLInformation) {
        if (dLForwardingUP_TNLInformation->present !=
                NGAP_UPTransportLayerInformation_PR_gTPTunnel) {
            ogs_error(
                "[%s:%d] Unknown dLForwardingUP_TNLInformation->present [%d]",
                smf_ue->supi, sess->psi, dL_NGU_UP_TNLInformation->present);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "Unknown dLForwardingUP_TNLInformation->present",
                    smf_ue->supi);
            goto cleanup;
        }

        gTPTunnel = dLForwardingUP_TNLInformation->choice.gTPTunnel;
        if (!gTPTunnel) {
            ogs_error("[%s:%d] No GTPTunnel", smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "No GTPTunnel", smf_ue->supi);
            goto cleanup;
        }

        rv = ogs_asn_BIT_STRING_to_ip(&gTPTunnel->transportLayerAddress,
                &remote_dl_ip);
        if (rv != OGS_OK) {
            ogs_error("[%s:%d] No transportLayerAddress",
                    smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "No transportLayerAddress", smf_ue->supi);
            goto cleanup;
        }
        if (!remote_dl_ip.ipv4 && !remote_dl_ip.ipv6) {
            ogs_error("[%s:%d] Invalid GTP Tunnel IP (IPv4/IPv6 all zero)",
                    smf_ue->supi, sess->psi);
            smf_sbi_send_sm_context_update_error_log(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    "Invalid GTP Tunnel IP (IPv4/IPv6 all zero)", smf_ue->supi);
            goto cleanup;
        }
        memcpy(&sess->handover.remote_dl_ip, &remote_dl_ip,
                sizeof(sess->handover.remote_dl_ip));
        ogs_asn_OCTET_STRING_to_uint32(&gTPTunnel->gTP_TEID,
                &sess->handover.remote_dl_teid);

        sess->handover.indirect_data_forwarding = true;
    } else {
        sess->handover.indirect_data_forwarding = false;
    }

    sess->handover.prepared = true;

    if (sess->handover.indirect_data_forwarding == true) {
        if (smf_sess_have_indirect_data_forwarding(sess) == true) {
            ogs_pfcp_xact_t *xact = NULL;
            ogs_pool_id_t xact_id = sess->handover.indirect_remove_xact_id;

            /*
             * The tunnel of the previous handover is still here because
             * its REMOVE is delayed by handover.duration after completion.
             * Indirect tunnel PDR/FARs are only identified by
             * ACCESS -> ACCESS, so it has to go before the new one is
             * created: REMOVE now, then CREATE after the PFCP response
             * (smf_5gc_n4_handle_session_modification_response).
             */
            ogs_error("We found redundant INDIRECT Tunnel");
            ogs_error("It will be automatically removed");

            /* Claimed once, whether or not it is still there */
            sess->handover.indirect_remove_xact_id = OGS_INVALID_POOL_ID;
            if (xact_id >= OGS_MIN_POOL_ID && xact_id <= OGS_MAX_POOL_ID)
                xact = ogs_pfcp_xact_find_by_id(xact_id);

            if (xact) {
                /*
                 * The delayed REMOVE is still outstanding. Reuse it as
                 * the first step rather than sending a second REMOVE:
                 * the response of a second one would arrive after the
                 * new tunnel was created and delete it from the session,
                 * and its request could remove a reused PDR ID in the UPF.
                 * Send it now if it is still waiting for the timer.
                 */
                xact->modify_flags |= OGS_PFCP_MODIFY_CREATE;
                xact->assoc_stream_id = ogs_sbi_id_from_stream(stream);

                if (xact->tm_delayed_commit->running) {
                    ogs_timer_stop(xact->tm_delayed_commit);
                    ogs_assert(OGS_OK == ogs_pfcp_xact_commit(xact));
                }
            } else {
                ogs_assert(OGS_OK ==
                    smf_5gc_pfcp_send_all_pdr_modification_request(
                        sess, stream,
                        OGS_PFCP_MODIFY_INDIRECT|
                        /*
                         * Firstly, OGS_PFCP_MODIFY_REMOVE is only appled.
                         * And then, after receiving PFCP response message,
                         * we can apply OGS_PFCP_MODIFY_CREATE.
                         *
                         * PFCP build is implemented as below.
                         *
                         * if OGS_PFCP_MODIFY_REMOVE
                         * else if OGS_PFCP_MODIFY_CREATE
                         * else if ..
                         * ...
                         */
                        OGS_PFCP_MODIFY_REMOVE|OGS_PFCP_MODIFY_CREATE,
                        0, 0));
            }
        } else {
            rv = smf_sess_create_indirect_data_forwarding(sess);
            if (rv != OGS_OK) {
                smf_sbi_send_sm_context_update_error_log(stream,
                        OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                        "Cannot create indirect forwarding tunnel",
                        smf_ue->supi);
                goto cleanup;
            }

            ogs_assert(OGS_OK ==
                smf_5gc_pfcp_send_all_pdr_modification_request(
                    sess, stream,
                    OGS_PFCP_MODIFY_INDIRECT|OGS_PFCP_MODIFY_CREATE,
                    0, 0));
        }
    } else {
        ogs_pkbuf_t *n2smbuf = ngap_build_handover_command_transfer(sess);
        ogs_assert(n2smbuf);

        smf_sbi_send_sm_context_updated_data(
            sess, stream, 0, OpenAPI_ho_state_PREPARED,
            NULL, OpenAPI_n2_sm_info_type_HANDOVER_CMD, n2smbuf);
    }

    rv = OGS_OK;

cleanup:
    ogs_asn_free(&asn_DEF_NGAP_HandoverRequestAcknowledgeTransfer, &message);
    return rv;
}
