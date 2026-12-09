/*
 * The MIT License
 *
 * Copyright (C) 2019-2026 by Sukchan Lee <acetcom@gmail.com>
 *
 * This file is part of Open5GS.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 * LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 * OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 * WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*******************************************************************************
 * This file had been created by nas-message.py script v0.2.0
 * Please do not modify this file but regenerate it via script.
 * Created on: 2026-12-09 16:29:57.108552 by acetcom
 * from r19.6.2/24501-j62-ch8-ch9.docx
 ******************************************************************************/

#include "ogs-nas-5gs.h"

/*
 * The same IE encoder can serve several fields in one message. Identify
 * the field here and propagate the first error before updating encoded.
 * The caller must discard the message if earlier fields were written.
 */
int ogs_nas_5gs_encode_registration_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_registration_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_registration_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_registration_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_deregistration_request_from_ue(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_deregistration_request_to_ue(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_service_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_service_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_service_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_configuration_update_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_authentication_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_authentication_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_authentication_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_authentication_failure(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_authentication_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_identity_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_identity_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_security_mode_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_security_mode_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_security_mode_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_5gmm_status(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_notification(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_notification_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_ul_nas_transport(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_dl_nas_transport(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_establishment_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_establishment_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_establishment_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_authentication_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_authentication_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_authentication_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_modification_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_modification_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_modification_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_modification_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_modification_command_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_release_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_release_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_release_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_pdu_session_release_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_5gsm_status(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message);
int ogs_nas_5gs_encode_registration_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_registration_request_t *registration_request = &message->gmm.registration_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode REGISTRATION_REQUEST");

    size = ogs_nas_5gs_encode_5gs_registration_type(pkbuf, &registration_request->registration_type);
    if (size < 0) {
        ogs_error("%s: cannot encode registration_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &registration_request->mobile_identity);
    if (size < 0) {
        ogs_error("%s: cannot encode mobile_identity [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_NON_CURRENT_NATIVE_NAS_KEY_SET_IDENTIFIER_PRESENT) {
        registration_request->non_current_native_nas_key_set_identifier.type = (OGS_NAS_5GS_REGISTRATION_REQUEST_NON_CURRENT_NATIVE_NAS_KEY_SET_IDENTIFIER_TYPE >> 4);

        size = ogs_nas_5gs_encode_key_set_identifier(pkbuf, &registration_request->non_current_native_nas_key_set_identifier);
        if (size < 0) {
            ogs_error("%s: cannot encode non_current_native_nas_key_set_identifier [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_5GMM_CAPABILITY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_5GMM_CAPABILITY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_capability type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gmm_capability(pkbuf, &registration_request->gmm_capability);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_capability [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_SECURITY_CAPABILITY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_SECURITY_CAPABILITY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_security_capability type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_security_capability(pkbuf, &registration_request->ue_security_capability);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_security_capability [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &registration_request->requested_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_LAST_VISITED_REGISTERED_TAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_LAST_VISITED_REGISTERED_TAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode last_visited_registered_tai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity(pkbuf, &registration_request->last_visited_registered_tai);
        if (size < 0) {
            ogs_error("%s: cannot encode last_visited_registered_tai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_S1_UE_NETWORK_CAPABILITY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_S1_UE_NETWORK_CAPABILITY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s1_ue_network_capability type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s1_ue_network_capability(pkbuf, &registration_request->s1_ue_network_capability);
        if (size < 0) {
            ogs_error("%s: cannot encode s1_ue_network_capability [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UPLINK_DATA_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UPLINK_DATA_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode uplink_data_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_uplink_data_status(pkbuf, &registration_request->uplink_data_status);
        if (size < 0) {
            ogs_error("%s: cannot encode uplink_data_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &registration_request->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_MICO_INDICATION_PRESENT) {
        registration_request->mico_indication.type = (OGS_NAS_5GS_REGISTRATION_REQUEST_MICO_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_mico_indication(pkbuf, &registration_request->mico_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode mico_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_status(pkbuf, &registration_request->ue_status);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_ADDITIONAL_GUTI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_ADDITIONAL_GUTI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_guti type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &registration_request->additional_guti);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_guti [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_ALLOWED_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_ALLOWED_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_allowed_pdu_session_status(pkbuf, &registration_request->allowed_pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_USAGE_SETTING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_USAGE_SETTING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_usage_setting type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_usage_setting(pkbuf, &registration_request->ue_usage_setting);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_usage_setting [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_drx_parameters(pkbuf, &registration_request->requested_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_EPS_NAS_MESSAGE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_EPS_NAS_MESSAGE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_nas_message_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eps_nas_message_container(pkbuf, &registration_request->eps_nas_message_container);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_nas_message_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_LADN_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_LADN_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ladn_indication(pkbuf, &registration_request->ladn_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_PAYLOAD_CONTAINER_TYPE_PRESENT) {
        registration_request->payload_container_type.type = (OGS_NAS_5GS_REGISTRATION_REQUEST_PAYLOAD_CONTAINER_TYPE_TYPE >> 4);

        size = ogs_nas_5gs_encode_payload_container_type(pkbuf, &registration_request->payload_container_type);
        if (size < 0) {
            ogs_error("%s: cannot encode payload_container_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_PAYLOAD_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_PAYLOAD_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode payload_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_payload_container(pkbuf, &registration_request->payload_container);
        if (size < 0) {
            ogs_error("%s: cannot encode payload_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_NETWORK_SLICING_INDICATION_PRESENT) {
        registration_request->network_slicing_indication.type = (OGS_NAS_5GS_REGISTRATION_REQUEST_NETWORK_SLICING_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_network_slicing_indication(pkbuf, &registration_request->network_slicing_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode network_slicing_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_5GS_UPDATE_TYPE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_5GS_UPDATE_TYPE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode update_type type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_update_type(pkbuf, &registration_request->update_type);
        if (size < 0) {
            ogs_error("%s: cannot encode update_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_MOBILE_STATION_CLASSMARK_2_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_MOBILE_STATION_CLASSMARK_2_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode mobile_station_classmark_2 type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_mobile_station_classmark_2(pkbuf, &registration_request->mobile_station_classmark_2);
        if (size < 0) {
            ogs_error("%s: cannot encode mobile_station_classmark_2 [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_SUPPORTED_CODECS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_SUPPORTED_CODECS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode supported_codecs type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_supported_codec_list(pkbuf, &registration_request->supported_codecs);
        if (size < 0) {
            ogs_error("%s: cannot encode supported_codecs [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_NAS_MESSAGE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_message_container(pkbuf, &registration_request->nas_message_container);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_EPS_BEARER_CONTEXT_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_EPS_BEARER_CONTEXT_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_bearer_context_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eps_bearer_context_status(pkbuf, &registration_request->eps_bearer_context_status);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_bearer_context_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_EXTENDED_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_EXTENDED_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_extended_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_drx_parameters(pkbuf, &registration_request->requested_extended_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_extended_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_T3324_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_T3324_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3324_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_request->t3324_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3324_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_RADIO_CAPABILITY_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_RADIO_CAPABILITY_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_radio_capability_id(pkbuf, &registration_request->ue_radio_capability_id);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_MAPPED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_MAPPED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mapped_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_mapped_nssai(pkbuf, &registration_request->requested_mapped_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mapped_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_ADDITIONAL_INFORMATION_REQUESTED_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_ADDITIONAL_INFORMATION_REQUESTED_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information_requested type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_additional_information_requested(pkbuf, &registration_request->additional_information_requested);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information_requested [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_WUS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_WUS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_wus_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_wus_assistance_information(pkbuf, &registration_request->requested_wus_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_wus_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_N5GC_INDICATION_PRESENT) {
        registration_request->n5gc_indication.type = (OGS_NAS_5GS_REGISTRATION_REQUEST_N5GC_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_n5gc_indication(pkbuf, &registration_request->n5gc_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode n5gc_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_NB_N1_MODE_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_NB_N1_MODE_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_nb_n1_mode_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nb_n1_mode_drx_parameters(pkbuf, &registration_request->requested_nb_n1_mode_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_nb_n1_mode_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_REQUEST_TYPE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_REQUEST_TYPE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_request_type type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_request_type(pkbuf, &registration_request->ue_request_type);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_request_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_PAGING_RESTRICTION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_PAGING_RESTRICTION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode paging_restriction type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_paging_restriction(pkbuf, &registration_request->paging_restriction);
        if (size < 0) {
            ogs_error("%s: cannot encode paging_restriction [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &registration_request->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_NID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_NID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nid type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nid(pkbuf, &registration_request->nid);
        if (size < 0) {
            ogs_error("%s: cannot encode nid [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UE_DETERMINED_PLMN_WITH_DISASTER_CONDITION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UE_DETERMINED_PLMN_WITH_DISASTER_CONDITION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_determined_plmn_with_disaster_condition type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_plmn_identity(pkbuf, &registration_request->ue_determined_plmn_with_disaster_condition);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_determined_plmn_with_disaster_condition [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_PEIPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_PEIPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_peips_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_peips_assistance_information(pkbuf, &registration_request->requested_peips_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_peips_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_T3512_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_T3512_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_t3512_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_request->requested_t3512_value);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_t3512_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_UNAVAILABILITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_UNAVAILABILITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_unavailability_information(pkbuf, &registration_request->unavailability_information);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_NON_3GPP_PATH_SWITCHING_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_NON_3GPP_PATH_SWITCHING_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_path_switching_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_non_3gpp_path_switching_information(pkbuf, &registration_request->non_3gpp_path_switching_information);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_path_switching_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_AUN3_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_AUN3_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_aun3_indication(pkbuf, &registration_request->aun3_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_request->presencemask & OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_LP_WUSPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REQUEST_REQUESTED_LP_WUSPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_lp_wusps_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_lp_wusps_assistance_information(pkbuf, &registration_request->requested_lp_wusps_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_lp_wusps_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_registration_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_registration_accept_t *registration_accept = &message->gmm.registration_accept;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode REGISTRATION_ACCEPT");

    size = ogs_nas_5gs_encode_5gs_registration_result(pkbuf, &registration_accept->registration_result);
    if (size < 0) {
        ogs_error("%s: cannot encode registration_result [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_5G_GUTI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_5G_GUTI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode guti type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &registration_accept->guti);
        if (size < 0) {
            ogs_error("%s: cannot encode guti [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EQUIVALENT_PLMNS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EQUIVALENT_PLMNS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode equivalent_plmns type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_plmn_list(pkbuf, &registration_accept->equivalent_plmns);
        if (size < 0) {
            ogs_error("%s: cannot encode equivalent_plmns [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_TAI_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_TAI_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode tai_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &registration_accept->tai_list);
        if (size < 0) {
            ogs_error("%s: cannot encode tai_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_ALLOWED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_ALLOWED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &registration_accept->allowed_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_rejected_nssai(pkbuf, &registration_accept->rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_CONFIGURED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_CONFIGURED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode configured_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &registration_accept->configured_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode configured_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_5GS_NETWORK_FEATURE_SUPPORT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_5GS_NETWORK_FEATURE_SUPPORT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode network_feature_support type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_network_feature_support(pkbuf, &registration_accept->network_feature_support);
        if (size < 0) {
            ogs_error("%s: cannot encode network_feature_support [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &registration_accept->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_reactivation_result(pkbuf, &registration_accept->pdu_session_reactivation_result);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result_error_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_reactivation_result_error_cause(pkbuf, &registration_accept->pdu_session_reactivation_result_error_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result_error_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_LADN_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_LADN_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ladn_information(pkbuf, &registration_accept->ladn_information);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_MICO_INDICATION_PRESENT) {
        registration_accept->mico_indication.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_MICO_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_mico_indication(pkbuf, &registration_accept->mico_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode mico_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NETWORK_SLICING_INDICATION_PRESENT) {
        registration_accept->network_slicing_indication.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_NETWORK_SLICING_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_network_slicing_indication(pkbuf, &registration_accept->network_slicing_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode network_slicing_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_SERVICE_AREA_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_SERVICE_AREA_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_area_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_area_list(pkbuf, &registration_accept->service_area_list);
        if (size < 0) {
            ogs_error("%s: cannot encode service_area_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_T3512_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_T3512_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3512_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_accept->t3512_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3512_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NON_3GPP_DE_REGISTRATION_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NON_3GPP_DE_REGISTRATION_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_de_registration_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &registration_accept->non_3gpp_de_registration_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_de_registration_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_T3502_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_T3502_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3502_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &registration_accept->t3502_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3502_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EMERGENCY_NUMBER_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EMERGENCY_NUMBER_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode emergency_number_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_emergency_number_list(pkbuf, &registration_accept->emergency_number_list);
        if (size < 0) {
            ogs_error("%s: cannot encode emergency_number_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_EMERGENCY_NUMBER_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_EMERGENCY_NUMBER_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_emergency_number_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_emergency_number_list(pkbuf, &registration_accept->extended_emergency_number_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_emergency_number_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_SOR_TRANSPARENT_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_SOR_TRANSPARENT_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode sor_transparent_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_sor_transparent_container(pkbuf, &registration_accept->sor_transparent_container);
        if (size < 0) {
            ogs_error("%s: cannot encode sor_transparent_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &registration_accept->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NSSAI_INCLUSION_MODE_PRESENT) {
        registration_accept->nssai_inclusion_mode.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_NSSAI_INCLUSION_MODE_TYPE >> 4);

        size = ogs_nas_5gs_encode_nssai_inclusion_mode(pkbuf, &registration_accept->nssai_inclusion_mode);
        if (size < 0) {
            ogs_error("%s: cannot encode nssai_inclusion_mode [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode operator_defined_access_category_definitions type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_operator_defined_access_category_definitions(pkbuf, &registration_accept->operator_defined_access_category_definitions);
        if (size < 0) {
            ogs_error("%s: cannot encode operator_defined_access_category_definitions [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_drx_parameters(pkbuf, &registration_accept->negotiated_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NON_3GPP_NW_POLICIES_PRESENT) {
        registration_accept->non_3gpp_nw_policies.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_NON_3GPP_NW_POLICIES_TYPE >> 4);

        size = ogs_nas_5gs_encode_non_3gpp_nw_provided_policies(pkbuf, &registration_accept->non_3gpp_nw_policies);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_nw_policies [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EPS_BEARER_CONTEXT_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EPS_BEARER_CONTEXT_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_bearer_context_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eps_bearer_context_status(pkbuf, &registration_accept->eps_bearer_context_status);
        if (size < 0) {
            ogs_error("%s: cannot encode eps_bearer_context_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_EXTENDED_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_EXTENDED_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_extended_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_drx_parameters(pkbuf, &registration_accept->negotiated_extended_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_extended_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_T3447_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_T3447_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3447_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_accept->t3447_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3447_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_T3448_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_T3448_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &registration_accept->t3448_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_T3324_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_T3324_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3324_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_accept->t3324_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3324_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_UE_RADIO_CAPABILITY_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_UE_RADIO_CAPABILITY_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_radio_capability_id(pkbuf, &registration_accept->ue_radio_capability_id);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_UE_RADIO_CAPABILITY_ID_DELETION_INDICATION_PRESENT) {
        registration_accept->ue_radio_capability_id_deletion_indication.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_UE_RADIO_CAPABILITY_ID_DELETION_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_ue_radio_capability_id_deletion_indication(pkbuf, &registration_accept->ue_radio_capability_id_deletion_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id_deletion_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_PENDING_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_PENDING_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pending_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &registration_accept->pending_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode pending_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_CIPHERING_KEY_DATA_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_CIPHERING_KEY_DATA_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ciphering_key_data type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ciphering_key_data(pkbuf, &registration_accept->ciphering_key_data);
        if (size < 0) {
            ogs_error("%s: cannot encode ciphering_key_data [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_cag_information_list(pkbuf, &registration_accept->cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_TRUNCATED_5G_S_TMSI_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_TRUNCATED_5G_S_TMSI_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode truncated_s_tmsi_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_truncated_5g_s_tmsi_configuration(pkbuf, &registration_accept->truncated_s_tmsi_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode truncated_s_tmsi_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_WUS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_WUS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_wus_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_wus_assistance_information(pkbuf, &registration_accept->negotiated_wus_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_wus_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_NB_N1_MODE_DRX_PARAMETERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_NB_N1_MODE_DRX_PARAMETERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_nb_n1_mode_drx_parameters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nb_n1_mode_drx_parameters(pkbuf, &registration_accept->negotiated_nb_n1_mode_drx_parameters);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_nb_n1_mode_drx_parameters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_rejected_nssai(pkbuf, &registration_accept->extended_rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &registration_accept->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_PEIPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_PEIPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_peips_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_peips_assistance_information(pkbuf, &registration_accept->negotiated_peips_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_peips_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_5GS_ADDITIONAL_REQUEST_RESULT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_5GS_ADDITIONAL_REQUEST_RESULT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_request_result type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_additional_request_result(pkbuf, &registration_accept->additional_request_result);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_request_result [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NSSRG_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NSSRG_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nssrg_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssrg_information(pkbuf, &registration_accept->nssrg_information);
        if (size < 0) {
            ogs_error("%s: cannot encode nssrg_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_DISASTER_ROAMING_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_DISASTER_ROAMING_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_roaming_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &registration_accept->disaster_roaming_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_roaming_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_DISASTER_RETURN_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_DISASTER_RETURN_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &registration_accept->disaster_return_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode list_of_plmns_to_be_used_in_disaster_condition type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_list_of_plmns_to_be_used_in_disaster_condition(pkbuf, &registration_accept->list_of_plmns_to_be_used_in_disaster_condition);
        if (size < 0) {
            ogs_error("%s: cannot encode list_of_plmns_to_be_used_in_disaster_condition [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &registration_accept->forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &registration_accept->forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EXTENDED_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_cag_information_list(pkbuf, &registration_accept->extended_cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NSAG_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NSAG_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nsag_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nsag_information(pkbuf, &registration_accept->nsag_information);
        if (size < 0) {
            ogs_error("%s: cannot encode nsag_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_EQUIVALENT_SNPNS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_EQUIVALENT_SNPNS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode equivalent_snpns type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_snpn_list(pkbuf, &registration_accept->equivalent_snpns);
        if (size < 0) {
            ogs_error("%s: cannot encode equivalent_snpns [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nid type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nid(pkbuf, &registration_accept->nid);
        if (size < 0) {
            ogs_error("%s: cannot encode nid [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_REGISTRATION_ACCEPT_TYPE_6_IE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_REGISTRATION_ACCEPT_TYPE_6_IE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode registration_accept_type_6_ie_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_type_6_ie_container(pkbuf, &registration_accept->registration_accept_type_6_ie_container);
        if (size < 0) {
            ogs_error("%s: cannot encode registration_accept_type_6_ie_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_RAN_TIMING_SYNCHRONIZATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_RAN_TIMING_SYNCHRONIZATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ran_timing_synchronization type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ran_timing_synchronization(pkbuf, &registration_accept->ran_timing_synchronization);
        if (size < 0) {
            ogs_error("%s: cannot encode ran_timing_synchronization [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_ALTERNATIVE_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_ALTERNATIVE_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_alternative_nssai(pkbuf, &registration_accept->alternative_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_DISCONTINUOUS_COVERAGE_MAXIMUM_TIME_OFFSET_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_DISCONTINUOUS_COVERAGE_MAXIMUM_TIME_OFFSET_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode discontinuous_coverage_maximum_time_offset type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_accept->discontinuous_coverage_maximum_time_offset);
        if (size < 0) {
            ogs_error("%s: cannot encode discontinuous_coverage_maximum_time_offset [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_S_NSSAI_TIME_VALIDITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_S_NSSAI_TIME_VALIDITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_time_validity_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai_time_validity_information(pkbuf, &registration_accept->s_nssai_time_validity_information);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_time_validity_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_UNAVAILABILITY_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_UNAVAILABILITY_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_unavailability_configuration(pkbuf, &registration_accept->unavailability_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_FEATURE_AUTHORIZATION_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_FEATURE_AUTHORIZATION_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode feature_authorization_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_feature_authorization_indication(pkbuf, &registration_accept->feature_authorization_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode feature_authorization_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_ON_DEMAND_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_ON_DEMAND_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode on_demand_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_on_demand_nssai(pkbuf, &registration_accept->on_demand_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode on_demand_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_access_technology_utilization_control(pkbuf, &registration_accept->access_technology_utilization_control);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_LP_WUSPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_ACCEPT_NEGOTIATED_LP_WUSPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_lp_wusps_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_lp_wusps_assistance_information(pkbuf, &registration_accept->negotiated_lp_wusps_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode negotiated_lp_wusps_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_accept->presencemask & OGS_NAS_5GS_REGISTRATION_ACCEPT_LP_WUS_STATUS_PRESENT) {
        registration_accept->lp_wus_status.type = (OGS_NAS_5GS_REGISTRATION_ACCEPT_LP_WUS_STATUS_TYPE >> 4);

        size = ogs_nas_5gs_encode_lp_wus_status(pkbuf, &registration_accept->lp_wus_status);
        if (size < 0) {
            ogs_error("%s: cannot encode lp_wus_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_registration_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_registration_complete_t *registration_complete = &message->gmm.registration_complete;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode REGISTRATION_COMPLETE");

    if (registration_complete->presencemask & OGS_NAS_5GS_REGISTRATION_COMPLETE_SOR_TRANSPARENT_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_COMPLETE_SOR_TRANSPARENT_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode sor_transparent_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_sor_transparent_container(pkbuf, &registration_complete->sor_transparent_container);
        if (size < 0) {
            ogs_error("%s: cannot encode sor_transparent_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_registration_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_registration_reject_t *registration_reject = &message->gmm.registration_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode REGISTRATION_REJECT");

    size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &registration_reject->gmm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_T3346_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_T3346_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &registration_reject->t3346_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_T3502_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_T3502_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3502_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &registration_reject->t3502_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3502_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &registration_reject->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_rejected_nssai(pkbuf, &registration_reject->rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_cag_information_list(pkbuf, &registration_reject->cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_rejected_nssai(pkbuf, &registration_reject->extended_rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_DISASTER_RETURN_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_DISASTER_RETURN_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &registration_reject->disaster_return_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_cag_information_list(pkbuf, &registration_reject->extended_cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_LOWER_BOUND_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_LOWER_BOUND_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &registration_reject->lower_bound_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &registration_reject->forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &registration_reject->forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_N3IWF_IDENTIFIER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_N3IWF_IDENTIFIER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode n3iwf_identifier type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_n3iwf_identifier(pkbuf, &registration_reject->n3iwf_identifier);
        if (size < 0) {
            ogs_error("%s: cannot encode n3iwf_identifier [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_TNAN_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_TNAN_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode tnan_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_tnan_information(pkbuf, &registration_reject->tnan_information);
        if (size < 0) {
            ogs_error("%s: cannot encode tnan_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_5GMM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_EXTENDED_5GMM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_gmm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_5gmm_cause(pkbuf, &registration_reject->extended_gmm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_gmm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (registration_reject->presencemask & OGS_NAS_5GS_REGISTRATION_REJECT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_REGISTRATION_REJECT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_access_technology_utilization_control(pkbuf, &registration_reject->access_technology_utilization_control);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_deregistration_request_from_ue(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_deregistration_request_from_ue_t *deregistration_request_from_ue = &message->gmm.deregistration_request_from_ue;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode DEREGISTRATION_REQUEST_FROM_UE");

    size = ogs_nas_5gs_encode_de_registration_type(pkbuf, &deregistration_request_from_ue->de_registration_type);
    if (size < 0) {
        ogs_error("%s: cannot encode de_registration_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &deregistration_request_from_ue->mobile_identity);
    if (size < 0) {
        ogs_error("%s: cannot encode mobile_identity [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (deregistration_request_from_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE_UNAVAILABILITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE_UNAVAILABILITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_unavailability_information(pkbuf, &deregistration_request_from_ue->unavailability_information);
        if (size < 0) {
            ogs_error("%s: cannot encode unavailability_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_from_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE_NAS_MESSAGE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE_NAS_MESSAGE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_message_container(pkbuf, &deregistration_request_from_ue->nas_message_container);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_deregistration_request_to_ue(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_deregistration_request_to_ue_t *deregistration_request_to_ue = &message->gmm.deregistration_request_to_ue;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode DEREGISTRATION_REQUEST_TO_UE");

    size = ogs_nas_5gs_encode_de_registration_type(pkbuf, &deregistration_request_to_ue->de_registration_type);
    if (size < 0) {
        ogs_error("%s: cannot encode de_registration_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_5GMM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_5GMM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &deregistration_request_to_ue->gmm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_T3346_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_T3346_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &deregistration_request_to_ue->t3346_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_rejected_nssai(pkbuf, &deregistration_request_to_ue->rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_cag_information_list(pkbuf, &deregistration_request_to_ue->cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_EXTENDED_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_EXTENDED_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_rejected_nssai(pkbuf, &deregistration_request_to_ue->extended_rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_DISASTER_RETURN_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_DISASTER_RETURN_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &deregistration_request_to_ue->disaster_return_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_EXTENDED_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_EXTENDED_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_cag_information_list(pkbuf, &deregistration_request_to_ue->extended_cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_LOWER_BOUND_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_LOWER_BOUND_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &deregistration_request_to_ue->lower_bound_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &deregistration_request_to_ue->forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &deregistration_request_to_ue->forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (deregistration_request_to_ue->presencemask & OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_access_technology_utilization_control(pkbuf, &deregistration_request_to_ue->access_technology_utilization_control);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_service_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_service_request_t *service_request = &message->gmm.service_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SERVICE_REQUEST");

    size = ogs_nas_5gs_encode_key_set_identifier(pkbuf, &service_request->ngksi);
    if (size < 0) {
        ogs_error("%s: cannot encode ngksi [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &service_request->s_tmsi);
    if (size < 0) {
        ogs_error("%s: cannot encode s_tmsi [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_UPLINK_DATA_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_UPLINK_DATA_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode uplink_data_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_uplink_data_status(pkbuf, &service_request->uplink_data_status);
        if (size < 0) {
            ogs_error("%s: cannot encode uplink_data_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &service_request->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_ALLOWED_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_ALLOWED_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_allowed_pdu_session_status(pkbuf, &service_request->allowed_pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_NAS_MESSAGE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_NAS_MESSAGE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_message_container(pkbuf, &service_request->nas_message_container);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_UE_REQUEST_TYPE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_UE_REQUEST_TYPE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_request_type type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_request_type(pkbuf, &service_request->ue_request_type);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_request_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_request->presencemask & OGS_NAS_5GS_SERVICE_REQUEST_PAGING_RESTRICTION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REQUEST_PAGING_RESTRICTION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode paging_restriction type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_paging_restriction(pkbuf, &service_request->paging_restriction);
        if (size < 0) {
            ogs_error("%s: cannot encode paging_restriction [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_service_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_service_reject_t *service_reject = &message->gmm.service_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SERVICE_REJECT");

    size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &service_reject->gmm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &service_reject->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_T3346_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_T3346_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &service_reject->t3346_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3346_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &service_reject->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_T3448_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_T3448_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &service_reject->t3448_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_cag_information_list(pkbuf, &service_reject->cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_DISASTER_RETURN_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_DISASTER_RETURN_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &service_reject->disaster_return_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_EXTENDED_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_EXTENDED_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_cag_information_list(pkbuf, &service_reject->extended_cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_LOWER_BOUND_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_LOWER_BOUND_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &service_reject->lower_bound_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &service_reject->forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &service_reject->forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_reject->presencemask & OGS_NAS_5GS_SERVICE_REJECT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_REJECT_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_access_technology_utilization_control(pkbuf, &service_reject->access_technology_utilization_control);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_service_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_service_accept_t *service_accept = &message->gmm.service_accept;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SERVICE_ACCEPT");

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &service_accept->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_reactivation_result(pkbuf, &service_accept->pdu_session_reactivation_result);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result_error_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_reactivation_result_error_cause(pkbuf, &service_accept->pdu_session_reactivation_result_error_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_reactivation_result_error_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &service_accept->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_T3448_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_T3448_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_2(pkbuf, &service_accept->t3448_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3448_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_5GS_ADDITIONAL_REQUEST_RESULT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_5GS_ADDITIONAL_REQUEST_RESULT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_request_result type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_additional_request_result(pkbuf, &service_accept->additional_request_result);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_request_result [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FOR_ROAMING_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &service_accept->forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_for_roaming [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (service_accept->presencemask & OGS_NAS_5GS_SERVICE_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SERVICE_ACCEPT_FORBIDDEN_TAI_FOR_THE_LIST_OF_5GS_FORBIDDEN_TRACKING_AREAS_FORREGIONAL_PROVISION_OF_SERVICE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &service_accept->forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service);
        if (size < 0) {
            ogs_error("%s: cannot encode forbidden_tai_for_the_list_of_forbidden_tracking_areas_forregional_provision_of_service [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_configuration_update_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_configuration_update_command_t *configuration_update_command = &message->gmm.configuration_update_command;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode CONFIGURATION_UPDATE_COMMAND");

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CONFIGURATION_UPDATE_INDICATION_PRESENT) {
        configuration_update_command->configuration_update_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CONFIGURATION_UPDATE_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_configuration_update_indication(pkbuf, &configuration_update_command->configuration_update_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode configuration_update_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_5G_GUTI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_5G_GUTI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode guti type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &configuration_update_command->guti);
        if (size < 0) {
            ogs_error("%s: cannot encode guti [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_TAI_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_TAI_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode tai_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_tracking_area_identity_list(pkbuf, &configuration_update_command->tai_list);
        if (size < 0) {
            ogs_error("%s: cannot encode tai_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ALLOWED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ALLOWED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &configuration_update_command->allowed_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SERVICE_AREA_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SERVICE_AREA_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_area_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_area_list(pkbuf, &configuration_update_command->service_area_list);
        if (size < 0) {
            ogs_error("%s: cannot encode service_area_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_FULL_NAME_FOR_NETWORK_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_FULL_NAME_FOR_NETWORK_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode full_name_for_network type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_network_name(pkbuf, &configuration_update_command->full_name_for_network);
        if (size < 0) {
            ogs_error("%s: cannot encode full_name_for_network [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SHORT_NAME_FOR_NETWORK_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SHORT_NAME_FOR_NETWORK_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode short_name_for_network type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_network_name(pkbuf, &configuration_update_command->short_name_for_network);
        if (size < 0) {
            ogs_error("%s: cannot encode short_name_for_network [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LOCAL_TIME_ZONE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LOCAL_TIME_ZONE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode local_time_zone type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_time_zone(pkbuf, &configuration_update_command->local_time_zone);
        if (size < 0) {
            ogs_error("%s: cannot encode local_time_zone [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UNIVERSAL_TIME_AND_LOCAL_TIME_ZONE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UNIVERSAL_TIME_AND_LOCAL_TIME_ZONE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode universal_time_and_local_time_zone type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_time_zone_and_time(pkbuf, &configuration_update_command->universal_time_and_local_time_zone);
        if (size < 0) {
            ogs_error("%s: cannot encode universal_time_and_local_time_zone [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NETWORK_DAYLIGHT_SAVING_TIME_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NETWORK_DAYLIGHT_SAVING_TIME_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode network_daylight_saving_time type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_daylight_saving_time(pkbuf, &configuration_update_command->network_daylight_saving_time);
        if (size < 0) {
            ogs_error("%s: cannot encode network_daylight_saving_time [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LADN_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LADN_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ladn_information(pkbuf, &configuration_update_command->ladn_information);
        if (size < 0) {
            ogs_error("%s: cannot encode ladn_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_MICO_INDICATION_PRESENT) {
        configuration_update_command->mico_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_MICO_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_mico_indication(pkbuf, &configuration_update_command->mico_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode mico_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NETWORK_SLICING_INDICATION_PRESENT) {
        configuration_update_command->network_slicing_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NETWORK_SLICING_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_network_slicing_indication(pkbuf, &configuration_update_command->network_slicing_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode network_slicing_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CONFIGURED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CONFIGURED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode configured_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssai(pkbuf, &configuration_update_command->configured_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode configured_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_rejected_nssai(pkbuf, &configuration_update_command->rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode operator_defined_access_category_definitions type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_operator_defined_access_category_definitions(pkbuf, &configuration_update_command->operator_defined_access_category_definitions);
        if (size < 0) {
            ogs_error("%s: cannot encode operator_defined_access_category_definitions [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SMS_INDICATION_PRESENT) {
        configuration_update_command->sms_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SMS_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_sms_indication(pkbuf, &configuration_update_command->sms_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode sms_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_T3447_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_T3447_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode t3447_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &configuration_update_command->t3447_value);
        if (size < 0) {
            ogs_error("%s: cannot encode t3447_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_cag_information_list(pkbuf, &configuration_update_command->cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UE_RADIO_CAPABILITY_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UE_RADIO_CAPABILITY_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_radio_capability_id(pkbuf, &configuration_update_command->ue_radio_capability_id);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UE_RADIO_CAPABILITY_ID_DELETION_INDICATION_PRESENT) {
        configuration_update_command->ue_radio_capability_id_deletion_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UE_RADIO_CAPABILITY_ID_DELETION_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_ue_radio_capability_id_deletion_indication(pkbuf, &configuration_update_command->ue_radio_capability_id_deletion_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_radio_capability_id_deletion_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_5GS_REGISTRATION_RESULT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_5GS_REGISTRATION_RESULT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode registration_result type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_registration_result(pkbuf, &configuration_update_command->registration_result);
        if (size < 0) {
            ogs_error("%s: cannot encode registration_result [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_TRUNCATED_5G_S_TMSI_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_TRUNCATED_5G_S_TMSI_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode truncated_s_tmsi_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_truncated_5g_s_tmsi_configuration(pkbuf, &configuration_update_command->truncated_s_tmsi_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode truncated_s_tmsi_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ADDITIONAL_CONFIGURATION_INDICATION_PRESENT) {
        configuration_update_command->additional_configuration_indication.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ADDITIONAL_CONFIGURATION_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_additional_configuration_indication(pkbuf, &configuration_update_command->additional_configuration_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_configuration_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_rejected_nssai(pkbuf, &configuration_update_command->extended_rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &configuration_update_command->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NSSRG_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NSSRG_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nssrg_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nssrg_information(pkbuf, &configuration_update_command->nssrg_information);
        if (size < 0) {
            ogs_error("%s: cannot encode nssrg_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISASTER_ROAMING_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISASTER_ROAMING_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_roaming_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &configuration_update_command->disaster_roaming_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_roaming_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISASTER_RETURN_WAIT_RANGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISASTER_RETURN_WAIT_RANGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_registration_wait_range(pkbuf, &configuration_update_command->disaster_return_wait_range);
        if (size < 0) {
            ogs_error("%s: cannot encode disaster_return_wait_range [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode list_of_plmns_to_be_used_in_disaster_condition type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_list_of_plmns_to_be_used_in_disaster_condition(pkbuf, &configuration_update_command->list_of_plmns_to_be_used_in_disaster_condition);
        if (size < 0) {
            ogs_error("%s: cannot encode list_of_plmns_to_be_used_in_disaster_condition [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_CAG_INFORMATION_LIST_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_CAG_INFORMATION_LIST_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_cag_information_list(pkbuf, &configuration_update_command->extended_cag_information_list);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_cag_information_list [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UPDATED_PEIPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UPDATED_PEIPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode updated_peips_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_peips_assistance_information(pkbuf, &configuration_update_command->updated_peips_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode updated_peips_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NSAG_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_NSAG_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nsag_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_nsag_information(pkbuf, &configuration_update_command->nsag_information);
        if (size < 0) {
            ogs_error("%s: cannot encode nsag_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PRIORITY_INDICATOR_PRESENT) {
        configuration_update_command->priority_indicator.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PRIORITY_INDICATOR_TYPE >> 4);

        size = ogs_nas_5gs_encode_priority_indicator(pkbuf, &configuration_update_command->priority_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode priority_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_RAN_TIMING_SYNCHRONIZATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_RAN_TIMING_SYNCHRONIZATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ran_timing_synchronization type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ran_timing_synchronization(pkbuf, &configuration_update_command->ran_timing_synchronization);
        if (size < 0) {
            ogs_error("%s: cannot encode ran_timing_synchronization [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_LADN_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_EXTENDED_LADN_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_ladn_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_ladn_information(pkbuf, &configuration_update_command->extended_ladn_information);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_ladn_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ALTERNATIVE_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ALTERNATIVE_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_alternative_nssai(pkbuf, &configuration_update_command->alternative_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_S_NSSAI_LOCATION_VALIDITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_S_NSSAI_LOCATION_VALIDITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_location_validity_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai_location_validity_information(pkbuf, &configuration_update_command->s_nssai_location_validity_information);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_location_validity_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_S_NSSAI_TIME_VALIDITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_S_NSSAI_TIME_VALIDITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_time_validity_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai_time_validity_information(pkbuf, &configuration_update_command->s_nssai_time_validity_information);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai_time_validity_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISCONTINUOUS_COVERAGE_MAXIMUM_TIME_OFFSET_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_DISCONTINUOUS_COVERAGE_MAXIMUM_TIME_OFFSET_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode discontinuous_coverage_maximum_time_offset type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &configuration_update_command->discontinuous_coverage_maximum_time_offset);
        if (size < 0) {
            ogs_error("%s: cannot encode discontinuous_coverage_maximum_time_offset [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PARTIALLY_ALLOWED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PARTIALLY_ALLOWED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode partially_allowed_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_partial_nssai(pkbuf, &configuration_update_command->partially_allowed_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode partially_allowed_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PARTIALLY_REJECTED_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_PARTIALLY_REJECTED_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode partially_rejected_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_partial_nssai(pkbuf, &configuration_update_command->partially_rejected_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode partially_rejected_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_FEATURE_AUTHORIZATION_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_FEATURE_AUTHORIZATION_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode feature_authorization_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_feature_authorization_indication(pkbuf, &configuration_update_command->feature_authorization_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode feature_authorization_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ON_DEMAND_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ON_DEMAND_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode on_demand_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_on_demand_nssai(pkbuf, &configuration_update_command->on_demand_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode on_demand_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_ACCESS_TECHNOLOGY_UTILIZATION_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_access_technology_utilization_control(pkbuf, &configuration_update_command->access_technology_utilization_control);
        if (size < 0) {
            ogs_error("%s: cannot encode access_technology_utilization_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UPDATED_LP_WUSPS_ASSISTANCE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_UPDATED_LP_WUSPS_ASSISTANCE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode updated_lp_wusps_assistance_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_lp_wusps_assistance_information(pkbuf, &configuration_update_command->updated_lp_wusps_assistance_information);
        if (size < 0) {
            ogs_error("%s: cannot encode updated_lp_wusps_assistance_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (configuration_update_command->presencemask & OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LP_WUS_STATUS_PRESENT) {
        configuration_update_command->lp_wus_status.type = (OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND_LP_WUS_STATUS_TYPE >> 4);

        size = ogs_nas_5gs_encode_lp_wus_status(pkbuf, &configuration_update_command->lp_wus_status);
        if (size < 0) {
            ogs_error("%s: cannot encode lp_wus_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_authentication_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_authentication_request_t *authentication_request = &message->gmm.authentication_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode AUTHENTICATION_REQUEST");

    size = ogs_nas_5gs_encode_key_set_identifier(pkbuf, &authentication_request->ngksi);
    if (size < 0) {
        ogs_error("%s: cannot encode ngksi [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_abba(pkbuf, &authentication_request->abba);
    if (size < 0) {
        ogs_error("%s: cannot encode abba [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (authentication_request->presencemask & OGS_NAS_5GS_AUTHENTICATION_REQUEST_AUTHENTICATION_PARAMETER_RAND_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_REQUEST_AUTHENTICATION_PARAMETER_RAND_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_parameter_rand type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_authentication_parameter_rand(pkbuf, &authentication_request->authentication_parameter_rand);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_parameter_rand [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (authentication_request->presencemask & OGS_NAS_5GS_AUTHENTICATION_REQUEST_AUTHENTICATION_PARAMETER_AUTN_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_REQUEST_AUTHENTICATION_PARAMETER_AUTN_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_parameter_autn type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_authentication_parameter_autn(pkbuf, &authentication_request->authentication_parameter_autn);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_parameter_autn [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (authentication_request->presencemask & OGS_NAS_5GS_AUTHENTICATION_REQUEST_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_REQUEST_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &authentication_request->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_authentication_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_authentication_response_t *authentication_response = &message->gmm.authentication_response;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode AUTHENTICATION_RESPONSE");

    if (authentication_response->presencemask & OGS_NAS_5GS_AUTHENTICATION_RESPONSE_AUTHENTICATION_RESPONSE_PARAMETER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_RESPONSE_AUTHENTICATION_RESPONSE_PARAMETER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_response_parameter type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_authentication_response_parameter(pkbuf, &authentication_response->authentication_response_parameter);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_response_parameter [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (authentication_response->presencemask & OGS_NAS_5GS_AUTHENTICATION_RESPONSE_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_RESPONSE_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &authentication_response->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_authentication_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_authentication_reject_t *authentication_reject = &message->gmm.authentication_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode AUTHENTICATION_REJECT");

    if (authentication_reject->presencemask & OGS_NAS_5GS_AUTHENTICATION_REJECT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_REJECT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &authentication_reject->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_authentication_failure(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_authentication_failure_t *authentication_failure = &message->gmm.authentication_failure;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode AUTHENTICATION_FAILURE");

    size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &authentication_failure->gmm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (authentication_failure->presencemask & OGS_NAS_5GS_AUTHENTICATION_FAILURE_AUTHENTICATION_FAILURE_PARAMETER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_FAILURE_AUTHENTICATION_FAILURE_PARAMETER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_failure_parameter type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_authentication_failure_parameter(pkbuf, &authentication_failure->authentication_failure_parameter);
        if (size < 0) {
            ogs_error("%s: cannot encode authentication_failure_parameter [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_authentication_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_authentication_result_t *authentication_result = &message->gmm.authentication_result;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode AUTHENTICATION_RESULT");

    size = ogs_nas_5gs_encode_key_set_identifier(pkbuf, &authentication_result->ngksi);
    if (size < 0) {
        ogs_error("%s: cannot encode ngksi [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_eap_message(pkbuf, &authentication_result->eap_message);
    if (size < 0) {
        ogs_error("%s: cannot encode eap_message [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (authentication_result->presencemask & OGS_NAS_5GS_AUTHENTICATION_RESULT_ABBA_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_RESULT_ABBA_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode abba type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_abba(pkbuf, &authentication_result->abba);
        if (size < 0) {
            ogs_error("%s: cannot encode abba [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (authentication_result->presencemask & OGS_NAS_5GS_AUTHENTICATION_RESULT_AUN3_DEVICE_SECURITY_KEY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_AUTHENTICATION_RESULT_AUN3_DEVICE_SECURITY_KEY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_device_security_key type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_aun3_device_security_key(pkbuf, &authentication_result->aun3_device_security_key);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_device_security_key [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_identity_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_identity_request_t *identity_request = &message->gmm.identity_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode IDENTITY_REQUEST");

    size = ogs_nas_5gs_encode_5gs_identity_type(pkbuf, &identity_request->identity_type);
    if (size < 0) {
        ogs_error("%s: cannot encode identity_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

int ogs_nas_5gs_encode_identity_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_identity_response_t *identity_response = &message->gmm.identity_response;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode IDENTITY_RESPONSE");

    size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &identity_response->mobile_identity);
    if (size < 0) {
        ogs_error("%s: cannot encode mobile_identity [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

int ogs_nas_5gs_encode_security_mode_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_security_mode_command_t *security_mode_command = &message->gmm.security_mode_command;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SECURITY_MODE_COMMAND");

    size = ogs_nas_5gs_encode_security_algorithms(pkbuf, &security_mode_command->selected_nas_security_algorithms);
    if (size < 0) {
        ogs_error("%s: cannot encode selected_nas_security_algorithms [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_key_set_identifier(pkbuf, &security_mode_command->ngksi);
    if (size < 0) {
        ogs_error("%s: cannot encode ngksi [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_ue_security_capability(pkbuf, &security_mode_command->replayed_ue_security_capabilities);
    if (size < 0) {
        ogs_error("%s: cannot encode replayed_ue_security_capabilities [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_IMEISV_REQUEST_PRESENT) {
        security_mode_command->imeisv_request.type = (OGS_NAS_5GS_SECURITY_MODE_COMMAND_IMEISV_REQUEST_TYPE >> 4);

        size = ogs_nas_5gs_encode_imeisv_request(pkbuf, &security_mode_command->imeisv_request);
        if (size < 0) {
            ogs_error("%s: cannot encode imeisv_request [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_SELECTED_EPS_NAS_SECURITY_ALGORITHMS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_SELECTED_EPS_NAS_SECURITY_ALGORITHMS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode selected_eps_nas_security_algorithms type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eps_nas_security_algorithms(pkbuf, &security_mode_command->selected_eps_nas_security_algorithms);
        if (size < 0) {
            ogs_error("%s: cannot encode selected_eps_nas_security_algorithms [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_ADDITIONAL_5G_SECURITY_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_ADDITIONAL_5G_SECURITY_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_security_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_additional_5g_security_information(pkbuf, &security_mode_command->additional_security_information);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_security_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &security_mode_command->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_ABBA_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_ABBA_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode abba type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_abba(pkbuf, &security_mode_command->abba);
        if (size < 0) {
            ogs_error("%s: cannot encode abba [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_REPLAYED_S1_UE_SECURITY_CAPABILITIES_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_REPLAYED_S1_UE_SECURITY_CAPABILITIES_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode replayed_s1_ue_security_capabilities type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s1_ue_security_capability(pkbuf, &security_mode_command->replayed_s1_ue_security_capabilities);
        if (size < 0) {
            ogs_error("%s: cannot encode replayed_s1_ue_security_capabilities [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_command->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMMAND_AUN3_DEVICE_SECURITY_KEY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMMAND_AUN3_DEVICE_SECURITY_KEY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_device_security_key type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_aun3_device_security_key(pkbuf, &security_mode_command->aun3_device_security_key);
        if (size < 0) {
            ogs_error("%s: cannot encode aun3_device_security_key [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_security_mode_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_security_mode_complete_t *security_mode_complete = &message->gmm.security_mode_complete;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SECURITY_MODE_COMPLETE");

    if (security_mode_complete->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMPLETE_IMEISV_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMPLETE_IMEISV_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode imeisv type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &security_mode_complete->imeisv);
        if (size < 0) {
            ogs_error("%s: cannot encode imeisv [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_complete->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NAS_MESSAGE_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NAS_MESSAGE_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_message_container(pkbuf, &security_mode_complete->nas_message_container);
        if (size < 0) {
            ogs_error("%s: cannot encode nas_message_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (security_mode_complete->presencemask & OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NON_IMEISV_PEI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_SECURITY_MODE_COMPLETE_NON_IMEISV_PEI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_imeisv_pei type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gs_mobile_identity(pkbuf, &security_mode_complete->non_imeisv_pei);
        if (size < 0) {
            ogs_error("%s: cannot encode non_imeisv_pei [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_security_mode_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_security_mode_reject_t *security_mode_reject = &message->gmm.security_mode_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode SECURITY_MODE_REJECT");

    size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &security_mode_reject->gmm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

int ogs_nas_5gs_encode_5gmm_status(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_5gmm_status_t *gmm_status = &message->gmm.gmm_status;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode 5GMM_STATUS");

    size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &gmm_status->gmm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

int ogs_nas_5gs_encode_notification(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_notification_t *notification = &message->gmm.notification;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode NOTIFICATION");

    size = ogs_nas_5gs_encode_access_type(pkbuf, &notification->access_type);
    if (size < 0) {
        ogs_error("%s: cannot encode access_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

int ogs_nas_5gs_encode_notification_response(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_notification_response_t *notification_response = &message->gmm.notification_response;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode NOTIFICATION_RESPONSE");

    if (notification_response->presencemask & OGS_NAS_5GS_NOTIFICATION_RESPONSE_PDU_SESSION_STATUS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_NOTIFICATION_RESPONSE_PDU_SESSION_STATUS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_status(pkbuf, &notification_response->pdu_session_status);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_status [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_ul_nas_transport(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_ul_nas_transport_t *ul_nas_transport = &message->gmm.ul_nas_transport;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode UL_NAS_TRANSPORT");

    size = ogs_nas_5gs_encode_payload_container_type(pkbuf, &ul_nas_transport->payload_container_type);
    if (size < 0) {
        ogs_error("%s: cannot encode payload_container_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_payload_container(pkbuf, &ul_nas_transport->payload_container);
    if (size < 0) {
        ogs_error("%s: cannot encode payload_container [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_PDU_SESSION_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_PDU_SESSION_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_identity_2(pkbuf, &ul_nas_transport->pdu_session_id);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_OLD_PDU_SESSION_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_OLD_PDU_SESSION_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode old_pdu_session_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_identity_2(pkbuf, &ul_nas_transport->old_pdu_session_id);
        if (size < 0) {
            ogs_error("%s: cannot encode old_pdu_session_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_REQUEST_TYPE_PRESENT) {
        ul_nas_transport->request_type.type = (OGS_NAS_5GS_UL_NAS_TRANSPORT_REQUEST_TYPE_TYPE >> 4);

        size = ogs_nas_5gs_encode_request_type(pkbuf, &ul_nas_transport->request_type);
        if (size < 0) {
            ogs_error("%s: cannot encode request_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_S_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_S_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai(pkbuf, &ul_nas_transport->s_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_DNN_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_DNN_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode dnn type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_dnn(pkbuf, &ul_nas_transport->dnn);
        if (size < 0) {
            ogs_error("%s: cannot encode dnn [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_ADDITIONAL_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_ADDITIONAL_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_additional_information(pkbuf, &ul_nas_transport->additional_information);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_MA_PDU_SESSION_INFORMATION_PRESENT) {
        ul_nas_transport->ma_pdu_session_information.type = (OGS_NAS_5GS_UL_NAS_TRANSPORT_MA_PDU_SESSION_INFORMATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_ma_pdu_session_information(pkbuf, &ul_nas_transport->ma_pdu_session_information);
        if (size < 0) {
            ogs_error("%s: cannot encode ma_pdu_session_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_RELEASE_ASSISTANCE_INDICATION_PRESENT) {
        ul_nas_transport->release_assistance_indication.type = (OGS_NAS_5GS_UL_NAS_TRANSPORT_RELEASE_ASSISTANCE_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_release_assistance_indication(pkbuf, &ul_nas_transport->release_assistance_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode release_assistance_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_NON_3GPP_ACCESS_PATH_SWITCHING_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_NON_3GPP_ACCESS_PATH_SWITCHING_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_access_path_switching_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_non_3gpp_access_path_switching_indication(pkbuf, &ul_nas_transport->non_3gpp_access_path_switching_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_access_path_switching_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_ALTERNATIVE_S_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_UL_NAS_TRANSPORT_ALTERNATIVE_S_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai(pkbuf, &ul_nas_transport->alternative_s_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (ul_nas_transport->presencemask & OGS_NAS_5GS_UL_NAS_TRANSPORT_PAYLOAD_CONTAINER_INFORMATION_PRESENT) {
        ul_nas_transport->payload_container_information.type = (OGS_NAS_5GS_UL_NAS_TRANSPORT_PAYLOAD_CONTAINER_INFORMATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_payload_container_information(pkbuf, &ul_nas_transport->payload_container_information);
        if (size < 0) {
            ogs_error("%s: cannot encode payload_container_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_dl_nas_transport(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_dl_nas_transport_t *dl_nas_transport = &message->gmm.dl_nas_transport;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode DL_NAS_TRANSPORT");

    size = ogs_nas_5gs_encode_payload_container_type(pkbuf, &dl_nas_transport->payload_container_type);
    if (size < 0) {
        ogs_error("%s: cannot encode payload_container_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_payload_container(pkbuf, &dl_nas_transport->payload_container);
    if (size < 0) {
        ogs_error("%s: cannot encode payload_container [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (dl_nas_transport->presencemask & OGS_NAS_5GS_DL_NAS_TRANSPORT_PDU_SESSION_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DL_NAS_TRANSPORT_PDU_SESSION_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_identity_2(pkbuf, &dl_nas_transport->pdu_session_id);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (dl_nas_transport->presencemask & OGS_NAS_5GS_DL_NAS_TRANSPORT_ADDITIONAL_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DL_NAS_TRANSPORT_ADDITIONAL_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_additional_information(pkbuf, &dl_nas_transport->additional_information);
        if (size < 0) {
            ogs_error("%s: cannot encode additional_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (dl_nas_transport->presencemask & OGS_NAS_5GS_DL_NAS_TRANSPORT_5GMM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DL_NAS_TRANSPORT_5GMM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gmm_cause(pkbuf, &dl_nas_transport->gmm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gmm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (dl_nas_transport->presencemask & OGS_NAS_5GS_DL_NAS_TRANSPORT_BACK_OFF_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DL_NAS_TRANSPORT_BACK_OFF_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &dl_nas_transport->back_off_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (dl_nas_transport->presencemask & OGS_NAS_5GS_DL_NAS_TRANSPORT_LOWER_BOUND_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_DL_NAS_TRANSPORT_LOWER_BOUND_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &dl_nas_transport->lower_bound_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode lower_bound_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_establishment_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_establishment_request_t *pdu_session_establishment_request = &message->gsm.pdu_session_establishment_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_ESTABLISHMENT_REQUEST");

    size = ogs_nas_5gs_encode_integrity_protection_maximum_data_rate(pkbuf, &pdu_session_establishment_request->integrity_protection_maximum_data_rate);
    if (size < 0) {
        ogs_error("%s: cannot encode integrity_protection_maximum_data_rate [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PDU_SESSION_TYPE_PRESENT) {
        pdu_session_establishment_request->pdu_session_type.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PDU_SESSION_TYPE_TYPE >> 4);

        size = ogs_nas_5gs_encode_pdu_session_type(pkbuf, &pdu_session_establishment_request->pdu_session_type);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SSC_MODE_PRESENT) {
        pdu_session_establishment_request->ssc_mode.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SSC_MODE_TYPE >> 4);

        size = ogs_nas_5gs_encode_ssc_mode(pkbuf, &pdu_session_establishment_request->ssc_mode);
        if (size < 0) {
            ogs_error("%s: cannot encode ssc_mode [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_5GSM_CAPABILITY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_5GSM_CAPABILITY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_capability type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_capability(pkbuf, &pdu_session_establishment_request->gsm_capability);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_capability [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode maximum_number_of_supported_packet_filters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_maximum_number_of_supported_packet_filters(pkbuf, &pdu_session_establishment_request->maximum_number_of_supported_packet_filters);
        if (size < 0) {
            ogs_error("%s: cannot encode maximum_number_of_supported_packet_filters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_ALWAYS_ON_PDU_SESSION_REQUESTED_PRESENT) {
        pdu_session_establishment_request->always_on_pdu_session_requested.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_ALWAYS_ON_PDU_SESSION_REQUESTED_TYPE >> 4);

        size = ogs_nas_5gs_encode_always_on_pdu_session_requested(pkbuf, &pdu_session_establishment_request->always_on_pdu_session_requested);
        if (size < 0) {
            ogs_error("%s: cannot encode always_on_pdu_session_requested [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SM_PDU_DN_REQUEST_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SM_PDU_DN_REQUEST_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode sm_pdu_dn_request_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_sm_pdu_dn_request_container(pkbuf, &pdu_session_establishment_request->sm_pdu_dn_request_container);
        if (size < 0) {
            ogs_error("%s: cannot encode sm_pdu_dn_request_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_establishment_request->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_IP_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_IP_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ip_header_compression_configuration(pkbuf, &pdu_session_establishment_request->ip_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_DS_TT_ETHERNET_PORT_MAC_ADDRESS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_DS_TT_ETHERNET_PORT_MAC_ADDRESS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ds_tt_ethernet_port_mac_address type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ds_tt_ethernet_port_mac_address(pkbuf, &pdu_session_establishment_request->ds_tt_ethernet_port_mac_address);
        if (size < 0) {
            ogs_error("%s: cannot encode ds_tt_ethernet_port_mac_address [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_UE_DS_TT_RESIDENCE_TIME_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_UE_DS_TT_RESIDENCE_TIME_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_ds_tt_residence_time type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ue_ds_tt_residence_time(pkbuf, &pdu_session_establishment_request->ue_ds_tt_residence_time);
        if (size < 0) {
            ogs_error("%s: cannot encode ue_ds_tt_residence_time [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PORT_MANAGEMENT_INFORMATION_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PORT_MANAGEMENT_INFORMATION_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_port_management_information_container(pkbuf, &pdu_session_establishment_request->port_management_information_container);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ethernet_header_compression_configuration(pkbuf, &pdu_session_establishment_request->ethernet_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SUGGESTED_INTERFACE_IDENTIFIER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SUGGESTED_INTERFACE_IDENTIFIER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode suggested_interface_identifier type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_address(pkbuf, &pdu_session_establishment_request->suggested_interface_identifier);
        if (size < 0) {
            ogs_error("%s: cannot encode suggested_interface_identifier [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_establishment_request->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_REQUESTED_MBS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_REQUESTED_MBS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mbs_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_requested_mbs_container(pkbuf, &pdu_session_establishment_request->requested_mbs_container);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mbs_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PDU_SESSION_PAIR_ID_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PDU_SESSION_PAIR_ID_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_pair_id type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_session_pair_id(pkbuf, &pdu_session_establishment_request->pdu_session_pair_id);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_session_pair_id [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_RSN_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_RSN_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rsn type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_rsn(pkbuf, &pdu_session_establishment_request->rsn);
        if (size < 0) {
            ogs_error("%s: cannot encode rsn [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_request->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_URSP_RULE_ENFORCEMENT_REPORTS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_URSP_RULE_ENFORCEMENT_REPORTS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ursp_rule_enforcement_reports type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ursp_rule_enforcement_reports(pkbuf, &pdu_session_establishment_request->ursp_rule_enforcement_reports);
        if (size < 0) {
            ogs_error("%s: cannot encode ursp_rule_enforcement_reports [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_establishment_accept(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_establishment_accept_t *pdu_session_establishment_accept = &message->gsm.pdu_session_establishment_accept;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_ESTABLISHMENT_ACCEPT");

    size = ogs_nas_5gs_encode_pdu_session_type(pkbuf, &pdu_session_establishment_accept->selected_pdu_session_type);
    if (size < 0) {
        ogs_error("%s: cannot encode selected_pdu_session_type [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_qos_rules(pkbuf, &pdu_session_establishment_accept->authorized_qos_rules);
    if (size < 0) {
        ogs_error("%s: cannot encode authorized_qos_rules [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    size = ogs_nas_5gs_encode_session_ambr(pkbuf, &pdu_session_establishment_accept->session_ambr);
    if (size < 0) {
        ogs_error("%s: cannot encode session_ambr [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_5GSM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_5GSM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_establishment_accept->gsm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_PDU_ADDRESS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_PDU_ADDRESS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_address type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_pdu_address(pkbuf, &pdu_session_establishment_accept->pdu_address);
        if (size < 0) {
            ogs_error("%s: cannot encode pdu_address [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_RQ_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_RQ_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rq_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer(pkbuf, &pdu_session_establishment_accept->rq_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode rq_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_S_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_S_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai(pkbuf, &pdu_session_establishment_accept->s_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode s_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ALWAYS_ON_PDU_SESSION_INDICATION_PRESENT) {
        pdu_session_establishment_accept->always_on_pdu_session_indication.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ALWAYS_ON_PDU_SESSION_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_always_on_pdu_session_indication(pkbuf, &pdu_session_establishment_accept->always_on_pdu_session_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode always_on_pdu_session_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_MAPPED_EPS_BEARER_CONTEXTS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_MAPPED_EPS_BEARER_CONTEXTS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_mapped_eps_bearer_contexts(pkbuf, &pdu_session_establishment_accept->mapped_eps_bearer_contexts);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_establishment_accept->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_AUTHORIZED_QOS_FLOW_DESCRIPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_AUTHORIZED_QOS_FLOW_DESCRIPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_flow_descriptions type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_qos_flow_descriptions(pkbuf, &pdu_session_establishment_accept->authorized_qos_flow_descriptions);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_flow_descriptions [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_establishment_accept->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_DNN_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_DNN_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode dnn type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_dnn(pkbuf, &pdu_session_establishment_accept->dnn);
        if (size < 0) {
            ogs_error("%s: cannot encode dnn [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_5GSM_NETWORK_FEATURE_SUPPORT_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_5GSM_NETWORK_FEATURE_SUPPORT_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_network_feature_support type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_network_feature_support(pkbuf, &pdu_session_establishment_accept->gsm_network_feature_support);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_network_feature_support [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_SERVING_PLMN_RATE_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_SERVING_PLMN_RATE_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode serving_plmn_rate_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_serving_plmn_rate_control(pkbuf, &pdu_session_establishment_accept->serving_plmn_rate_control);
        if (size < 0) {
            ogs_error("%s: cannot encode serving_plmn_rate_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ATSSS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ATSSS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_atsss_container(pkbuf, &pdu_session_establishment_accept->atsss_container);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_CONTROL_PLANE_ONLY_INDICATION_PRESENT) {
        pdu_session_establishment_accept->control_plane_only_indication.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_CONTROL_PLANE_ONLY_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_control_plane_only_indication(pkbuf, &pdu_session_establishment_accept->control_plane_only_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode control_plane_only_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_IP_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_IP_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ip_header_compression_configuration(pkbuf, &pdu_session_establishment_accept->ip_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ethernet_header_compression_configuration(pkbuf, &pdu_session_establishment_accept->ethernet_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_establishment_accept->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_RECEIVED_MBS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_RECEIVED_MBS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode received_mbs_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_received_mbs_container(pkbuf, &pdu_session_establishment_accept->received_mbs_container);
        if (size < 0) {
            ogs_error("%s: cannot encode received_mbs_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_N3QAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_N3QAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode n3qai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_n3qai(pkbuf, &pdu_session_establishment_accept->n3qai);
        if (size < 0) {
            ogs_error("%s: cannot encode n3qai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_PROTOCOL_DESCRIPTION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_PROTOCOL_DESCRIPTION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode protocol_description type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_protocol_description(pkbuf, &pdu_session_establishment_accept->protocol_description);
        if (size < 0) {
            ogs_error("%s: cannot encode protocol_description [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_accept->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ECN_MARKING_FOR_L4S_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT_ECN_MARKING_FOR_L4S_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ecn_marking_for_l4s_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ecn_marking_for_l4s_indication(pkbuf, &pdu_session_establishment_accept->ecn_marking_for_l4s_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode ecn_marking_for_l4s_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_establishment_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_establishment_reject_t *pdu_session_establishment_reject = &message->gsm.pdu_session_establishment_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_ESTABLISHMENT_REJECT");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_establishment_reject->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_BACK_OFF_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_BACK_OFF_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &pdu_session_establishment_reject->back_off_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_ALLOWED_SSC_MODE_PRESENT) {
        pdu_session_establishment_reject->allowed_ssc_mode.type = (OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_ALLOWED_SSC_MODE_TYPE >> 4);

        size = ogs_nas_5gs_encode_allowed_ssc_mode(pkbuf, &pdu_session_establishment_reject->allowed_ssc_mode);
        if (size < 0) {
            ogs_error("%s: cannot encode allowed_ssc_mode [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_establishment_reject->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_congestion_re_attempt_indicator(pkbuf, &pdu_session_establishment_reject->gsm_congestion_re_attempt_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_establishment_reject->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_RE_ATTEMPT_INDICATOR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_RE_ATTEMPT_INDICATOR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode re_attempt_indicator type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_re_attempt_indicator(pkbuf, &pdu_session_establishment_reject->re_attempt_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode re_attempt_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_establishment_reject->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_establishment_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_ATSSS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT_ATSSS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_atsss_container(pkbuf, &pdu_session_establishment_reject->atsss_container);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_authentication_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_authentication_command_t *pdu_session_authentication_command = &message->gsm.pdu_session_authentication_command;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_AUTHENTICATION_COMMAND");

    size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_authentication_command->eap_message);
    if (size < 0) {
        ogs_error("%s: cannot encode eap_message [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_authentication_command->presencemask & OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_authentication_command->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_authentication_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_authentication_complete_t *pdu_session_authentication_complete = &message->gsm.pdu_session_authentication_complete;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_AUTHENTICATION_COMPLETE");

    size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_authentication_complete->eap_message);
    if (size < 0) {
        ogs_error("%s: cannot encode eap_message [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_authentication_complete->presencemask & OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_authentication_complete->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_authentication_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_authentication_result_t *pdu_session_authentication_result = &message->gsm.pdu_session_authentication_result;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_AUTHENTICATION_RESULT");

    if (pdu_session_authentication_result->presencemask & OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_RESULT_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_RESULT_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_authentication_result->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_authentication_result->presencemask & OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_RESULT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_RESULT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_authentication_result->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_modification_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_modification_request_t *pdu_session_modification_request = &message->gsm.pdu_session_modification_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_MODIFICATION_REQUEST");

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_5GSM_CAPABILITY_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_5GSM_CAPABILITY_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_capability type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_capability(pkbuf, &pdu_session_modification_request->gsm_capability);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_capability [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_5GSM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_5GSM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_modification_request->gsm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode maximum_number_of_supported_packet_filters type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_maximum_number_of_supported_packet_filters(pkbuf, &pdu_session_modification_request->maximum_number_of_supported_packet_filters);
        if (size < 0) {
            ogs_error("%s: cannot encode maximum_number_of_supported_packet_filters [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_ALWAYS_ON_PDU_SESSION_REQUESTED_PRESENT) {
        pdu_session_modification_request->always_on_pdu_session_requested.type = (OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_ALWAYS_ON_PDU_SESSION_REQUESTED_TYPE >> 4);

        size = ogs_nas_5gs_encode_always_on_pdu_session_requested(pkbuf, &pdu_session_modification_request->always_on_pdu_session_requested);
        if (size < 0) {
            ogs_error("%s: cannot encode always_on_pdu_session_requested [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode integrity_protection_maximum_data_rate type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_integrity_protection_maximum_data_rate(pkbuf, &pdu_session_modification_request->integrity_protection_maximum_data_rate);
        if (size < 0) {
            ogs_error("%s: cannot encode integrity_protection_maximum_data_rate [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_RULES_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_RULES_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_qos_rules type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_qos_rules(pkbuf, &pdu_session_modification_request->requested_qos_rules);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_qos_rules [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_FLOW_DESCRIPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_FLOW_DESCRIPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_qos_flow_descriptions type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_qos_flow_descriptions(pkbuf, &pdu_session_modification_request->requested_qos_flow_descriptions);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_qos_flow_descriptions [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_MAPPED_EPS_BEARER_CONTEXTS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_MAPPED_EPS_BEARER_CONTEXTS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_mapped_eps_bearer_contexts(pkbuf, &pdu_session_modification_request->mapped_eps_bearer_contexts);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_modification_request->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_PORT_MANAGEMENT_INFORMATION_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_PORT_MANAGEMENT_INFORMATION_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_port_management_information_container(pkbuf, &pdu_session_modification_request->port_management_information_container);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_IP_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_IP_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_header_compression_configuration(pkbuf, &pdu_session_modification_request->ip_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ethernet_header_compression_configuration(pkbuf, &pdu_session_modification_request->ethernet_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_MBS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_MBS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mbs_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_requested_mbs_container(pkbuf, &pdu_session_modification_request->requested_mbs_container);
        if (size < 0) {
            ogs_error("%s: cannot encode requested_mbs_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_modification_request->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_NON_3GPP_DELAY_BUDGET_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_NON_3GPP_DELAY_BUDGET_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_delay_budget type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_non_3gpp_delay_budget(pkbuf, &pdu_session_modification_request->non_3gpp_delay_budget);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_delay_budget [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_URSP_RULE_ENFORCEMENT_REPORTS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_URSP_RULE_ENFORCEMENT_REPORTS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ursp_rule_enforcement_reports type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ursp_rule_enforcement_reports(pkbuf, &pdu_session_modification_request->ursp_rule_enforcement_reports);
        if (size < 0) {
            ogs_error("%s: cannot encode ursp_rule_enforcement_reports [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_request->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_NON_3GPP_DEVICE_INFORMATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_NON_3GPP_DEVICE_INFORMATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_device_information type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_non_3gpp_device_information(pkbuf, &pdu_session_modification_request->non_3gpp_device_information);
        if (size < 0) {
            ogs_error("%s: cannot encode non_3gpp_device_information [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_modification_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_modification_reject_t *pdu_session_modification_reject = &message->gsm.pdu_session_modification_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_MODIFICATION_REJECT");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_modification_reject->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_modification_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_BACK_OFF_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_BACK_OFF_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &pdu_session_modification_reject->back_off_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_congestion_re_attempt_indicator(pkbuf, &pdu_session_modification_reject->gsm_congestion_re_attempt_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_modification_reject->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_RE_ATTEMPT_INDICATOR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT_RE_ATTEMPT_INDICATOR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode re_attempt_indicator type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_re_attempt_indicator(pkbuf, &pdu_session_modification_reject->re_attempt_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode re_attempt_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_modification_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_modification_command_t *pdu_session_modification_command = &message->gsm.pdu_session_modification_command;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_MODIFICATION_COMMAND");

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_5GSM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_5GSM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_modification_command->gsm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SESSION_AMBR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SESSION_AMBR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode session_ambr type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_session_ambr(pkbuf, &pdu_session_modification_command->session_ambr);
        if (size < 0) {
            ogs_error("%s: cannot encode session_ambr [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_RQ_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_RQ_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode rq_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer(pkbuf, &pdu_session_modification_command->rq_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode rq_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ALWAYS_ON_PDU_SESSION_INDICATION_PRESENT) {
        pdu_session_modification_command->always_on_pdu_session_indication.type = (OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ALWAYS_ON_PDU_SESSION_INDICATION_TYPE >> 4);

        size = ogs_nas_5gs_encode_always_on_pdu_session_indication(pkbuf, &pdu_session_modification_command->always_on_pdu_session_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode always_on_pdu_session_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_AUTHORIZED_QOS_RULES_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_AUTHORIZED_QOS_RULES_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_rules type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_qos_rules(pkbuf, &pdu_session_modification_command->authorized_qos_rules);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_rules [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_MAPPED_EPS_BEARER_CONTEXTS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_MAPPED_EPS_BEARER_CONTEXTS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_mapped_eps_bearer_contexts(pkbuf, &pdu_session_modification_command->mapped_eps_bearer_contexts);
        if (size < 0) {
            ogs_error("%s: cannot encode mapped_eps_bearer_contexts [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_AUTHORIZED_QOS_FLOW_DESCRIPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_AUTHORIZED_QOS_FLOW_DESCRIPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_flow_descriptions type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_qos_flow_descriptions(pkbuf, &pdu_session_modification_command->authorized_qos_flow_descriptions);
        if (size < 0) {
            ogs_error("%s: cannot encode authorized_qos_flow_descriptions [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_modification_command->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ATSSS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ATSSS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_atsss_container(pkbuf, &pdu_session_modification_command->atsss_container);
        if (size < 0) {
            ogs_error("%s: cannot encode atsss_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_IP_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_IP_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ip_header_compression_configuration(pkbuf, &pdu_session_modification_command->ip_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ip_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_PORT_MANAGEMENT_INFORMATION_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_PORT_MANAGEMENT_INFORMATION_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_port_management_information_container(pkbuf, &pdu_session_modification_command->port_management_information_container);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SERVING_PLMN_RATE_CONTROL_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SERVING_PLMN_RATE_CONTROL_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode serving_plmn_rate_control type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_serving_plmn_rate_control(pkbuf, &pdu_session_modification_command->serving_plmn_rate_control);
        if (size < 0) {
            ogs_error("%s: cannot encode serving_plmn_rate_control [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ETHERNET_HEADER_COMPRESSION_CONFIGURATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ethernet_header_compression_configuration(pkbuf, &pdu_session_modification_command->ethernet_header_compression_configuration);
        if (size < 0) {
            ogs_error("%s: cannot encode ethernet_header_compression_configuration [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_RECEIVED_MBS_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_RECEIVED_MBS_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode received_mbs_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_received_mbs_container(pkbuf, &pdu_session_modification_command->received_mbs_container);
        if (size < 0) {
            ogs_error("%s: cannot encode received_mbs_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_modification_command->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ALTERNATIVE_S_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ALTERNATIVE_S_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai(pkbuf, &pdu_session_modification_command->alternative_s_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_N3QAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_N3QAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode n3qai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_n3qai(pkbuf, &pdu_session_modification_command->n3qai);
        if (size < 0) {
            ogs_error("%s: cannot encode n3qai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_PROTOCOL_DESCRIPTION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_PROTOCOL_DESCRIPTION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode protocol_description type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_protocol_description(pkbuf, &pdu_session_modification_command->protocol_description);
        if (size < 0) {
            ogs_error("%s: cannot encode protocol_description [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_command->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ECN_MARKING_FOR_L4S_INDICATION_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_ECN_MARKING_FOR_L4S_INDICATION_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode ecn_marking_for_l4s_indication type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_ecn_marking_for_l4s_indication(pkbuf, &pdu_session_modification_command->ecn_marking_for_l4s_indication);
        if (size < 0) {
            ogs_error("%s: cannot encode ecn_marking_for_l4s_indication [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_modification_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_modification_complete_t *pdu_session_modification_complete = &message->gsm.pdu_session_modification_complete;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_MODIFICATION_COMPLETE");

    if (pdu_session_modification_complete->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_modification_complete->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_modification_complete->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE_PORT_MANAGEMENT_INFORMATION_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE_PORT_MANAGEMENT_INFORMATION_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_port_management_information_container(pkbuf, &pdu_session_modification_complete->port_management_information_container);
        if (size < 0) {
            ogs_error("%s: cannot encode port_management_information_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_modification_command_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_modification_command_reject_t *pdu_session_modification_command_reject = &message->gsm.pdu_session_modification_command_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_MODIFICATION_COMMAND_REJECT");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_modification_command_reject->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_modification_command_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_modification_command_reject->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_release_request(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_release_request_t *pdu_session_release_request = &message->gsm.pdu_session_release_request;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_RELEASE_REQUEST");

    if (pdu_session_release_request->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST_5GSM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST_5GSM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_release_request->gsm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_request->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_release_request->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_release_reject(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_release_reject_t *pdu_session_release_reject = &message->gsm.pdu_session_release_reject;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_RELEASE_REJECT");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_release_reject->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_release_reject->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_REJECT_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_release_reject->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_release_command(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_release_command_t *pdu_session_release_command = &message->gsm.pdu_session_release_command;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_RELEASE_COMMAND");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_release_command->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_BACK_OFF_TIMER_VALUE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_BACK_OFF_TIMER_VALUE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_gprs_timer_3(pkbuf, &pdu_session_release_command->back_off_timer_value);
        if (size < 0) {
            ogs_error("%s: cannot encode back_off_timer_value [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_EAP_MESSAGE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_EAP_MESSAGE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_eap_message(pkbuf, &pdu_session_release_command->eap_message);
        if (size < 0) {
            ogs_error("%s: cannot encode eap_message [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_5GSM_CONGESTION_RE_ATTEMPT_INDICATOR_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_congestion_re_attempt_indicator(pkbuf, &pdu_session_release_command->gsm_congestion_re_attempt_indicator);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_congestion_re_attempt_indicator [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_release_command->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_ACCESS_TYPE_PRESENT) {
        pdu_session_release_command->access_type.type = (OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_ACCESS_TYPE_TYPE >> 4);

        size = ogs_nas_5gs_encode_access_type(pkbuf, &pdu_session_release_command->access_type);
        if (size < 0) {
            ogs_error("%s: cannot encode access_type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_SERVICE_LEVEL_AA_CONTAINER_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_SERVICE_LEVEL_AA_CONTAINER_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_service_level_aa_container(pkbuf, &pdu_session_release_command->service_level_aa_container);
        if (size < 0) {
            ogs_error("%s: cannot encode service_level_aa_container [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_command->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_ALTERNATIVE_S_NSSAI_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND_ALTERNATIVE_S_NSSAI_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_s_nssai(pkbuf, &pdu_session_release_command->alternative_s_nssai);
        if (size < 0) {
            ogs_error("%s: cannot encode alternative_s_nssai [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_pdu_session_release_complete(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_pdu_session_release_complete_t *pdu_session_release_complete = &message->gsm.pdu_session_release_complete;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode PDU_SESSION_RELEASE_COMPLETE");

    if (pdu_session_release_complete->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE_5GSM_CAUSE_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE_5GSM_CAUSE_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &pdu_session_release_complete->gsm_cause);
        if (size < 0) {
            ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    if (pdu_session_release_complete->presencemask & OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        size = ogs_nas_5gs_encode_optional_type(pkbuf, OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_TYPE);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options type [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;

        size = ogs_nas_5gs_encode_extended_protocol_configuration_options(pkbuf, &pdu_session_release_complete->extended_protocol_configuration_options);
        if (size < 0) {
            ogs_error("%s: cannot encode extended_protocol_configuration_options [rv:%d]",
                    __func__, size);
            return size;
        }
        encoded += size;
    }

    return encoded;
}

int ogs_nas_5gs_encode_5gsm_status(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_message_t *message)
{
    ogs_nas_5gs_5gsm_status_t *gsm_status = &message->gsm.gsm_status;
    int encoded = 0;
    int size = 0;

    ogs_trace("[NAS] Encode 5GSM_STATUS");

    size = ogs_nas_5gs_encode_5gsm_cause(pkbuf, &gsm_status->gsm_cause);
    if (size < 0) {
        ogs_error("%s: cannot encode gsm_cause [rv:%d]",
                __func__, size);
        return size;
    }
    encoded += size;

    return encoded;
}

ogs_pkbuf_t *ogs_nas_5gmm_encode(ogs_nas_5gs_message_t *message)
{
    ogs_pkbuf_t *pkbuf = NULL;
    int size = 0;
    int encoded = 0;

    ogs_assert(message);

    /* The Packet Buffer(ogs_pkbuf_t) for NAS message MUST make a HEADROOM.
     * When calculating AES_CMAC, we need to use the headroom of the packet. */
    pkbuf = ogs_pkbuf_alloc(NULL, OGS_MAX_SDU_LEN);
    if (!pkbuf) {
        ogs_error("ogs_pkbuf_alloc() failed");
        return NULL;
    }
    ogs_pkbuf_reserve(pkbuf, OGS_NAS_HEADROOM);
    ogs_pkbuf_put(pkbuf, OGS_MAX_SDU_LEN-OGS_NAS_HEADROOM);

    size = sizeof(ogs_nas_5gmm_header_t);
    ogs_assert(ogs_pkbuf_pull(pkbuf, size));

    memcpy(pkbuf->data - size, &message->gmm.h, size);
    encoded += size;
    size = 0; /* Some message types contain only a header. */

    switch(message->gmm.h.message_type) {
    case OGS_NAS_5GS_REGISTRATION_REQUEST:
        size = ogs_nas_5gs_encode_registration_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_REGISTRATION_ACCEPT:
        size = ogs_nas_5gs_encode_registration_accept(pkbuf, message);
        break;
    case OGS_NAS_5GS_REGISTRATION_COMPLETE:
        size = ogs_nas_5gs_encode_registration_complete(pkbuf, message);
        break;
    case OGS_NAS_5GS_REGISTRATION_REJECT:
        size = ogs_nas_5gs_encode_registration_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_DEREGISTRATION_REQUEST_FROM_UE:
        size = ogs_nas_5gs_encode_deregistration_request_from_ue(pkbuf, message);
        break;
    case OGS_NAS_5GS_DEREGISTRATION_ACCEPT_FROM_UE:
        break;
    case OGS_NAS_5GS_DEREGISTRATION_REQUEST_TO_UE:
        size = ogs_nas_5gs_encode_deregistration_request_to_ue(pkbuf, message);
        break;
    case OGS_NAS_5GS_DEREGISTRATION_ACCEPT_TO_UE:
        break;
    case OGS_NAS_5GS_SERVICE_REQUEST:
        size = ogs_nas_5gs_encode_service_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_SERVICE_REJECT:
        size = ogs_nas_5gs_encode_service_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_SERVICE_ACCEPT:
        size = ogs_nas_5gs_encode_service_accept(pkbuf, message);
        break;
    case OGS_NAS_5GS_CONFIGURATION_UPDATE_COMMAND:
        size = ogs_nas_5gs_encode_configuration_update_command(pkbuf, message);
        break;
    case OGS_NAS_5GS_CONFIGURATION_UPDATE_COMPLETE:
        break;
    case OGS_NAS_5GS_AUTHENTICATION_REQUEST:
        size = ogs_nas_5gs_encode_authentication_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_AUTHENTICATION_RESPONSE:
        size = ogs_nas_5gs_encode_authentication_response(pkbuf, message);
        break;
    case OGS_NAS_5GS_AUTHENTICATION_REJECT:
        size = ogs_nas_5gs_encode_authentication_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_AUTHENTICATION_FAILURE:
        size = ogs_nas_5gs_encode_authentication_failure(pkbuf, message);
        break;
    case OGS_NAS_5GS_AUTHENTICATION_RESULT:
        size = ogs_nas_5gs_encode_authentication_result(pkbuf, message);
        break;
    case OGS_NAS_5GS_IDENTITY_REQUEST:
        size = ogs_nas_5gs_encode_identity_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_IDENTITY_RESPONSE:
        size = ogs_nas_5gs_encode_identity_response(pkbuf, message);
        break;
    case OGS_NAS_5GS_SECURITY_MODE_COMMAND:
        size = ogs_nas_5gs_encode_security_mode_command(pkbuf, message);
        break;
    case OGS_NAS_5GS_SECURITY_MODE_COMPLETE:
        size = ogs_nas_5gs_encode_security_mode_complete(pkbuf, message);
        break;
    case OGS_NAS_5GS_SECURITY_MODE_REJECT:
        size = ogs_nas_5gs_encode_security_mode_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_5GMM_STATUS:
        size = ogs_nas_5gs_encode_5gmm_status(pkbuf, message);
        break;
    case OGS_NAS_5GS_NOTIFICATION:
        size = ogs_nas_5gs_encode_notification(pkbuf, message);
        break;
    case OGS_NAS_5GS_NOTIFICATION_RESPONSE:
        size = ogs_nas_5gs_encode_notification_response(pkbuf, message);
        break;
    case OGS_NAS_5GS_UL_NAS_TRANSPORT:
        size = ogs_nas_5gs_encode_ul_nas_transport(pkbuf, message);
        break;
    case OGS_NAS_5GS_DL_NAS_TRANSPORT:
        size = ogs_nas_5gs_encode_dl_nas_transport(pkbuf, message);
        break;
    default:
        ogs_error("Unknown message type (0x%x) or not implemented",
                message->gmm.h.message_type);
        ogs_pkbuf_free(pkbuf);
        return NULL;
    }

    if (size < 0) {
        /* Earlier IEs may already be encoded. Discard the partial message. */
        ogs_error("Cannot encode NAS message type 0x%x", message->gmm.h.message_type);
        ogs_pkbuf_free(pkbuf);
        return NULL;
    }
    encoded += size;
    ogs_assert(ogs_pkbuf_push(pkbuf, encoded));

    pkbuf->len = encoded;

    return pkbuf;
}

ogs_pkbuf_t *ogs_nas_5gsm_encode(ogs_nas_5gs_message_t *message)
{
    ogs_pkbuf_t *pkbuf = NULL;
    int size = 0;
    int encoded = 0;

    ogs_assert(message);

    /* The Packet Buffer(ogs_pkbuf_t) for NAS message MUST make a HEADROOM.
     * When calculating AES_CMAC, we need to use the headroom of the packet. */
    pkbuf = ogs_pkbuf_alloc(NULL, OGS_MAX_SDU_LEN);
    if (!pkbuf) {
        ogs_error("ogs_pkbuf_alloc() failed");
        return NULL;
    }
    ogs_pkbuf_reserve(pkbuf, OGS_NAS_HEADROOM);
    ogs_pkbuf_put(pkbuf, OGS_MAX_SDU_LEN-OGS_NAS_HEADROOM);

    size = sizeof(ogs_nas_5gsm_header_t);
    ogs_assert(ogs_pkbuf_pull(pkbuf, size));
    memcpy(pkbuf->data - size, &message->gsm.h, size);
    encoded += size;
    size = 0; /* Some message types contain only a header. */

    switch(message->gsm.h.message_type) {
    case OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST:
        size = ogs_nas_5gs_encode_pdu_session_establishment_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_ACCEPT:
        size = ogs_nas_5gs_encode_pdu_session_establishment_accept(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REJECT:
        size = ogs_nas_5gs_encode_pdu_session_establishment_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMMAND:
        size = ogs_nas_5gs_encode_pdu_session_authentication_command(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_COMPLETE:
        size = ogs_nas_5gs_encode_pdu_session_authentication_complete(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_AUTHENTICATION_RESULT:
        size = ogs_nas_5gs_encode_pdu_session_authentication_result(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST:
        size = ogs_nas_5gs_encode_pdu_session_modification_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REJECT:
        size = ogs_nas_5gs_encode_pdu_session_modification_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND:
        size = ogs_nas_5gs_encode_pdu_session_modification_command(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMPLETE:
        size = ogs_nas_5gs_encode_pdu_session_modification_complete(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_MODIFICATION_COMMAND_REJECT:
        size = ogs_nas_5gs_encode_pdu_session_modification_command_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_RELEASE_REQUEST:
        size = ogs_nas_5gs_encode_pdu_session_release_request(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_RELEASE_REJECT:
        size = ogs_nas_5gs_encode_pdu_session_release_reject(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_RELEASE_COMMAND:
        size = ogs_nas_5gs_encode_pdu_session_release_command(pkbuf, message);
        break;
    case OGS_NAS_5GS_PDU_SESSION_RELEASE_COMPLETE:
        size = ogs_nas_5gs_encode_pdu_session_release_complete(pkbuf, message);
        break;
    case OGS_NAS_5GS_5GSM_STATUS:
        size = ogs_nas_5gs_encode_5gsm_status(pkbuf, message);
        break;
    default:
        ogs_error("Unknown message type (0x%x) or not implemented",
                message->gsm.h.message_type);
        ogs_pkbuf_free(pkbuf);
        return NULL;
    }

    if (size < 0) {
        /* Earlier IEs may already be encoded. Discard the partial message. */
        ogs_error("Cannot encode NAS message type 0x%x", message->gsm.h.message_type);
        ogs_pkbuf_free(pkbuf);
        return NULL;
    }
    encoded += size;
    ogs_assert(ogs_pkbuf_push(pkbuf, encoded));
    pkbuf->len = encoded;

    return pkbuf;
}

ogs_pkbuf_t *ogs_nas_5gs_plain_encode(ogs_nas_5gs_message_t *message)
{
    ogs_assert(message);

    ogs_assert(message->gmm.h.extended_protocol_discriminator ==
            message->gsm.h.extended_protocol_discriminator);

    if (message->gmm.h.extended_protocol_discriminator ==
            OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GMM)
        return ogs_nas_5gmm_encode(message);
    else if (message->gmm.h.extended_protocol_discriminator ==
            OGS_NAS_EXTENDED_PROTOCOL_DISCRIMINATOR_5GSM)
        return ogs_nas_5gsm_encode(message);

    return NULL;
}
