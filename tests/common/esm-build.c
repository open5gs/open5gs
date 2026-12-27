/*
 * Copyright (C) 2019-2023 by Sukchan Lee <acetcom@gmail.com>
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

#include "test-common.h"

ogs_pkbuf_t *testesm_build_pdn_connectivity_request(
        test_sess_t *sess, bool integrity_protected, uint8_t pdn_type)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_pdn_connectivity_request_t *pdn_connectivity_request =
        &message.esm.pdn_connectivity_request;
    ogs_nas_request_type_t *request_type =
        &pdn_connectivity_request->request_type;

    ogs_nas_access_point_name_t *access_point_name =
        &pdn_connectivity_request->access_point_name;
    ogs_nas_esm_information_transfer_flag_t *esm_information_transfer_flag =
        &pdn_connectivity_request->esm_information_transfer_flag;
    ogs_nas_protocol_configuration_options_t *protocol_configuration_options =
        &pdn_connectivity_request->protocol_configuration_options;
    ogs_nas_extended_protocol_configuration_options_t *extended_protocol_configuration_options =
        &pdn_connectivity_request->extended_protocol_configuration_options;
#if 0
    uint8_t ue_pco[29] = {
        0x80, 0x80, 0x21, 0x10, 0x01, 0x01, 0x00, 0x10, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00,
        0x83, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x0d, 0x00 };
    uint8_t ue_pco[7] = { 0x80, 0x00, 0x0a, 0x00, 0x00, 0x0d, 0x00 };
#else
    uint8_t ue_pco[35] = {
        0x80, 0x80, 0x21, 0x10, 0x01, 0x00, 0x00, 0x10, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00,
        0x83, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x02, 0x00, 0x00,
        0x0a, 0x00, 0x00, 0x10, 0x00 };
#endif

    test_ue_t *test_ue = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));
    if (integrity_protected) {
        message.h.security_header_type =
            OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED;
        message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;
    }

    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;

    if (!sess->pti) {
        ogs_error("PTI should be not NULL in PDU Connectivity Request");
        return NULL;
    }
    message.esm.h.procedure_transaction_identity = sess->pti;

    message.esm.h.message_type = OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST;

    request_type->type = pdn_type;
    request_type->value = sess->pdn_connectivity_param.request_type;
    ogs_assert(request_type->value);

    if (sess->pdn_connectivity_param.apn) {
        pdn_connectivity_request->presencemask |=
            OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST_ACCESS_POINT_NAME_PRESENT;
        ogs_cpystrn(access_point_name->apn, sess->apn,
                ogs_min(strlen(sess->apn), OGS_MAX_APN_LEN) + 1);
        access_point_name->length = strlen(sess->apn);
    }

    if (sess->pdn_connectivity_param.eit ||
        sess->pdn_connectivity_param.eit_no_required) {
        pdn_connectivity_request->presencemask |= OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST_ESM_INFORMATION_TRANSFER_FLAG_PRESENT;
        esm_information_transfer_flag->security_protected_required =
            sess->pdn_connectivity_param.eit;
    }

    if (sess->pdn_connectivity_param.pco) {
        pdn_connectivity_request->presencemask |= OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT;
        protocol_configuration_options->length = sizeof(ue_pco);
        memcpy(protocol_configuration_options->buffer, ue_pco, sizeof(ue_pco));
    } else if (sess->pdn_connectivity_param.epco) {
        pdn_connectivity_request->presencemask |= OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT;
        extended_protocol_configuration_options->length = sizeof(ue_pco);
        extended_protocol_configuration_options->buffer =
            ogs_calloc(sizeof(uint8_t), extended_protocol_configuration_options->length);
        ogs_assert(extended_protocol_configuration_options->buffer);
        memcpy(extended_protocol_configuration_options->buffer, ue_pco, sizeof(ue_pco));
    }

    if (integrity_protected)
        pkbuf = test_nas_eps_security_encode(test_ue, &message);
    else
        pkbuf = ogs_nas_eps_plain_encode(&message);
    ogs_assert(pkbuf);

    if (extended_protocol_configuration_options->buffer)
        ogs_free(extended_protocol_configuration_options->buffer);

    return pkbuf;
}

ogs_pkbuf_t *testesm_build_pdn_disconnect_request(test_sess_t *sess)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_pdn_disconnect_request_t *pdn_disconnect_request =
        &message.esm.pdn_disconnect_request;
    ogs_nas_linked_eps_bearer_identity_t *linked_eps_bearer_identity =
        &pdn_disconnect_request->linked_eps_bearer_identity;

    test_ue_t *test_ue = NULL;
    test_bearer_t *bearer = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    bearer = ogs_list_first(&sess->bearer_list);
    ogs_assert(bearer);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
        OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;

    if (!sess->pti) {
        ogs_error("PTI should be not NULL in PDU Disonnectivity Request");
        return NULL;
    }
    message.esm.h.procedure_transaction_identity = sess->pti;

    message.esm.h.message_type = OGS_NAS_EPS_PDN_DISCONNECT_REQUEST;

    linked_eps_bearer_identity->eps_bearer_identity = bearer->ebi;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_esm_information_response(test_sess_t *sess)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_esm_information_response_t *esm_information_response =
        &message.esm.esm_information_response;

    ogs_nas_access_point_name_t *access_point_name =
        &esm_information_response->access_point_name;
    ogs_nas_protocol_configuration_options_t *protocol_configuration_options =
        &esm_information_response->protocol_configuration_options;
    ogs_nas_extended_protocol_configuration_options_t *extended_protocol_configuration_options =
        &esm_information_response->extended_protocol_configuration_options;

#if 0
    uint8_t ue_pco[29] = {
        0x80, 0x80, 0x21, 0x10, 0x01, 0x01, 0x00, 0x10, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00,
        0x83, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x0d, 0x00 };
    uint8_t ue_pco[94] = {
        0x80, 0xc2, 0x23,
        0x23, 0x01, 0x01, 0x00, 0x23, 0x10, 0xec, 0xa3, 0x90, 0x00, 0x3e, 0xdb, 0xf9, 0x17, 0xbe, 0xcf,
        0xa8, 0x14, 0x8a, 0xcd, 0xde, 0x56, 0x55, 0x4d, 0x54, 0x53, 0x5f, 0x43, 0x48, 0x41, 0x50, 0x5f,
        0x53, 0x52, 0x56, 0x52, 0xc2, 0x23, 0x15, 0x02, 0x01, 0x00, 0x15, 0x10, 0xb6, 0xfa, 0xad, 0xc5,
        0x6a, 0x43, 0x6b, 0x2f, 0x0f, 0x9f, 0x82, 0x35, 0x6e, 0x07, 0xd9, 0xd9, 0x80, 0x21, 0x1c, 0x01,
        0x00, 0x00, 0x1c, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00, 0x82, 0x06, 0x00, 0x00, 0x00, 0x00, 0x83,
        0x06, 0x00, 0x00, 0x00, 0x00, 0x84, 0x06, 0x00, 0x00, 0x00, 0x00 };
    uint8_t ue_pco[35] = {
        0x80, 0x80, 0x21, 0x10, 0x01, 0x00, 0x00, 0x10, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00,
        0x83, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x02, 0x00, 0x00,
        0x0a, 0x00, 0x00, 0x10, 0x00 };
#endif
    uint8_t ue_pco[47] = {
        0x80, 0x80, 0x21, 0x0a, 0x01, 0x0a,
        0x00, 0x0a, 0x81, 0x06, 0x00, 0x00, 0x00, 0x00, 0x80, 0x21, 0x0a, 0x01, 0x0b, 0x00, 0x0a, 0x83,
        0x06, 0x00, 0x00, 0x00, 0x00, 0xc0, 0x23, 0x11, 0x01, 0x0c, 0x00, 0x11, 0x03, 0x72, 0x69, 0x6d,
        0x08, 0x70, 0x61, 0x73, 0x73, 0x77, 0x6f, 0x72, 0x64 };

    test_ue_t *test_ue = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;

    if (!sess->pti) {
        ogs_error("PTI should be not 0 in ESM Information Response");
        return NULL;
    }
    message.esm.h.procedure_transaction_identity = sess->pti;

    message.esm.h.message_type = OGS_NAS_EPS_ESM_INFORMATION_RESPONSE;

    esm_information_response->presencemask |= OGS_NAS_EPS_ESM_INFORMATION_RESPONSE_ACCESS_POINT_NAME_PRESENT;

    ogs_assert(sess->apn);
    ogs_cpystrn(access_point_name->apn, sess->apn,
            ogs_min(strlen(sess->apn), OGS_MAX_APN_LEN) + 1);
    access_point_name->length = strlen(sess->apn);

    if (sess->esm_information_param.pco) {
        esm_information_response->presencemask |= OGS_NAS_EPS_ESM_INFORMATION_RESPONSE_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT;
        protocol_configuration_options->length = sizeof(ue_pco);
        memcpy(protocol_configuration_options->buffer, ue_pco, sizeof(ue_pco));
    } else if (sess->esm_information_param.epco) {
        esm_information_response->presencemask |= OGS_NAS_EPS_ESM_INFORMATION_RESPONSE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT;
        extended_protocol_configuration_options->length = sizeof(ue_pco);
        extended_protocol_configuration_options->buffer =
            ogs_calloc(sizeof(uint8_t), extended_protocol_configuration_options->length);
        ogs_assert(extended_protocol_configuration_options->buffer);
        memcpy(extended_protocol_configuration_options->buffer, ue_pco, sizeof(ue_pco));
    }

    pkbuf = test_nas_eps_security_encode(test_ue, &message);
    ogs_assert(pkbuf);

    if (extended_protocol_configuration_options->buffer)
        ogs_free(extended_protocol_configuration_options->buffer);

    return pkbuf;
}

ogs_pkbuf_t *testesm_build_activate_default_eps_bearer_context_accept(
        test_bearer_t *bearer, bool integrity_protected_and_ciphered)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_activate_default_eps_bearer_context_accept_t
        *activate_default_eps_bearer_context_accept =
            &message.esm.activate_default_eps_bearer_context_accept;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    if (integrity_protected_and_ciphered) {
        message.h.security_header_type =
            OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
        message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;
    }

    message.esm.h.eps_bearer_identity = bearer->ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;
    message.esm.h.procedure_transaction_identity = sess->pti = 0;
    message.esm.h.message_type =
        OGS_NAS_EPS_ACTIVATE_DEFAULT_EPS_BEARER_CONTEXT_ACCEPT;

    if (integrity_protected_and_ciphered)
        return test_nas_eps_security_encode(test_ue, &message);
    else
        return ogs_nas_eps_plain_encode(&message);
}

ogs_pkbuf_t *testesm_build_activate_dedicated_eps_bearer_context_accept(
        test_bearer_t *bearer)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_activate_dedicated_eps_bearer_context_accept_t
        *activate_dedicated_eps_bearer_context_accept =
            &message.esm.activate_dedicated_eps_bearer_context_accept;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.eps_bearer_identity = bearer->ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;
    message.esm.h.procedure_transaction_identity = sess->pti = 0;
    message.esm.h.message_type =
        OGS_NAS_EPS_ACTIVATE_DEDICATED_EPS_BEARER_CONTEXT_ACCEPT;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_activate_dedicated_eps_bearer_context_reject(
        test_bearer_t *bearer, uint8_t esm_cause)
{
    ogs_nas_eps_message_t message;
    ogs_nas_eps_activate_dedicated_eps_bearer_context_reject_t
        *activate_dedicated_eps_bearer_context_reject =
            &message.esm.activate_dedicated_eps_bearer_context_reject;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.eps_bearer_identity = bearer->ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;
    message.esm.h.procedure_transaction_identity = sess->pti = 0;
    message.esm.h.message_type =
        OGS_NAS_EPS_ACTIVATE_DEDICATED_EPS_BEARER_CONTEXT_REJECT;

    activate_dedicated_eps_bearer_context_reject->esm_cause = esm_cause;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_modify_eps_bearer_context_accept(
        test_bearer_t *bearer)
{
    ogs_nas_eps_message_t message;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.eps_bearer_identity = bearer->ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;
    message.esm.h.procedure_transaction_identity = sess->pti = 0;
    message.esm.h.message_type = OGS_NAS_EPS_MODIFY_EPS_BEARER_CONTEXT_ACCEPT;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_deactivate_eps_bearer_context_accept(
        test_bearer_t *bearer)
{
    ogs_nas_eps_message_t message;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.eps_bearer_identity = bearer->ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;
    message.esm.h.procedure_transaction_identity = sess->pti = 0;
    message.esm.h.message_type =
        OGS_NAS_EPS_DEACTIVATE_EPS_BEARER_CONTEXT_ACCEPT;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_bearer_resource_allocation_request(
        test_bearer_t *bearer, uint8_t header_ebi)
{
    ogs_nas_eps_message_t message;

    ogs_nas_eps_bearer_resource_allocation_request_t
        *bearer_resource_allocation_request =
            &message.esm.bearer_resource_allocation_request;

    ogs_nas_linked_eps_bearer_identity_t *linked_eps_bearer_identity =
        &bearer_resource_allocation_request->linked_eps_bearer_identity;
    ogs_nas_traffic_flow_aggregate_description_t *traffic_flow_aggregate =
        &bearer_resource_allocation_request->traffic_flow_aggregate;
    ogs_nas_eps_quality_of_service_t *required_traffic_flow_qos =
        &bearer_resource_allocation_request->required_traffic_flow_qos;

    uint8_t tft[4] = { 0x21, 0x20, 0x01, 0x00 };

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    /* 0 in a valid request */
    message.esm.h.eps_bearer_identity = header_ebi;
    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;

    if (!sess->pti) {
        ogs_error("PTI should be not 0 in Bearer Resource Allocation Request");
        return NULL;
    }
    message.esm.h.procedure_transaction_identity = sess->pti;

    message.esm.h.message_type = OGS_NAS_EPS_BEARER_RESOURCE_ALLOCATION_REQUEST;

    linked_eps_bearer_identity->eps_bearer_identity = bearer->ebi;

    traffic_flow_aggregate->length = sizeof(tft);
    memcpy(traffic_flow_aggregate->buffer, tft, traffic_flow_aggregate->length);

    required_traffic_flow_qos->length = 5;
    required_traffic_flow_qos->qci = 1;

    return test_nas_eps_security_encode(test_ue, &message);
}

ogs_pkbuf_t *testesm_build_bearer_resource_modification_request(
    test_bearer_t *bearer, uint8_t tft_code, uint8_t qci, uint8_t esm_cause)
{
    int rv;
    ogs_nas_eps_message_t message;

    ogs_nas_eps_bearer_resource_modification_request_t *req =
            &message.esm.bearer_resource_modification_request;

    ogs_nas_linked_eps_bearer_identity_t
        *eps_bearer_identity_for_packet_filter =
            &req->eps_bearer_identity_for_packet_filter;
    ogs_nas_traffic_flow_aggregate_description_t *tad =
        &req->traffic_flow_aggregate;
    ogs_nas_eps_quality_of_service_t *qos = &req->required_traffic_flow_qos;

    ogs_gtp2_tft_t tft;
    ogs_tlv_octet_t octet;
    ogs_ipsubnet_t ipsubnet;

    test_ue_t *test_ue = NULL;
    test_sess_t *sess = NULL;
    ogs_pkbuf_t *pkbuf = NULL;

    ogs_assert(bearer);
    sess = bearer->sess;
    ogs_assert(sess);
    test_ue = sess->test_ue;
    ogs_assert(test_ue);

    memset(&message, 0, sizeof(message));

    message.h.security_header_type =
       OGS_NAS_SECURITY_HEADER_INTEGRITY_PROTECTED_AND_CIPHERED;
    message.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_EMM;

    message.esm.h.protocol_discriminator = OGS_NAS_PROTOCOL_DISCRIMINATOR_ESM;

    if (!sess->pti) {
        ogs_error("PTI should be not 0 "
                "in Bearer Resource Modification Request");
        return NULL;
    }
    message.esm.h.procedure_transaction_identity = sess->pti;

    message.esm.h.message_type =
        OGS_NAS_EPS_BEARER_RESOURCE_MODIFICATION_REQUEST;

    eps_bearer_identity_for_packet_filter->eps_bearer_identity = bearer->ebi;

    memset(&tft, 0, sizeof tft);
    tft.code = tft_code;
    if (tft.code == OGS_GTP2_TFT_CODE_REPLACE_PACKET_FILTERS_IN_EXISTING) {
        tft.num_of_packet_filter = 1;
        tft.pf[0].direction = 1;
        tft.pf[0].identifier = 0;
        tft.pf[0].precedence = 0x0f;
        tft.pf[0].content.length = 9;
        tft.pf[0].content.component[0].type =
            OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "201.20.2.5", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[0].content.component[0].ipv4.addr = ipsubnet.sub[0];
        tft.pf[0].content.component[0].ipv4.mask = ipsubnet.mask[0];
        tft.pf[0].content.num_of_component = 1;
    } else if (tft.code ==
            OGS_GTP2_TFT_CODE_ADD_PACKET_FILTERS_TO_EXISTING_TFT) {
        tft.num_of_packet_filter = 1;
        tft.pf[0].direction = 2;
        tft.pf[0].identifier = 4;
        tft.pf[0].precedence = 0x0f;

        rv = ogs_ipsubnet(&ipsubnet, "2001:db8:cafe::9", "120");
        ogs_assert(rv == OGS_OK);
#if 1
        tft.pf[0].content.length = 18;
        tft.pf[0].content.component[0].type =
            OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_PREFIX_LENGTH_TYPE;
        memcpy(tft.pf[0].content.component[0].ipv6.addr, ipsubnet.sub,
                sizeof(tft.pf[0].content.component[0].ipv6.addr));
        tft.pf[0].content.component[0].ipv6.prefixlen = 120;
#else
        tft.pf[0].content.length = 33;
        tft.pf[0].content.component[0].type =
            OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_TYPE;
        memcpy(tft.pf[0].content.component[0].ipv6_mask.addr, ipsubnet.sub,
                sizeof(tft.pf[0].content.component[0].ipv6_mask.addr));
        memcpy(tft.pf[0].content.component[0].ipv6_mask.mask, ipsubnet.mask,
                sizeof(tft.pf[0].content.component[0].ipv6_mask.mask));
#endif
        tft.pf[0].content.num_of_component = 1;

    } else if (tft.code == OGS_GTP2_TFT_CODE_CREATE_NEW_TFT) {
        tft.num_of_packet_filter = 4;

        tft.pf[0].direction = 1;
        tft.pf[0].identifier = 0;
        tft.pf[0].precedence = 0x01;
        tft.pf[0].content.length = 0x17;
        tft.pf[0].content.component[0].type =
            OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE;
        tft.pf[0].content.component[0].proto = 0x11; /* UDP */
        tft.pf[0].content.component[1].type =
            OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.20.166.84", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[0].content.component[1].ipv4.addr = ipsubnet.sub[0];
        tft.pf[0].content.component[1].ipv4.mask = ipsubnet.mask[0];
        tft.pf[0].content.component[2].type =
            OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.18.128.20", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[0].content.component[2].ipv4.addr = ipsubnet.sub[0];
        tft.pf[0].content.component[2].ipv4.mask = ipsubnet.mask[0];
        tft.pf[0].content.component[3].type =
            OGS_PACKET_FILTER_SINGLE_REMOTE_PORT_TYPE;
        tft.pf[0].content.component[3].port.low = 20001;
        tft.pf[0].content.num_of_component = 4;

        tft.pf[1].direction = 2;
        tft.pf[1].identifier = 1;
        tft.pf[1].precedence = 0x02;
        tft.pf[1].content.length = 0x17;
        tft.pf[1].content.component[0].type =
            OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE;
        tft.pf[1].content.component[0].proto = 0x11; /* UDP */
        tft.pf[1].content.component[1].type =
            OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.20.166.84", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[1].content.component[1].ipv4.addr = ipsubnet.sub[0];
        tft.pf[1].content.component[1].ipv4.mask = ipsubnet.mask[0];
        tft.pf[1].content.component[2].type =
            OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.18.128.20", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[1].content.component[2].ipv4.addr = ipsubnet.sub[0];
        tft.pf[1].content.component[2].ipv4.mask = ipsubnet.mask[0];
        tft.pf[1].content.component[3].type =
            OGS_PACKET_FILTER_SINGLE_LOCAL_PORT_TYPE;
        tft.pf[1].content.component[3].port.low = 20360;
        tft.pf[1].content.num_of_component = 4;

        tft.pf[2].direction = 1;
        tft.pf[2].identifier = 2;
        tft.pf[2].precedence = 0x03;
        tft.pf[2].content.length = 0x17;
        tft.pf[2].content.component[0].type =
            OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE;
        tft.pf[2].content.component[0].proto = 0x11; /* UDP */
        tft.pf[2].content.component[1].type =
            OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.20.166.84", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[2].content.component[1].ipv4.addr = ipsubnet.sub[0];
        tft.pf[2].content.component[1].ipv4.mask = ipsubnet.mask[0];
        tft.pf[2].content.component[2].type =
            OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.18.128.20", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[2].content.component[2].ipv4.addr = ipsubnet.sub[0];
        tft.pf[2].content.component[2].ipv4.mask = ipsubnet.mask[0];
        tft.pf[2].content.component[3].type =
            OGS_PACKET_FILTER_SINGLE_REMOTE_PORT_TYPE;
        tft.pf[2].content.component[3].port.low = 20002;
        tft.pf[2].content.num_of_component = 4;

        tft.pf[3].direction = 2;
        tft.pf[3].identifier = 3;
        tft.pf[3].precedence = 0x04;
        tft.pf[3].content.length = 0x17;
        tft.pf[3].content.component[0].type =
            OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE;
        tft.pf[3].content.component[0].proto = 0x11; /* UDP */
        tft.pf[3].content.component[1].type =
            OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.20.166.84", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[3].content.component[1].ipv4.addr = ipsubnet.sub[0];
        tft.pf[3].content.component[1].ipv4.mask = ipsubnet.mask[0];
        tft.pf[3].content.component[2].type =
            OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE;
        rv = ogs_ipsubnet(&ipsubnet, "172.18.128.20", NULL);
        ogs_assert(rv == OGS_OK);
        tft.pf[3].content.component[2].ipv4.addr = ipsubnet.sub[0];
        tft.pf[3].content.component[2].ipv4.mask = ipsubnet.mask[0];
        tft.pf[3].content.component[3].type =
            OGS_PACKET_FILTER_SINGLE_LOCAL_PORT_TYPE;
        tft.pf[3].content.component[3].port.low = 20361;
        tft.pf[3].content.num_of_component = 4;
    } else if (tft.code ==
            OGS_GTP2_TFT_CODE_DELETE_PACKET_FILTERS_FROM_EXISTING) {
        tft.num_of_packet_filter = 4;
        tft.pf[0].identifier = 0;
        tft.pf[1].identifier = 1;
        tft.pf[2].identifier = 2;
        tft.pf[3].identifier = 3;
    }
    tad->length = ogs_gtp2_build_tft(&octet,
            &tft, tad->buffer, OGS_GTP2_MAX_TRAFFIC_FLOW_TEMPLATE);

    if (qci) {
        req->presencemask |=
            OGS_NAS_EPS_BEARER_RESOURCE_MODIFICATION_REQUEST_REQUIRED_TRAFFIC_FLOW_QOS_PRESENT;
        qos->length = 5;
        qos->qci = qci;
        qos->ul_mbr = 44;
        qos->dl_mbr = 55;
        qos->ul_gbr = 22;
        qos->dl_gbr = 33;
    }

    if (esm_cause) {
        req->presencemask |=
            OGS_NAS_EPS_BEARER_RESOURCE_MODIFICATION_REQUEST_ESM_CAUSE_PRESENT;
        req->esm_cause = esm_cause;
    }

    return test_nas_eps_security_encode(test_ue, &message);
}
