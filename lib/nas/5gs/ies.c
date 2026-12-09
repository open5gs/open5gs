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
 * Created on: 2026-12-09 16:29:57.077688 by acetcom
 * from r19.6.2/24501-j62-ch8-ch9.docx
 ******************************************************************************/

#include "ogs-nas-5gs.h"

/*
 * An IE may fit by itself but exceed the space left by earlier IEs.
 * Reserve the entire field before copying so failure leaves the cursor intact.
 */
int ogs_nas_5gs_encode_optional_type(ogs_pkbuf_t *pkbuf, uint8_t type)
{
    int size = sizeof(uint8_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &type, size);

    return size;
}
/* 9.11.2.1 Additional information
 * O TLV 3-n */
int ogs_nas_5gs_decode_additional_information(ogs_nas_additional_information_t *additional_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    additional_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + additional_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*additional_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(additional_information, pkbuf->data - size, size);

    ogs_trace("  ADDITIONAL_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_additional_information(ogs_pkbuf_t *pkbuf, ogs_nas_additional_information_t *additional_information)
{
    int size = additional_information->length + sizeof(additional_information->length);
    ogs_nas_additional_information_t target;

    if (sizeof(ogs_nas_additional_information_t) < size) {
       ogs_error("ADDITIONAL_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, additional_information, sizeof(ogs_nas_additional_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ADDITIONAL_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.10 Service-level-AA container
 * O TLV-E 4-65538 */
int ogs_nas_5gs_decode_service_level_aa_container(ogs_nas_service_level_aa_container_t *service_level_aa_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    service_level_aa_container->length = be16toh(len_be);
    service_level_aa_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + service_level_aa_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  SERVICE_LEVEL_AA_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)service_level_aa_container->buffer, service_level_aa_container->length);

    return size;
}

int ogs_nas_5gs_encode_service_level_aa_container(ogs_pkbuf_t *pkbuf, ogs_nas_service_level_aa_container_t *service_level_aa_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(service_level_aa_container);
    ogs_assert(service_level_aa_container->buffer);

    size = sizeof(target) + service_level_aa_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(service_level_aa_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - service_level_aa_container->length, service_level_aa_container->buffer, service_level_aa_container->length);

    ogs_trace("  SERVICE_LEVEL_AA_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, service_level_aa_container->buffer, service_level_aa_container->length);

    return size;
}

/* 9.11.2.1A Access type
 * M V 1/2 */
int ogs_nas_5gs_decode_access_type(ogs_nas_access_type_t *access_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_access_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(access_type, pkbuf->data - size, size);

    ogs_trace("  ACCESS_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_access_type(ogs_pkbuf_t *pkbuf, ogs_nas_access_type_t *access_type)
{
    int size = sizeof(ogs_nas_access_type_t);
    ogs_nas_access_type_t target;

    memcpy(&target, access_type, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ACCESS_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.1B DNN
 * O TLV 3-102 */
int ogs_nas_5gs_decode_dnn(ogs_nas_dnn_t *dnn, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    dnn->length = *pkbuf->data;
    size = sizeof(uint8_t) + dnn->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*dnn) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(dnn, pkbuf->data - size, size);

    {
        char data_network_name[OGS_MAX_DNN_LEN+1];
        int parsed = ogs_fqdn_parse(data_network_name, dnn->value, ogs_min(dnn->length, OGS_MAX_DNN_LEN));
        if (parsed > 0) {
            dnn->length = parsed;
            ogs_cpystrn(dnn->value, data_network_name, ogs_min(dnn->length, OGS_MAX_DNN_LEN)+1);
        } else {
            ogs_error("UE not APN setting");
        }
    }

    ogs_trace("  DNN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_dnn(ogs_pkbuf_t *pkbuf, ogs_nas_dnn_t *dnn)
{
    int size = dnn->length + sizeof(dnn->length);
    ogs_nas_dnn_t target;

    if (sizeof(ogs_nas_dnn_t) < size) {
       ogs_error("DNN too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, dnn, sizeof(ogs_nas_dnn_t));
    {
        int encoded = ogs_fqdn_build(target.value, sizeof(target.value),
                dnn->value, dnn->length);
        if (encoded < 0) {
            ogs_error("DNN too long [length:%d]", dnn->length);
            return -1;
        }
        target.length = encoded;
    }
    size = target.length + sizeof(target.length);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  DNN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.2 EAP message
 * O TLV-E 7-1503 */
int ogs_nas_5gs_decode_eap_message(ogs_nas_eap_message_t *eap_message, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    eap_message->length = be16toh(len_be);
    eap_message->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + eap_message->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EAP_MESSAGE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)eap_message->buffer, eap_message->length);

    return size;
}

int ogs_nas_5gs_encode_eap_message(ogs_pkbuf_t *pkbuf, ogs_nas_eap_message_t *eap_message)
{
    int size = 0;
    uint16_t target;

    ogs_assert(eap_message);
    ogs_assert(eap_message->buffer);

    size = sizeof(target) + eap_message->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(eap_message->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - eap_message->length, eap_message->buffer, eap_message->length);

    ogs_trace("  EAP_MESSAGE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, eap_message->buffer, eap_message->length);

    return size;
}

/* 9.11.2.20 Unavailability information
 * O TLV 3-9 */
int ogs_nas_5gs_decode_unavailability_information(ogs_nas_unavailability_information_t *unavailability_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    unavailability_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + unavailability_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*unavailability_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(unavailability_information, pkbuf->data - size, size);

    ogs_trace("  UNAVAILABILITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_unavailability_information(ogs_pkbuf_t *pkbuf, ogs_nas_unavailability_information_t *unavailability_information)
{
    int size = unavailability_information->length + sizeof(unavailability_information->length);
    ogs_nas_unavailability_information_t target;

    if (sizeof(ogs_nas_unavailability_information_t) < size) {
       ogs_error("UNAVAILABILITY_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, unavailability_information, sizeof(ogs_nas_unavailability_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UNAVAILABILITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.21 Unavailability configuration
 * O TLV 3-6 */
int ogs_nas_5gs_decode_unavailability_configuration(ogs_nas_unavailability_configuration_t *unavailability_configuration, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    unavailability_configuration->length = *pkbuf->data;
    size = sizeof(uint8_t) + unavailability_configuration->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*unavailability_configuration) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(unavailability_configuration, pkbuf->data - size, size);

    ogs_trace("  UNAVAILABILITY_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_unavailability_configuration(ogs_pkbuf_t *pkbuf, ogs_nas_unavailability_configuration_t *unavailability_configuration)
{
    int size = unavailability_configuration->length + sizeof(unavailability_configuration->length);
    ogs_nas_unavailability_configuration_t target;

    if (sizeof(ogs_nas_unavailability_configuration_t) < size) {
       ogs_error("UNAVAILABILITY_CONFIGURATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, unavailability_configuration, sizeof(ogs_nas_unavailability_configuration_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UNAVAILABILITY_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.3 GPRS timer
 * O TV 2 */
int ogs_nas_5gs_decode_gprs_timer(ogs_nas_gprs_timer_t *gprs_timer, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_gprs_timer_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(gprs_timer, pkbuf->data - size, size);

    ogs_trace("  GPRS_TIMER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_gprs_timer(ogs_pkbuf_t *pkbuf, ogs_nas_gprs_timer_t *gprs_timer)
{
    int size = sizeof(ogs_nas_gprs_timer_t);
    ogs_nas_gprs_timer_t target;

    memcpy(&target, gprs_timer, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  GPRS_TIMER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.4 GPRS timer 2
 * O TLV 3 */
int ogs_nas_5gs_decode_gprs_timer_2(ogs_nas_gprs_timer_2_t *gprs_timer_2, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gprs_timer_2->length = *pkbuf->data;
    size = sizeof(uint8_t) + gprs_timer_2->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gprs_timer_2) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gprs_timer_2, pkbuf->data - size, size);

    ogs_trace("  GPRS_TIMER_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_gprs_timer_2(ogs_pkbuf_t *pkbuf, ogs_nas_gprs_timer_2_t *gprs_timer_2)
{
    int size = gprs_timer_2->length + sizeof(gprs_timer_2->length);
    ogs_nas_gprs_timer_2_t target;

    if (sizeof(ogs_nas_gprs_timer_2_t) < size) {
       ogs_error("GPRS_TIMER_2 too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gprs_timer_2, sizeof(ogs_nas_gprs_timer_2_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  GPRS_TIMER_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.5 GPRS timer 3
 * O TLV 3 */
int ogs_nas_5gs_decode_gprs_timer_3(ogs_nas_gprs_timer_3_t *gprs_timer_3, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gprs_timer_3->length = *pkbuf->data;
    size = sizeof(uint8_t) + gprs_timer_3->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gprs_timer_3) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gprs_timer_3, pkbuf->data - size, size);

    ogs_trace("  GPRS_TIMER_3 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_gprs_timer_3(ogs_pkbuf_t *pkbuf, ogs_nas_gprs_timer_3_t *gprs_timer_3)
{
    int size = gprs_timer_3->length + sizeof(gprs_timer_3->length);
    ogs_nas_gprs_timer_3_t target;

    if (sizeof(ogs_nas_gprs_timer_3_t) < size) {
       ogs_error("GPRS_TIMER_3 too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gprs_timer_3, sizeof(ogs_nas_gprs_timer_3_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  GPRS_TIMER_3 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.2.8 S-NSSAI
 * O TLV 3-10 */
int ogs_nas_5gs_decode_s_nssai(ogs_nas_s_nssai_t *s_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    s_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + s_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*s_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(s_nssai, pkbuf->data - size, size);

    ogs_trace("  S_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_s_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_s_nssai_t *s_nssai)
{
    int size = s_nssai->length + sizeof(s_nssai->length);
    ogs_nas_s_nssai_t target;

    if (sizeof(ogs_nas_s_nssai_t) < size) {
       ogs_error("S_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, s_nssai, sizeof(ogs_nas_s_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  S_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.1 5GMM capability
 * O TLV 3-15 */
int ogs_nas_5gs_decode_5gmm_capability(ogs_nas_5gmm_capability_t *gmm_capability, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gmm_capability->length = *pkbuf->data;
    size = sizeof(uint8_t) + gmm_capability->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gmm_capability) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gmm_capability, pkbuf->data - size, size);

    ogs_trace("  5GMM_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gmm_capability(ogs_pkbuf_t *pkbuf, ogs_nas_5gmm_capability_t *gmm_capability)
{
    int size = gmm_capability->length + sizeof(gmm_capability->length);
    ogs_nas_5gmm_capability_t target;

    if (sizeof(ogs_nas_5gmm_capability_t) < size) {
       ogs_error("5GMM_CAPABILITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gmm_capability, sizeof(ogs_nas_5gmm_capability_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GMM_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.10 ABBA
 * M LV 3-n */
int ogs_nas_5gs_decode_abba(ogs_nas_abba_t *abba, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    abba->length = *pkbuf->data;
    size = sizeof(uint8_t) + abba->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*abba) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(abba, pkbuf->data - size, size);

    ogs_trace("  ABBA - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_abba(ogs_pkbuf_t *pkbuf, ogs_nas_abba_t *abba)
{
    int size = abba->length + sizeof(abba->length);
    ogs_nas_abba_t target;

    if (sizeof(ogs_nas_abba_t) < size) {
       ogs_error("ABBA too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, abba, sizeof(ogs_nas_abba_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ABBA - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.100 S-NSSAI location validity information
 * O TLV-E 17-38611  */
int ogs_nas_5gs_decode_s_nssai_location_validity_information(ogs_nas_s_nssai_location_validity_information_t *s_nssai_location_validity_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    s_nssai_location_validity_information->length = be16toh(len_be);
    s_nssai_location_validity_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + s_nssai_location_validity_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  S_NSSAI_LOCATION_VALIDITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)s_nssai_location_validity_information->buffer, s_nssai_location_validity_information->length);

    return size;
}

int ogs_nas_5gs_encode_s_nssai_location_validity_information(ogs_pkbuf_t *pkbuf, ogs_nas_s_nssai_location_validity_information_t *s_nssai_location_validity_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(s_nssai_location_validity_information);
    ogs_assert(s_nssai_location_validity_information->buffer);

    size = sizeof(target) + s_nssai_location_validity_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(s_nssai_location_validity_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - s_nssai_location_validity_information->length, s_nssai_location_validity_information->buffer, s_nssai_location_validity_information->length);

    ogs_trace("  S_NSSAI_LOCATION_VALIDITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, s_nssai_location_validity_information->buffer, s_nssai_location_validity_information->length);

    return size;
}

/* 9.11.3.101 S-NSSAI time validity information
 * O TLV 23-257 */
int ogs_nas_5gs_decode_s_nssai_time_validity_information(ogs_nas_s_nssai_time_validity_information_t *s_nssai_time_validity_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    s_nssai_time_validity_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + s_nssai_time_validity_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*s_nssai_time_validity_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(s_nssai_time_validity_information, pkbuf->data - size, size);

    ogs_trace("  S_NSSAI_TIME_VALIDITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_s_nssai_time_validity_information(ogs_pkbuf_t *pkbuf, ogs_nas_s_nssai_time_validity_information_t *s_nssai_time_validity_information)
{
    int size = s_nssai_time_validity_information->length + sizeof(s_nssai_time_validity_information->length);
    ogs_nas_s_nssai_time_validity_information_t target;

    if (sizeof(ogs_nas_s_nssai_time_validity_information_t) < size) {
       ogs_error("S_NSSAI_TIME_VALIDITY_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, s_nssai_time_validity_information, sizeof(ogs_nas_s_nssai_time_validity_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  S_NSSAI_TIME_VALIDITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.102 Non-3GPP path switching information
 * O TLV 3 */
int ogs_nas_5gs_decode_non_3gpp_path_switching_information(ogs_nas_non_3gpp_path_switching_information_t *non_3gpp_path_switching_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    non_3gpp_path_switching_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + non_3gpp_path_switching_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*non_3gpp_path_switching_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(non_3gpp_path_switching_information, pkbuf->data - size, size);

    ogs_trace("  NON_3GPP_PATH_SWITCHING_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_non_3gpp_path_switching_information(ogs_pkbuf_t *pkbuf, ogs_nas_non_3gpp_path_switching_information_t *non_3gpp_path_switching_information)
{
    int size = non_3gpp_path_switching_information->length + sizeof(non_3gpp_path_switching_information->length);
    ogs_nas_non_3gpp_path_switching_information_t target;

    if (sizeof(ogs_nas_non_3gpp_path_switching_information_t) < size) {
       ogs_error("NON_3GPP_PATH_SWITCHING_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, non_3gpp_path_switching_information, sizeof(ogs_nas_non_3gpp_path_switching_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NON_3GPP_PATH_SWITCHING_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.103 Partial NSSAI
 * O TLV-E 3-808 */
int ogs_nas_5gs_decode_partial_nssai(ogs_nas_partial_nssai_t *partial_nssai, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    partial_nssai->length = be16toh(len_be);
    partial_nssai->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + partial_nssai->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  PARTIAL_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)partial_nssai->buffer, partial_nssai->length);

    return size;
}

int ogs_nas_5gs_encode_partial_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_partial_nssai_t *partial_nssai)
{
    int size = 0;
    uint16_t target;

    ogs_assert(partial_nssai);
    ogs_assert(partial_nssai->buffer);

    size = sizeof(target) + partial_nssai->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(partial_nssai->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - partial_nssai->length, partial_nssai->buffer, partial_nssai->length);

    ogs_trace("  PARTIAL_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, partial_nssai->buffer, partial_nssai->length);

    return size;
}

/* 9.11.3.104 AUN3 indication
 * O TLV 3 */
int ogs_nas_5gs_decode_aun3_indication(ogs_nas_aun3_indication_t *aun3_indication, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    aun3_indication->length = *pkbuf->data;
    size = sizeof(uint8_t) + aun3_indication->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*aun3_indication) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(aun3_indication, pkbuf->data - size, size);

    ogs_trace("  AUN3_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_aun3_indication(ogs_pkbuf_t *pkbuf, ogs_nas_aun3_indication_t *aun3_indication)
{
    int size = aun3_indication->length + sizeof(aun3_indication->length);
    ogs_nas_aun3_indication_t target;

    if (sizeof(ogs_nas_aun3_indication_t) < size) {
       ogs_error("AUN3_INDICATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, aun3_indication, sizeof(ogs_nas_aun3_indication_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUN3_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.105 Feature authorization indication
 * O TLV 3-257 */
int ogs_nas_5gs_decode_feature_authorization_indication(ogs_nas_feature_authorization_indication_t *feature_authorization_indication, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    feature_authorization_indication->length = *pkbuf->data;
    size = sizeof(uint8_t) + feature_authorization_indication->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*feature_authorization_indication) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(feature_authorization_indication, pkbuf->data - size, size);

    ogs_trace("  FEATURE_AUTHORIZATION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_feature_authorization_indication(ogs_pkbuf_t *pkbuf, ogs_nas_feature_authorization_indication_t *feature_authorization_indication)
{
    int size = feature_authorization_indication->length + sizeof(feature_authorization_indication->length);
    ogs_nas_feature_authorization_indication_t target;

    if (sizeof(ogs_nas_feature_authorization_indication_t) < size) {
       ogs_error("FEATURE_AUTHORIZATION_INDICATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, feature_authorization_indication, sizeof(ogs_nas_feature_authorization_indication_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  FEATURE_AUTHORIZATION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.106 Payload container information
 * O TV 1 */
int ogs_nas_5gs_decode_payload_container_information(ogs_nas_payload_container_information_t *payload_container_information, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_payload_container_information_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(payload_container_information, pkbuf->data - size, size);

    ogs_trace("  PAYLOAD_CONTAINER_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_payload_container_information(ogs_pkbuf_t *pkbuf, ogs_nas_payload_container_information_t *payload_container_information)
{
    int size = sizeof(ogs_nas_payload_container_information_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, payload_container_information, size);

    ogs_trace("  PAYLOAD_CONTAINER_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.107 AUN3 device security key
 * O TLV 36-n */
int ogs_nas_5gs_decode_aun3_device_security_key(ogs_nas_aun3_device_security_key_t *aun3_device_security_key, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    aun3_device_security_key->length = *pkbuf->data;
    size = sizeof(uint8_t) + aun3_device_security_key->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*aun3_device_security_key) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(aun3_device_security_key, pkbuf->data - size, size);

    ogs_trace("  AUN3_DEVICE_SECURITY_KEY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_aun3_device_security_key(ogs_pkbuf_t *pkbuf, ogs_nas_aun3_device_security_key_t *aun3_device_security_key)
{
    int size = aun3_device_security_key->length + sizeof(aun3_device_security_key->length);
    ogs_nas_aun3_device_security_key_t target;

    if (sizeof(ogs_nas_aun3_device_security_key_t) < size) {
       ogs_error("AUN3_DEVICE_SECURITY_KEY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, aun3_device_security_key, sizeof(ogs_nas_aun3_device_security_key_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUN3_DEVICE_SECURITY_KEY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.108 On-demand NSSAI
 * O TLV 5-210 */
int ogs_nas_5gs_decode_on_demand_nssai(ogs_nas_on_demand_nssai_t *on_demand_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    on_demand_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + on_demand_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*on_demand_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(on_demand_nssai, pkbuf->data - size, size);

    ogs_trace("  ON_DEMAND_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_on_demand_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_on_demand_nssai_t *on_demand_nssai)
{
    int size = on_demand_nssai->length + sizeof(on_demand_nssai->length);
    ogs_nas_on_demand_nssai_t target;

    if (sizeof(ogs_nas_on_demand_nssai_t) < size) {
       ogs_error("ON_DEMAND_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, on_demand_nssai, sizeof(ogs_nas_on_demand_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ON_DEMAND_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.109 Extended 5GMM cause
 * O TLV 3 */
int ogs_nas_5gs_decode_extended_5gmm_cause(ogs_nas_extended_5gmm_cause_t *extended_gmm_cause, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    extended_gmm_cause->length = *pkbuf->data;
    size = sizeof(uint8_t) + extended_gmm_cause->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*extended_gmm_cause) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(extended_gmm_cause, pkbuf->data - size, size);

    ogs_trace("  EXTENDED_5GMM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_extended_5gmm_cause(ogs_pkbuf_t *pkbuf, ogs_nas_extended_5gmm_cause_t *extended_gmm_cause)
{
    int size = extended_gmm_cause->length + sizeof(extended_gmm_cause->length);
    ogs_nas_extended_5gmm_cause_t target;

    if (sizeof(ogs_nas_extended_5gmm_cause_t) < size) {
       ogs_error("EXTENDED_5GMM_CAUSE too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, extended_gmm_cause, sizeof(ogs_nas_extended_5gmm_cause_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EXTENDED_5GMM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.110 Access technology utilization control
 * O TLV 4-5 */
int ogs_nas_5gs_decode_access_technology_utilization_control(ogs_nas_access_technology_utilization_control_t *access_technology_utilization_control, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    access_technology_utilization_control->length = *pkbuf->data;
    size = sizeof(uint8_t) + access_technology_utilization_control->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*access_technology_utilization_control) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(access_technology_utilization_control, pkbuf->data - size, size);

    ogs_trace("  ACCESS_TECHNOLOGY_UTILIZATION_CONTROL - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_access_technology_utilization_control(ogs_pkbuf_t *pkbuf, ogs_nas_access_technology_utilization_control_t *access_technology_utilization_control)
{
    int size = access_technology_utilization_control->length + sizeof(access_technology_utilization_control->length);
    ogs_nas_access_technology_utilization_control_t target;

    if (sizeof(ogs_nas_access_technology_utilization_control_t) < size) {
       ogs_error("ACCESS_TECHNOLOGY_UTILIZATION_CONTROL too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, access_technology_utilization_control, sizeof(ogs_nas_access_technology_utilization_control_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ACCESS_TECHNOLOGY_UTILIZATION_CONTROL - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.111 LP-WUSPS assistance information
 * O TLV 3 */
int ogs_nas_5gs_decode_lp_wusps_assistance_information(ogs_nas_lp_wusps_assistance_information_t *lp_wusps_assistance_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    lp_wusps_assistance_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + lp_wusps_assistance_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*lp_wusps_assistance_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(lp_wusps_assistance_information, pkbuf->data - size, size);

    ogs_trace("  LP_WUSPS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_lp_wusps_assistance_information(ogs_pkbuf_t *pkbuf, ogs_nas_lp_wusps_assistance_information_t *lp_wusps_assistance_information)
{
    int size = lp_wusps_assistance_information->length + sizeof(lp_wusps_assistance_information->length);
    ogs_nas_lp_wusps_assistance_information_t target;

    if (sizeof(ogs_nas_lp_wusps_assistance_information_t) < size) {
       ogs_error("LP_WUSPS_ASSISTANCE_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, lp_wusps_assistance_information, sizeof(ogs_nas_lp_wusps_assistance_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  LP_WUSPS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.112 LP-WUS status
 * O TV 1 */
int ogs_nas_5gs_decode_lp_wus_status(ogs_nas_lp_wus_status_t *lp_wus_status, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_lp_wus_status_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(lp_wus_status, pkbuf->data - size, size);

    ogs_trace("  LP_WUS_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_lp_wus_status(ogs_pkbuf_t *pkbuf, ogs_nas_lp_wus_status_t *lp_wus_status)
{
    int size = sizeof(ogs_nas_lp_wus_status_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, lp_wus_status, size);

    ogs_trace("  LP_WUS_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.12 Additional 5G security information
 * O TLV 3 */
int ogs_nas_5gs_decode_additional_5g_security_information(ogs_nas_additional_5g_security_information_t *additional_security_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    additional_security_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + additional_security_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*additional_security_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(additional_security_information, pkbuf->data - size, size);

    ogs_trace("  ADDITIONAL_5G_SECURITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_additional_5g_security_information(ogs_pkbuf_t *pkbuf, ogs_nas_additional_5g_security_information_t *additional_security_information)
{
    int size = additional_security_information->length + sizeof(additional_security_information->length);
    ogs_nas_additional_5g_security_information_t target;

    if (sizeof(ogs_nas_additional_5g_security_information_t) < size) {
       ogs_error("ADDITIONAL_5G_SECURITY_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, additional_security_information, sizeof(ogs_nas_additional_5g_security_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ADDITIONAL_5G_SECURITY_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.12A Additional information requested
 * O TLV 3 */
int ogs_nas_5gs_decode_additional_information_requested(ogs_nas_additional_information_requested_t *additional_information_requested, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    additional_information_requested->length = *pkbuf->data;
    size = sizeof(uint8_t) + additional_information_requested->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*additional_information_requested) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(additional_information_requested, pkbuf->data - size, size);

    ogs_trace("  ADDITIONAL_INFORMATION_REQUESTED - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_additional_information_requested(ogs_pkbuf_t *pkbuf, ogs_nas_additional_information_requested_t *additional_information_requested)
{
    int size = additional_information_requested->length + sizeof(additional_information_requested->length);
    ogs_nas_additional_information_requested_t target;

    if (sizeof(ogs_nas_additional_information_requested_t) < size) {
       ogs_error("ADDITIONAL_INFORMATION_REQUESTED too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, additional_information_requested, sizeof(ogs_nas_additional_information_requested_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ADDITIONAL_INFORMATION_REQUESTED - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.13 Allowed PDU session status
 * O TLV 4-34 */
int ogs_nas_5gs_decode_allowed_pdu_session_status(ogs_nas_allowed_pdu_session_status_t *allowed_pdu_session_status, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    allowed_pdu_session_status->length = *pkbuf->data;
    size = sizeof(uint8_t) + allowed_pdu_session_status->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*allowed_pdu_session_status) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(allowed_pdu_session_status, pkbuf->data - size, size);

    allowed_pdu_session_status->psi = be16toh(allowed_pdu_session_status->psi);

    ogs_trace("  ALLOWED_PDU_SESSION_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_allowed_pdu_session_status(ogs_pkbuf_t *pkbuf, ogs_nas_allowed_pdu_session_status_t *allowed_pdu_session_status)
{
    int size = allowed_pdu_session_status->length + sizeof(allowed_pdu_session_status->length);
    ogs_nas_allowed_pdu_session_status_t target;

    if (sizeof(ogs_nas_allowed_pdu_session_status_t) < size) {
       ogs_error("ALLOWED_PDU_SESSION_STATUS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, allowed_pdu_session_status, sizeof(ogs_nas_allowed_pdu_session_status_t));
    target.psi = htobe16(allowed_pdu_session_status->psi);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ALLOWED_PDU_SESSION_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.14 Authentication failure parameter
 * O TLV 16 */
int ogs_nas_5gs_decode_authentication_failure_parameter(ogs_nas_authentication_failure_parameter_t *authentication_failure_parameter, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    authentication_failure_parameter->length = *pkbuf->data;
    size = sizeof(uint8_t) + authentication_failure_parameter->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*authentication_failure_parameter) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(authentication_failure_parameter, pkbuf->data - size, size);

    ogs_trace("  AUTHENTICATION_FAILURE_PARAMETER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_authentication_failure_parameter(ogs_pkbuf_t *pkbuf, ogs_nas_authentication_failure_parameter_t *authentication_failure_parameter)
{
    int size = authentication_failure_parameter->length + sizeof(authentication_failure_parameter->length);
    ogs_nas_authentication_failure_parameter_t target;

    if (sizeof(ogs_nas_authentication_failure_parameter_t) < size) {
       ogs_error("AUTHENTICATION_FAILURE_PARAMETER too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, authentication_failure_parameter, sizeof(ogs_nas_authentication_failure_parameter_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUTHENTICATION_FAILURE_PARAMETER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.15 Authentication parameter AUTN
 * O TLV 18 */
int ogs_nas_5gs_decode_authentication_parameter_autn(ogs_nas_authentication_parameter_autn_t *authentication_parameter_autn, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    authentication_parameter_autn->length = *pkbuf->data;
    size = sizeof(uint8_t) + authentication_parameter_autn->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*authentication_parameter_autn) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(authentication_parameter_autn, pkbuf->data - size, size);

    ogs_trace("  AUTHENTICATION_PARAMETER_AUTN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_authentication_parameter_autn(ogs_pkbuf_t *pkbuf, ogs_nas_authentication_parameter_autn_t *authentication_parameter_autn)
{
    int size = authentication_parameter_autn->length + sizeof(authentication_parameter_autn->length);
    ogs_nas_authentication_parameter_autn_t target;

    if (sizeof(ogs_nas_authentication_parameter_autn_t) < size) {
       ogs_error("AUTHENTICATION_PARAMETER_AUTN too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, authentication_parameter_autn, sizeof(ogs_nas_authentication_parameter_autn_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUTHENTICATION_PARAMETER_AUTN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.16 Authentication parameter RAND
 * O TV 17 */
int ogs_nas_5gs_decode_authentication_parameter_rand(ogs_nas_authentication_parameter_rand_t *authentication_parameter_rand, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_authentication_parameter_rand_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(authentication_parameter_rand, pkbuf->data - size, size);

    ogs_trace("  AUTHENTICATION_PARAMETER_RAND - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_authentication_parameter_rand(ogs_pkbuf_t *pkbuf, ogs_nas_authentication_parameter_rand_t *authentication_parameter_rand)
{
    int size = sizeof(ogs_nas_authentication_parameter_rand_t);
    ogs_nas_authentication_parameter_rand_t target;

    memcpy(&target, authentication_parameter_rand, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUTHENTICATION_PARAMETER_RAND - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.17 Authentication response parameter
 * O TLV 18 */
int ogs_nas_5gs_decode_authentication_response_parameter(ogs_nas_authentication_response_parameter_t *authentication_response_parameter, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    authentication_response_parameter->length = *pkbuf->data;
    size = sizeof(uint8_t) + authentication_response_parameter->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*authentication_response_parameter) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(authentication_response_parameter, pkbuf->data - size, size);

    ogs_trace("  AUTHENTICATION_RESPONSE_PARAMETER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_authentication_response_parameter(ogs_pkbuf_t *pkbuf, ogs_nas_authentication_response_parameter_t *authentication_response_parameter)
{
    int size = authentication_response_parameter->length + sizeof(authentication_response_parameter->length);
    ogs_nas_authentication_response_parameter_t target;

    if (sizeof(ogs_nas_authentication_response_parameter_t) < size) {
       ogs_error("AUTHENTICATION_RESPONSE_PARAMETER too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, authentication_response_parameter, sizeof(ogs_nas_authentication_response_parameter_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  AUTHENTICATION_RESPONSE_PARAMETER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.18 Configuration update indication
 * O TV 1 */
int ogs_nas_5gs_decode_configuration_update_indication(ogs_nas_configuration_update_indication_t *configuration_update_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_configuration_update_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(configuration_update_indication, pkbuf->data - size, size);

    ogs_trace("  CONFIGURATION_UPDATE_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_configuration_update_indication(ogs_pkbuf_t *pkbuf, ogs_nas_configuration_update_indication_t *configuration_update_indication)
{
    int size = sizeof(ogs_nas_configuration_update_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, configuration_update_indication, size);

    ogs_trace("  CONFIGURATION_UPDATE_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.18A CAG information list
 * O TLV-E 3-n */
int ogs_nas_5gs_decode_cag_information_list(ogs_nas_cag_information_list_t *cag_information_list, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    cag_information_list->length = be16toh(len_be);
    cag_information_list->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + cag_information_list->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  CAG_INFORMATION_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)cag_information_list->buffer, cag_information_list->length);

    return size;
}

int ogs_nas_5gs_encode_cag_information_list(ogs_pkbuf_t *pkbuf, ogs_nas_cag_information_list_t *cag_information_list)
{
    int size = 0;
    uint16_t target;

    ogs_assert(cag_information_list);
    ogs_assert(cag_information_list->buffer);

    size = sizeof(target) + cag_information_list->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(cag_information_list->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - cag_information_list->length, cag_information_list->buffer, cag_information_list->length);

    ogs_trace("  CAG_INFORMATION_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, cag_information_list->buffer, cag_information_list->length);

    return size;
}

/* 9.11.3.18C Ciphering key data
 * O TLV-E 34-n */
int ogs_nas_5gs_decode_ciphering_key_data(ogs_nas_ciphering_key_data_t *ciphering_key_data, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    ciphering_key_data->length = be16toh(len_be);
    ciphering_key_data->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + ciphering_key_data->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  CIPHERING_KEY_DATA - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)ciphering_key_data->buffer, ciphering_key_data->length);

    return size;
}

int ogs_nas_5gs_encode_ciphering_key_data(ogs_pkbuf_t *pkbuf, ogs_nas_ciphering_key_data_t *ciphering_key_data)
{
    int size = 0;
    uint16_t target;

    ogs_assert(ciphering_key_data);
    ogs_assert(ciphering_key_data->buffer);

    size = sizeof(target) + ciphering_key_data->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(ciphering_key_data->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - ciphering_key_data->length, ciphering_key_data->buffer, ciphering_key_data->length);

    ogs_trace("  CIPHERING_KEY_DATA - ");
    ogs_log_hexdump(OGS_LOG_TRACE, ciphering_key_data->buffer, ciphering_key_data->length);

    return size;
}

/* 9.11.3.19 Daylight saving time
 * O TLV 3 */
int ogs_nas_5gs_decode_daylight_saving_time(ogs_nas_daylight_saving_time_t *daylight_saving_time, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    daylight_saving_time->length = *pkbuf->data;
    size = sizeof(uint8_t) + daylight_saving_time->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*daylight_saving_time) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(daylight_saving_time, pkbuf->data - size, size);

    ogs_trace("  DAYLIGHT_SAVING_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_daylight_saving_time(ogs_pkbuf_t *pkbuf, ogs_nas_daylight_saving_time_t *daylight_saving_time)
{
    int size = daylight_saving_time->length + sizeof(daylight_saving_time->length);
    ogs_nas_daylight_saving_time_t target;

    if (sizeof(ogs_nas_daylight_saving_time_t) < size) {
       ogs_error("DAYLIGHT_SAVING_TIME too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, daylight_saving_time, sizeof(ogs_nas_daylight_saving_time_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  DAYLIGHT_SAVING_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.2 5GMM cause
 * M V 1 */
int ogs_nas_5gs_decode_5gmm_cause(ogs_nas_5gmm_cause_t *gmm_cause, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_5gmm_cause_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(gmm_cause, pkbuf->data - size, size);

    ogs_trace("  5GMM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gmm_cause(ogs_pkbuf_t *pkbuf, ogs_nas_5gmm_cause_t *gmm_cause)
{
    int size = sizeof(ogs_nas_5gmm_cause_t);
    ogs_nas_5gmm_cause_t target;

    memcpy(&target, gmm_cause, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GMM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.20 De-registration type
 * M V 1/2 */
int ogs_nas_5gs_decode_de_registration_type(ogs_nas_de_registration_type_t *de_registration_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_de_registration_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(de_registration_type, pkbuf->data - size, size);

    ogs_trace("  DE_REGISTRATION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_de_registration_type(ogs_pkbuf_t *pkbuf, ogs_nas_de_registration_type_t *de_registration_type)
{
    int size = sizeof(ogs_nas_de_registration_type_t);
    ogs_nas_de_registration_type_t target;

    memcpy(&target, de_registration_type, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  DE_REGISTRATION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.23 Emergency number list
 * O TLV 5-50 */
int ogs_nas_5gs_decode_emergency_number_list(ogs_nas_emergency_number_list_t *emergency_number_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    emergency_number_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + emergency_number_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*emergency_number_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(emergency_number_list, pkbuf->data - size, size);

    ogs_trace("  EMERGENCY_NUMBER_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_emergency_number_list(ogs_pkbuf_t *pkbuf, ogs_nas_emergency_number_list_t *emergency_number_list)
{
    int size = emergency_number_list->length + sizeof(emergency_number_list->length);
    ogs_nas_emergency_number_list_t target;

    if (sizeof(ogs_nas_emergency_number_list_t) < size) {
       ogs_error("EMERGENCY_NUMBER_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, emergency_number_list, sizeof(ogs_nas_emergency_number_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EMERGENCY_NUMBER_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.23A EPS bearer context status
 * O TLV 4 */
int ogs_nas_5gs_decode_eps_bearer_context_status(ogs_nas_eps_bearer_context_status_t *eps_bearer_context_status, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    eps_bearer_context_status->length = *pkbuf->data;
    size = sizeof(uint8_t) + eps_bearer_context_status->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*eps_bearer_context_status) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(eps_bearer_context_status, pkbuf->data - size, size);

    ogs_trace("  EPS_BEARER_CONTEXT_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_eps_bearer_context_status(ogs_pkbuf_t *pkbuf, ogs_nas_eps_bearer_context_status_t *eps_bearer_context_status)
{
    int size = eps_bearer_context_status->length + sizeof(eps_bearer_context_status->length);
    ogs_nas_eps_bearer_context_status_t target;

    if (sizeof(ogs_nas_eps_bearer_context_status_t) < size) {
       ogs_error("EPS_BEARER_CONTEXT_STATUS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, eps_bearer_context_status, sizeof(ogs_nas_eps_bearer_context_status_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EPS_BEARER_CONTEXT_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.24 EPS NAS message container
 * O TLV-E 4-n */
int ogs_nas_5gs_decode_eps_nas_message_container(ogs_nas_eps_nas_message_container_t *eps_nas_message_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    eps_nas_message_container->length = be16toh(len_be);
    eps_nas_message_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + eps_nas_message_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EPS_NAS_MESSAGE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)eps_nas_message_container->buffer, eps_nas_message_container->length);

    return size;
}

int ogs_nas_5gs_encode_eps_nas_message_container(ogs_pkbuf_t *pkbuf, ogs_nas_eps_nas_message_container_t *eps_nas_message_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(eps_nas_message_container);
    ogs_assert(eps_nas_message_container->buffer);

    size = sizeof(target) + eps_nas_message_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(eps_nas_message_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - eps_nas_message_container->length, eps_nas_message_container->buffer, eps_nas_message_container->length);

    ogs_trace("  EPS_NAS_MESSAGE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, eps_nas_message_container->buffer, eps_nas_message_container->length);

    return size;
}

/* 9.11.3.25 EPS NAS security algorithms
 * O TV 2 */
int ogs_nas_5gs_decode_eps_nas_security_algorithms(ogs_nas_eps_nas_security_algorithms_t *eps_nas_security_algorithms, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_eps_nas_security_algorithms_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(eps_nas_security_algorithms, pkbuf->data - size, size);

    ogs_trace("  EPS_NAS_SECURITY_ALGORITHMS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_eps_nas_security_algorithms(ogs_pkbuf_t *pkbuf, ogs_nas_eps_nas_security_algorithms_t *eps_nas_security_algorithms)
{
    int size = sizeof(ogs_nas_eps_nas_security_algorithms_t);
    ogs_nas_eps_nas_security_algorithms_t target;

    memcpy(&target, eps_nas_security_algorithms, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EPS_NAS_SECURITY_ALGORITHMS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.26 Extended emergency number list
 * O TLV-E 7-65538 */
int ogs_nas_5gs_decode_extended_emergency_number_list(ogs_nas_extended_emergency_number_list_t *extended_emergency_number_list, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    extended_emergency_number_list->length = be16toh(len_be);
    extended_emergency_number_list->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + extended_emergency_number_list->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EXTENDED_EMERGENCY_NUMBER_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)extended_emergency_number_list->buffer, extended_emergency_number_list->length);

    return size;
}

int ogs_nas_5gs_encode_extended_emergency_number_list(ogs_pkbuf_t *pkbuf, ogs_nas_extended_emergency_number_list_t *extended_emergency_number_list)
{
    int size = 0;
    uint16_t target;

    ogs_assert(extended_emergency_number_list);
    ogs_assert(extended_emergency_number_list->buffer);

    size = sizeof(target) + extended_emergency_number_list->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(extended_emergency_number_list->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - extended_emergency_number_list->length, extended_emergency_number_list->buffer, extended_emergency_number_list->length);

    ogs_trace("  EXTENDED_EMERGENCY_NUMBER_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, extended_emergency_number_list->buffer, extended_emergency_number_list->length);

    return size;
}

/* 9.11.3.26A Extended DRX parameters
 * O TLV 3-4 */
int ogs_nas_5gs_decode_extended_drx_parameters(ogs_nas_extended_drx_parameters_t *extended_drx_parameters, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    extended_drx_parameters->length = *pkbuf->data;
    size = sizeof(uint8_t) + extended_drx_parameters->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*extended_drx_parameters) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(extended_drx_parameters, pkbuf->data - size, size);

    ogs_trace("  EXTENDED_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_extended_drx_parameters(ogs_pkbuf_t *pkbuf, ogs_nas_extended_drx_parameters_t *extended_drx_parameters)
{
    int size = extended_drx_parameters->length + sizeof(extended_drx_parameters->length);
    ogs_nas_extended_drx_parameters_t target;

    if (sizeof(ogs_nas_extended_drx_parameters_t) < size) {
       ogs_error("EXTENDED_DRX_PARAMETERS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, extended_drx_parameters, sizeof(ogs_nas_extended_drx_parameters_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EXTENDED_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.28 IMEISV request
 * O TV 1 */
int ogs_nas_5gs_decode_imeisv_request(ogs_nas_imeisv_request_t *imeisv_request, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_imeisv_request_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(imeisv_request, pkbuf->data - size, size);

    ogs_trace("  IMEISV_REQUEST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_imeisv_request(ogs_pkbuf_t *pkbuf, ogs_nas_imeisv_request_t *imeisv_request)
{
    int size = sizeof(ogs_nas_imeisv_request_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, imeisv_request, size);

    ogs_trace("  IMEISV_REQUEST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.29 LADN indication
 * O TLV-E 3-811 */
int ogs_nas_5gs_decode_ladn_indication(ogs_nas_ladn_indication_t *ladn_indication, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    ladn_indication->length = be16toh(len_be);
    ladn_indication->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + ladn_indication->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  LADN_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)ladn_indication->buffer, ladn_indication->length);

    return size;
}

int ogs_nas_5gs_encode_ladn_indication(ogs_pkbuf_t *pkbuf, ogs_nas_ladn_indication_t *ladn_indication)
{
    int size = 0;
    uint16_t target;

    ogs_assert(ladn_indication);
    ogs_assert(ladn_indication->buffer);

    size = sizeof(target) + ladn_indication->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(ladn_indication->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - ladn_indication->length, ladn_indication->buffer, ladn_indication->length);

    ogs_trace("  LADN_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, ladn_indication->buffer, ladn_indication->length);

    return size;
}

/* 9.11.3.2A 5GS DRX parameters
 * O TLV 3 */
int ogs_nas_5gs_decode_5gs_drx_parameters(ogs_nas_5gs_drx_parameters_t *drx_parameters, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    drx_parameters->length = *pkbuf->data;
    size = sizeof(uint8_t) + drx_parameters->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*drx_parameters) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(drx_parameters, pkbuf->data - size, size);

    ogs_trace("  5GS_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_drx_parameters(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_drx_parameters_t *drx_parameters)
{
    int size = drx_parameters->length + sizeof(drx_parameters->length);
    ogs_nas_5gs_drx_parameters_t target;

    if (sizeof(ogs_nas_5gs_drx_parameters_t) < size) {
       ogs_error("5GS_DRX_PARAMETERS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, drx_parameters, sizeof(ogs_nas_5gs_drx_parameters_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.3 5GS identity type
 * M V 1/2 */
int ogs_nas_5gs_decode_5gs_identity_type(ogs_nas_5gs_identity_type_t *identity_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_5gs_identity_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(identity_type, pkbuf->data - size, size);

    ogs_trace("  5GS_IDENTITY_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_identity_type(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_identity_type_t *identity_type)
{
    int size = sizeof(ogs_nas_5gs_identity_type_t);
    ogs_nas_5gs_identity_type_t target;

    memcpy(&target, identity_type, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_IDENTITY_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.30 LADN information
 * O TLV-E 13-1715 */
int ogs_nas_5gs_decode_ladn_information(ogs_nas_ladn_information_t *ladn_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    ladn_information->length = be16toh(len_be);
    ladn_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + ladn_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  LADN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)ladn_information->buffer, ladn_information->length);

    return size;
}

int ogs_nas_5gs_encode_ladn_information(ogs_pkbuf_t *pkbuf, ogs_nas_ladn_information_t *ladn_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(ladn_information);
    ogs_assert(ladn_information->buffer);

    size = sizeof(target) + ladn_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(ladn_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - ladn_information->length, ladn_information->buffer, ladn_information->length);

    ogs_trace("  LADN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, ladn_information->buffer, ladn_information->length);

    return size;
}

/* 9.11.3.31 MICO indication
 * O TV 1 */
int ogs_nas_5gs_decode_mico_indication(ogs_nas_mico_indication_t *mico_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_mico_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(mico_indication, pkbuf->data - size, size);

    ogs_trace("  MICO_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_mico_indication(ogs_pkbuf_t *pkbuf, ogs_nas_mico_indication_t *mico_indication)
{
    int size = sizeof(ogs_nas_mico_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, mico_indication, size);

    ogs_trace("  MICO_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.31A MA PDU session information
 * O TV 1 */
int ogs_nas_5gs_decode_ma_pdu_session_information(ogs_nas_ma_pdu_session_information_t *ma_pdu_session_information, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_ma_pdu_session_information_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(ma_pdu_session_information, pkbuf->data - size, size);

    ogs_trace("  MA_PDU_SESSION_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ma_pdu_session_information(ogs_pkbuf_t *pkbuf, ogs_nas_ma_pdu_session_information_t *ma_pdu_session_information)
{
    int size = sizeof(ogs_nas_ma_pdu_session_information_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, ma_pdu_session_information, size);

    ogs_trace("  MA_PDU_SESSION_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.31B Mapped NSSAI
 * O TLV 3-42 */
int ogs_nas_5gs_decode_mapped_nssai(ogs_nas_mapped_nssai_t *mapped_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    mapped_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + mapped_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*mapped_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(mapped_nssai, pkbuf->data - size, size);

    ogs_trace("  MAPPED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_mapped_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_mapped_nssai_t *mapped_nssai)
{
    int size = mapped_nssai->length + sizeof(mapped_nssai->length);
    ogs_nas_mapped_nssai_t target;

    if (sizeof(ogs_nas_mapped_nssai_t) < size) {
       ogs_error("MAPPED_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, mapped_nssai, sizeof(ogs_nas_mapped_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  MAPPED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.31C Mobile station classmark 2
 * O TLV 5 */
int ogs_nas_5gs_decode_mobile_station_classmark_2(ogs_nas_mobile_station_classmark_2_t *mobile_station_classmark_2, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    mobile_station_classmark_2->length = *pkbuf->data;
    size = sizeof(uint8_t) + mobile_station_classmark_2->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*mobile_station_classmark_2) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(mobile_station_classmark_2, pkbuf->data - size, size);

    ogs_trace("  MOBILE_STATION_CLASSMARK_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_mobile_station_classmark_2(ogs_pkbuf_t *pkbuf, ogs_nas_mobile_station_classmark_2_t *mobile_station_classmark_2)
{
    int size = mobile_station_classmark_2->length + sizeof(mobile_station_classmark_2->length);
    ogs_nas_mobile_station_classmark_2_t target;

    if (sizeof(ogs_nas_mobile_station_classmark_2_t) < size) {
       ogs_error("MOBILE_STATION_CLASSMARK_2 too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, mobile_station_classmark_2, sizeof(ogs_nas_mobile_station_classmark_2_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  MOBILE_STATION_CLASSMARK_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.32 key set identifier
 * O TV 1 */
int ogs_nas_5gs_decode_key_set_identifier(ogs_nas_key_set_identifier_t *key_set_identifier, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_key_set_identifier_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(key_set_identifier, pkbuf->data - size, size);

    ogs_trace("  KEY_SET_IDENTIFIER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_key_set_identifier(ogs_pkbuf_t *pkbuf, ogs_nas_key_set_identifier_t *key_set_identifier)
{
    int size = sizeof(ogs_nas_key_set_identifier_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, key_set_identifier, size);

    ogs_trace("  KEY_SET_IDENTIFIER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.33 message container
 * O TLV-E 4-n */
int ogs_nas_5gs_decode_message_container(ogs_nas_message_container_t *message_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    message_container->length = be16toh(len_be);
    message_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + message_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  MESSAGE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)message_container->buffer, message_container->length);

    return size;
}

int ogs_nas_5gs_encode_message_container(ogs_pkbuf_t *pkbuf, ogs_nas_message_container_t *message_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(message_container);
    ogs_assert(message_container->buffer);

    size = sizeof(target) + message_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(message_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - message_container->length, message_container->buffer, message_container->length);

    ogs_trace("  MESSAGE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, message_container->buffer, message_container->length);

    return size;
}

/* 9.11.3.34 security algorithms
 * M V 1 */
int ogs_nas_5gs_decode_security_algorithms(ogs_nas_security_algorithms_t *security_algorithms, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_security_algorithms_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(security_algorithms, pkbuf->data - size, size);

    ogs_trace("  SECURITY_ALGORITHMS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_security_algorithms(ogs_pkbuf_t *pkbuf, ogs_nas_security_algorithms_t *security_algorithms)
{
    int size = sizeof(ogs_nas_security_algorithms_t);
    ogs_nas_security_algorithms_t target;

    memcpy(&target, security_algorithms, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SECURITY_ALGORITHMS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.35 Network name
 * O TLV 3-n */
int ogs_nas_5gs_decode_network_name(ogs_nas_network_name_t *network_name, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    network_name->length = *pkbuf->data;
    size = sizeof(uint8_t) + network_name->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*network_name) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(network_name, pkbuf->data - size, size);

    ogs_trace("  NETWORK_NAME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_network_name(ogs_pkbuf_t *pkbuf, ogs_nas_network_name_t *network_name)
{
    int size = network_name->length + sizeof(network_name->length);
    ogs_nas_network_name_t target;

    if (sizeof(ogs_nas_network_name_t) < size) {
       ogs_error("NETWORK_NAME too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, network_name, sizeof(ogs_nas_network_name_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NETWORK_NAME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.36 Network slicing indication
 * O TV 1 */
int ogs_nas_5gs_decode_network_slicing_indication(ogs_nas_network_slicing_indication_t *network_slicing_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_network_slicing_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(network_slicing_indication, pkbuf->data - size, size);

    ogs_trace("  NETWORK_SLICING_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_network_slicing_indication(ogs_pkbuf_t *pkbuf, ogs_nas_network_slicing_indication_t *network_slicing_indication)
{
    int size = sizeof(ogs_nas_network_slicing_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, network_slicing_indication, size);

    ogs_trace("  NETWORK_SLICING_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.36A Non-3GPP NW provided policies
 * O TV 1 */
int ogs_nas_5gs_decode_non_3gpp_nw_provided_policies(ogs_nas_non_3gpp_nw_provided_policies_t *non_3gpp_nw_provided_policies, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_non_3gpp_nw_provided_policies_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(non_3gpp_nw_provided_policies, pkbuf->data - size, size);

    ogs_trace("  NON_3GPP_NW_PROVIDED_POLICIES - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_non_3gpp_nw_provided_policies(ogs_pkbuf_t *pkbuf, ogs_nas_non_3gpp_nw_provided_policies_t *non_3gpp_nw_provided_policies)
{
    int size = sizeof(ogs_nas_non_3gpp_nw_provided_policies_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, non_3gpp_nw_provided_policies, size);

    ogs_trace("  NON_3GPP_NW_PROVIDED_POLICIES - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.37 NSSAI
 * O TLV 4-74 */
int ogs_nas_5gs_decode_nssai(ogs_nas_nssai_t *nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(nssai, pkbuf->data - size, size);

    ogs_trace("  NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_nssai_t *nssai)
{
    int size = nssai->length + sizeof(nssai->length);
    ogs_nas_nssai_t target;

    if (sizeof(ogs_nas_nssai_t) < size) {
       ogs_error("NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, nssai, sizeof(ogs_nas_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.37A NSSAI inclusion mode
 * O TV 1 */
int ogs_nas_5gs_decode_nssai_inclusion_mode(ogs_nas_nssai_inclusion_mode_t *nssai_inclusion_mode, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_nssai_inclusion_mode_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(nssai_inclusion_mode, pkbuf->data - size, size);

    ogs_trace("  NSSAI_INCLUSION_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_nssai_inclusion_mode(ogs_pkbuf_t *pkbuf, ogs_nas_nssai_inclusion_mode_t *nssai_inclusion_mode)
{
    int size = sizeof(ogs_nas_nssai_inclusion_mode_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, nssai_inclusion_mode, size);

    ogs_trace("  NSSAI_INCLUSION_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.38 Operator-defined access category definitions
 * O TLV-E 3-8323 */
int ogs_nas_5gs_decode_operator_defined_access_category_definitions(ogs_nas_operator_defined_access_category_definitions_t *operator_defined_access_category_definitions, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    operator_defined_access_category_definitions->length = be16toh(len_be);
    operator_defined_access_category_definitions->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + operator_defined_access_category_definitions->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)operator_defined_access_category_definitions->buffer, operator_defined_access_category_definitions->length);

    return size;
}

int ogs_nas_5gs_encode_operator_defined_access_category_definitions(ogs_pkbuf_t *pkbuf, ogs_nas_operator_defined_access_category_definitions_t *operator_defined_access_category_definitions)
{
    int size = 0;
    uint16_t target;

    ogs_assert(operator_defined_access_category_definitions);
    ogs_assert(operator_defined_access_category_definitions->buffer);

    size = sizeof(target) + operator_defined_access_category_definitions->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(operator_defined_access_category_definitions->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - operator_defined_access_category_definitions->length, operator_defined_access_category_definitions->buffer, operator_defined_access_category_definitions->length);

    ogs_trace("  OPERATOR_DEFINED_ACCESS_CATEGORY_DEFINITIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, operator_defined_access_category_definitions->buffer, operator_defined_access_category_definitions->length);

    return size;
}

/* 9.11.3.39 Payload container
 * O TLV-E 4-65538 */
int ogs_nas_5gs_decode_payload_container(ogs_nas_payload_container_t *payload_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    payload_container->length = be16toh(len_be);
    payload_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + payload_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  PAYLOAD_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)payload_container->buffer, payload_container->length);

    return size;
}

int ogs_nas_5gs_encode_payload_container(ogs_pkbuf_t *pkbuf, ogs_nas_payload_container_t *payload_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(payload_container);
    ogs_assert(payload_container->buffer);

    size = sizeof(target) + payload_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(payload_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - payload_container->length, payload_container->buffer, payload_container->length);

    ogs_trace("  PAYLOAD_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, payload_container->buffer, payload_container->length);

    return size;
}

/* 9.11.3.4 5GS mobile identity
 * M LV-E 6-n */
int ogs_nas_5gs_decode_5gs_mobile_identity(ogs_nas_5gs_mobile_identity_t *mobile_identity, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    mobile_identity->length = be16toh(len_be);
    mobile_identity->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + mobile_identity->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  5GS_MOBILE_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)mobile_identity->buffer, mobile_identity->length);

    return size;
}

int ogs_nas_5gs_encode_5gs_mobile_identity(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_mobile_identity_t *mobile_identity)
{
    int size = 0;
    uint16_t target;

    ogs_assert(mobile_identity);
    ogs_assert(mobile_identity->buffer);

    size = sizeof(target) + mobile_identity->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(mobile_identity->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - mobile_identity->length, mobile_identity->buffer, mobile_identity->length);

    ogs_trace("  5GS_MOBILE_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, mobile_identity->buffer, mobile_identity->length);

    return size;
}

/* 9.11.3.40 Payload container type
 * O TV 1 */
int ogs_nas_5gs_decode_payload_container_type(ogs_nas_payload_container_type_t *payload_container_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_payload_container_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(payload_container_type, pkbuf->data - size, size);

    ogs_trace("  PAYLOAD_CONTAINER_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_payload_container_type(ogs_pkbuf_t *pkbuf, ogs_nas_payload_container_type_t *payload_container_type)
{
    int size = sizeof(ogs_nas_payload_container_type_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, payload_container_type, size);

    ogs_trace("  PAYLOAD_CONTAINER_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.41 PDU session identity 2
 * C TV 2 */
int ogs_nas_5gs_decode_pdu_session_identity_2(ogs_nas_pdu_session_identity_2_t *pdu_session_identity_2, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_pdu_session_identity_2_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(pdu_session_identity_2, pkbuf->data - size, size);

    ogs_trace("  PDU_SESSION_IDENTITY_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_identity_2(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_identity_2_t *pdu_session_identity_2)
{
    int size = sizeof(ogs_nas_pdu_session_identity_2_t);
    ogs_nas_pdu_session_identity_2_t target;

    memcpy(&target, pdu_session_identity_2, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PDU_SESSION_IDENTITY_2 - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.42 PDU session reactivation result
 * O TLV 4-34 */
int ogs_nas_5gs_decode_pdu_session_reactivation_result(ogs_nas_pdu_session_reactivation_result_t *pdu_session_reactivation_result, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    pdu_session_reactivation_result->length = *pkbuf->data;
    size = sizeof(uint8_t) + pdu_session_reactivation_result->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*pdu_session_reactivation_result) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(pdu_session_reactivation_result, pkbuf->data - size, size);

    pdu_session_reactivation_result->psi = be16toh(pdu_session_reactivation_result->psi);

    ogs_trace("  PDU_SESSION_REACTIVATION_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_reactivation_result(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_reactivation_result_t *pdu_session_reactivation_result)
{
    int size = pdu_session_reactivation_result->length + sizeof(pdu_session_reactivation_result->length);
    ogs_nas_pdu_session_reactivation_result_t target;

    if (sizeof(ogs_nas_pdu_session_reactivation_result_t) < size) {
       ogs_error("PDU_SESSION_REACTIVATION_RESULT too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, pdu_session_reactivation_result, sizeof(ogs_nas_pdu_session_reactivation_result_t));
    target.psi = htobe16(pdu_session_reactivation_result->psi);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PDU_SESSION_REACTIVATION_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.43 PDU session reactivation result error cause
 * O TLV-E 5-515 */
int ogs_nas_5gs_decode_pdu_session_reactivation_result_error_cause(ogs_nas_pdu_session_reactivation_result_error_cause_t *pdu_session_reactivation_result_error_cause, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    pdu_session_reactivation_result_error_cause->length = be16toh(len_be);
    pdu_session_reactivation_result_error_cause->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + pdu_session_reactivation_result_error_cause->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)pdu_session_reactivation_result_error_cause->buffer, pdu_session_reactivation_result_error_cause->length);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_reactivation_result_error_cause(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_reactivation_result_error_cause_t *pdu_session_reactivation_result_error_cause)
{
    int size = 0;
    uint16_t target;

    ogs_assert(pdu_session_reactivation_result_error_cause);
    ogs_assert(pdu_session_reactivation_result_error_cause->buffer);

    size = sizeof(target) + pdu_session_reactivation_result_error_cause->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(pdu_session_reactivation_result_error_cause->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - pdu_session_reactivation_result_error_cause->length, pdu_session_reactivation_result_error_cause->buffer, pdu_session_reactivation_result_error_cause->length);

    ogs_trace("  PDU_SESSION_REACTIVATION_RESULT_ERROR_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pdu_session_reactivation_result_error_cause->buffer, pdu_session_reactivation_result_error_cause->length);

    return size;
}

/* 9.11.3.44 PDU session status
 * O TLV 4-34 */
int ogs_nas_5gs_decode_pdu_session_status(ogs_nas_pdu_session_status_t *pdu_session_status, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    pdu_session_status->length = *pkbuf->data;
    size = sizeof(uint8_t) + pdu_session_status->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*pdu_session_status) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(pdu_session_status, pkbuf->data - size, size);

    pdu_session_status->psi = be16toh(pdu_session_status->psi);

    ogs_trace("  PDU_SESSION_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_status(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_status_t *pdu_session_status)
{
    int size = pdu_session_status->length + sizeof(pdu_session_status->length);
    ogs_nas_pdu_session_status_t target;

    if (sizeof(ogs_nas_pdu_session_status_t) < size) {
       ogs_error("PDU_SESSION_STATUS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, pdu_session_status, sizeof(ogs_nas_pdu_session_status_t));
    target.psi = htobe16(pdu_session_status->psi);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PDU_SESSION_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.45 PLMN list
 * O TLV 5-47 */
int ogs_nas_5gs_decode_plmn_list(ogs_nas_plmn_list_t *plmn_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    plmn_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + plmn_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*plmn_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(plmn_list, pkbuf->data - size, size);

    ogs_trace("  PLMN_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_plmn_list(ogs_pkbuf_t *pkbuf, ogs_nas_plmn_list_t *plmn_list)
{
    int size = plmn_list->length + sizeof(plmn_list->length);
    ogs_nas_plmn_list_t target;

    if (sizeof(ogs_nas_plmn_list_t) < size) {
       ogs_error("PLMN_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, plmn_list, sizeof(ogs_nas_plmn_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PLMN_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.46 Rejected NSSAI
 * O TLV 4-42 */
int ogs_nas_5gs_decode_rejected_nssai(ogs_nas_rejected_nssai_t *rejected_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    rejected_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + rejected_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*rejected_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(rejected_nssai, pkbuf->data - size, size);

    ogs_trace("  REJECTED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_rejected_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_rejected_nssai_t *rejected_nssai)
{
    int size = rejected_nssai->length + sizeof(rejected_nssai->length);
    ogs_nas_rejected_nssai_t target;

    if (sizeof(ogs_nas_rejected_nssai_t) < size) {
       ogs_error("REJECTED_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, rejected_nssai, sizeof(ogs_nas_rejected_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  REJECTED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.46A Release assistance indication
 * O TV 1 */
int ogs_nas_5gs_decode_release_assistance_indication(ogs_nas_release_assistance_indication_t *release_assistance_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_release_assistance_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(release_assistance_indication, pkbuf->data - size, size);

    ogs_trace("  RELEASE_ASSISTANCE_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_release_assistance_indication(ogs_pkbuf_t *pkbuf, ogs_nas_release_assistance_indication_t *release_assistance_indication)
{
    int size = sizeof(ogs_nas_release_assistance_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, release_assistance_indication, size);

    ogs_trace("  RELEASE_ASSISTANCE_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.47 Request type
 * O TV 1 */
int ogs_nas_5gs_decode_request_type(ogs_nas_request_type_t *request_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_request_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(request_type, pkbuf->data - size, size);

    ogs_trace("  REQUEST_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_request_type(ogs_pkbuf_t *pkbuf, ogs_nas_request_type_t *request_type)
{
    int size = sizeof(ogs_nas_request_type_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, request_type, size);

    ogs_trace("  REQUEST_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.48 S1 UE network capability
 * O TLV 4-15 */
int ogs_nas_5gs_decode_s1_ue_network_capability(ogs_nas_s1_ue_network_capability_t *s1_ue_network_capability, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    s1_ue_network_capability->length = *pkbuf->data;
    size = sizeof(uint8_t) + s1_ue_network_capability->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*s1_ue_network_capability) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(s1_ue_network_capability, pkbuf->data - size, size);

    ogs_trace("  S1_UE_NETWORK_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_s1_ue_network_capability(ogs_pkbuf_t *pkbuf, ogs_nas_s1_ue_network_capability_t *s1_ue_network_capability)
{
    int size = s1_ue_network_capability->length + sizeof(s1_ue_network_capability->length);
    ogs_nas_s1_ue_network_capability_t target;

    if (sizeof(ogs_nas_s1_ue_network_capability_t) < size) {
       ogs_error("S1_UE_NETWORK_CAPABILITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, s1_ue_network_capability, sizeof(ogs_nas_s1_ue_network_capability_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  S1_UE_NETWORK_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.48A S1 UE security capability
 * O TLV 4-7 */
int ogs_nas_5gs_decode_s1_ue_security_capability(ogs_nas_s1_ue_security_capability_t *s1_ue_security_capability, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    s1_ue_security_capability->length = *pkbuf->data;
    size = sizeof(uint8_t) + s1_ue_security_capability->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*s1_ue_security_capability) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(s1_ue_security_capability, pkbuf->data - size, size);

    ogs_trace("  S1_UE_SECURITY_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_s1_ue_security_capability(ogs_pkbuf_t *pkbuf, ogs_nas_s1_ue_security_capability_t *s1_ue_security_capability)
{
    int size = s1_ue_security_capability->length + sizeof(s1_ue_security_capability->length);
    ogs_nas_s1_ue_security_capability_t target;

    if (sizeof(ogs_nas_s1_ue_security_capability_t) < size) {
       ogs_error("S1_UE_SECURITY_CAPABILITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, s1_ue_security_capability, sizeof(ogs_nas_s1_ue_security_capability_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  S1_UE_SECURITY_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.49 Service area list
 * O TLV 6-114 */
int ogs_nas_5gs_decode_service_area_list(ogs_nas_service_area_list_t *service_area_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    service_area_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + service_area_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*service_area_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(service_area_list, pkbuf->data - size, size);

    ogs_trace("  SERVICE_AREA_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_service_area_list(ogs_pkbuf_t *pkbuf, ogs_nas_service_area_list_t *service_area_list)
{
    int size = service_area_list->length + sizeof(service_area_list->length);
    ogs_nas_service_area_list_t target;

    if (sizeof(ogs_nas_service_area_list_t) < size) {
       ogs_error("SERVICE_AREA_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, service_area_list, sizeof(ogs_nas_service_area_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SERVICE_AREA_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.5 5GS network feature support
 * O TLV 3-6 */
int ogs_nas_5gs_decode_5gs_network_feature_support(ogs_nas_5gs_network_feature_support_t *network_feature_support, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    network_feature_support->length = *pkbuf->data;
    size = sizeof(uint8_t) + network_feature_support->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*network_feature_support) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(network_feature_support, pkbuf->data - size, size);

    ogs_trace("  5GS_NETWORK_FEATURE_SUPPORT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_network_feature_support(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_network_feature_support_t *network_feature_support)
{
    int size = network_feature_support->length + sizeof(network_feature_support->length);
    ogs_nas_5gs_network_feature_support_t target;

    if (sizeof(ogs_nas_5gs_network_feature_support_t) < size) {
       ogs_error("5GS_NETWORK_FEATURE_SUPPORT too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, network_feature_support, sizeof(ogs_nas_5gs_network_feature_support_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_NETWORK_FEATURE_SUPPORT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.50A SMS indication
 * O TV 1 */
int ogs_nas_5gs_decode_sms_indication(ogs_nas_sms_indication_t *sms_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_sms_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(sms_indication, pkbuf->data - size, size);

    ogs_trace("  SMS_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_sms_indication(ogs_pkbuf_t *pkbuf, ogs_nas_sms_indication_t *sms_indication)
{
    int size = sizeof(ogs_nas_sms_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, sms_indication, size);

    ogs_trace("  SMS_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.51 SOR transparent container
 * O TLV-E 20-n */
int ogs_nas_5gs_decode_sor_transparent_container(ogs_nas_sor_transparent_container_t *sor_transparent_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    sor_transparent_container->length = be16toh(len_be);
    sor_transparent_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + sor_transparent_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  SOR_TRANSPARENT_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)sor_transparent_container->buffer, sor_transparent_container->length);

    return size;
}

int ogs_nas_5gs_encode_sor_transparent_container(ogs_pkbuf_t *pkbuf, ogs_nas_sor_transparent_container_t *sor_transparent_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(sor_transparent_container);
    ogs_assert(sor_transparent_container->buffer);

    size = sizeof(target) + sor_transparent_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(sor_transparent_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - sor_transparent_container->length, sor_transparent_container->buffer, sor_transparent_container->length);

    ogs_trace("  SOR_TRANSPARENT_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, sor_transparent_container->buffer, sor_transparent_container->length);

    return size;
}

/* 9.11.3.51A Supported codec list
 * O TLV 5-n */
int ogs_nas_5gs_decode_supported_codec_list(ogs_nas_supported_codec_list_t *supported_codec_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    supported_codec_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + supported_codec_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*supported_codec_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(supported_codec_list, pkbuf->data - size, size);

    ogs_trace("  SUPPORTED_CODEC_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_supported_codec_list(ogs_pkbuf_t *pkbuf, ogs_nas_supported_codec_list_t *supported_codec_list)
{
    int size = supported_codec_list->length + sizeof(supported_codec_list->length);
    ogs_nas_supported_codec_list_t target;

    if (sizeof(ogs_nas_supported_codec_list_t) < size) {
       ogs_error("SUPPORTED_CODEC_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, supported_codec_list, sizeof(ogs_nas_supported_codec_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SUPPORTED_CODEC_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.52 Time zone
 * O TV 2 */
int ogs_nas_5gs_decode_time_zone(ogs_nas_time_zone_t *time_zone, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_time_zone_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(time_zone, pkbuf->data - size, size);

    ogs_trace("  TIME_ZONE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_time_zone(ogs_pkbuf_t *pkbuf, ogs_nas_time_zone_t *time_zone)
{
    int size = sizeof(ogs_nas_time_zone_t);
    ogs_nas_time_zone_t target;

    memcpy(&target, time_zone, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  TIME_ZONE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.53 Time zone and time
 * O TV 8 */
int ogs_nas_5gs_decode_time_zone_and_time(ogs_nas_time_zone_and_time_t *time_zone_and_time, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_time_zone_and_time_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(time_zone_and_time, pkbuf->data - size, size);

    ogs_trace("  TIME_ZONE_AND_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_time_zone_and_time(ogs_pkbuf_t *pkbuf, ogs_nas_time_zone_and_time_t *time_zone_and_time)
{
    int size = sizeof(ogs_nas_time_zone_and_time_t);
    ogs_nas_time_zone_and_time_t target;

    memcpy(&target, time_zone_and_time, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  TIME_ZONE_AND_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.54 UE security capability
 * O TLV 4-10 */
int ogs_nas_5gs_decode_ue_security_capability(ogs_nas_ue_security_capability_t *ue_security_capability, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_security_capability->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_security_capability->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_security_capability) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_security_capability, pkbuf->data - size, size);

    ogs_trace("  UE_SECURITY_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_security_capability(ogs_pkbuf_t *pkbuf, ogs_nas_ue_security_capability_t *ue_security_capability)
{
    int size = ue_security_capability->length + sizeof(ue_security_capability->length);
    ogs_nas_ue_security_capability_t target;

    if (sizeof(ogs_nas_ue_security_capability_t) < size) {
       ogs_error("UE_SECURITY_CAPABILITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_security_capability, sizeof(ogs_nas_ue_security_capability_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_SECURITY_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.55 UE usage setting
 * O TLV 3 */
int ogs_nas_5gs_decode_ue_usage_setting(ogs_nas_ue_usage_setting_t *ue_usage_setting, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_usage_setting->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_usage_setting->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_usage_setting) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_usage_setting, pkbuf->data - size, size);

    ogs_trace("  UE_USAGE_SETTING - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_usage_setting(ogs_pkbuf_t *pkbuf, ogs_nas_ue_usage_setting_t *ue_usage_setting)
{
    int size = ue_usage_setting->length + sizeof(ue_usage_setting->length);
    ogs_nas_ue_usage_setting_t target;

    if (sizeof(ogs_nas_ue_usage_setting_t) < size) {
       ogs_error("UE_USAGE_SETTING too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_usage_setting, sizeof(ogs_nas_ue_usage_setting_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_USAGE_SETTING - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.56 UE status
 * O TLV 3 */
int ogs_nas_5gs_decode_ue_status(ogs_nas_ue_status_t *ue_status, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_status->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_status->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_status) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_status, pkbuf->data - size, size);

    ogs_trace("  UE_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_status(ogs_pkbuf_t *pkbuf, ogs_nas_ue_status_t *ue_status)
{
    int size = ue_status->length + sizeof(ue_status->length);
    ogs_nas_ue_status_t target;

    if (sizeof(ogs_nas_ue_status_t) < size) {
       ogs_error("UE_STATUS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_status, sizeof(ogs_nas_ue_status_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.57 Uplink data status
 * O TLV 4-34 */
int ogs_nas_5gs_decode_uplink_data_status(ogs_nas_uplink_data_status_t *uplink_data_status, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    uplink_data_status->length = *pkbuf->data;
    size = sizeof(uint8_t) + uplink_data_status->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*uplink_data_status) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(uplink_data_status, pkbuf->data - size, size);

    uplink_data_status->psi = be16toh(uplink_data_status->psi);

    ogs_trace("  UPLINK_DATA_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_uplink_data_status(ogs_pkbuf_t *pkbuf, ogs_nas_uplink_data_status_t *uplink_data_status)
{
    int size = uplink_data_status->length + sizeof(uplink_data_status->length);
    ogs_nas_uplink_data_status_t target;

    if (sizeof(ogs_nas_uplink_data_status_t) < size) {
       ogs_error("UPLINK_DATA_STATUS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, uplink_data_status, sizeof(ogs_nas_uplink_data_status_t));
    target.psi = htobe16(uplink_data_status->psi);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UPLINK_DATA_STATUS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.6 5GS registration result
 * M LV 2 */
int ogs_nas_5gs_decode_5gs_registration_result(ogs_nas_5gs_registration_result_t *registration_result, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    registration_result->length = *pkbuf->data;
    size = sizeof(uint8_t) + registration_result->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*registration_result) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(registration_result, pkbuf->data - size, size);

    ogs_trace("  5GS_REGISTRATION_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_registration_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_registration_result_t *registration_result)
{
    int size = registration_result->length + sizeof(registration_result->length);
    ogs_nas_5gs_registration_result_t target;

    if (sizeof(ogs_nas_5gs_registration_result_t) < size) {
       ogs_error("5GS_REGISTRATION_RESULT too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, registration_result, sizeof(ogs_nas_5gs_registration_result_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_REGISTRATION_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.68 UE radio capability ID
 * O TLV 3-n */
int ogs_nas_5gs_decode_ue_radio_capability_id(ogs_nas_ue_radio_capability_id_t *ue_radio_capability_id, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_radio_capability_id->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_radio_capability_id->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_radio_capability_id) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_radio_capability_id, pkbuf->data - size, size);

    ogs_trace("  UE_RADIO_CAPABILITY_ID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_radio_capability_id(ogs_pkbuf_t *pkbuf, ogs_nas_ue_radio_capability_id_t *ue_radio_capability_id)
{
    int size = ue_radio_capability_id->length + sizeof(ue_radio_capability_id->length);
    ogs_nas_ue_radio_capability_id_t target;

    if (sizeof(ogs_nas_ue_radio_capability_id_t) < size) {
       ogs_error("UE_RADIO_CAPABILITY_ID too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_radio_capability_id, sizeof(ogs_nas_ue_radio_capability_id_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_RADIO_CAPABILITY_ID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.69 UE radio capability ID deletion indication
 * O TV 1 */
int ogs_nas_5gs_decode_ue_radio_capability_id_deletion_indication(ogs_nas_ue_radio_capability_id_deletion_indication_t *ue_radio_capability_id_deletion_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_ue_radio_capability_id_deletion_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(ue_radio_capability_id_deletion_indication, pkbuf->data - size, size);

    ogs_trace("  UE_RADIO_CAPABILITY_ID_DELETION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_radio_capability_id_deletion_indication(ogs_pkbuf_t *pkbuf, ogs_nas_ue_radio_capability_id_deletion_indication_t *ue_radio_capability_id_deletion_indication)
{
    int size = sizeof(ogs_nas_ue_radio_capability_id_deletion_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, ue_radio_capability_id_deletion_indication, size);

    ogs_trace("  UE_RADIO_CAPABILITY_ID_DELETION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.7 5GS registration type
 * M V 1/2 */
int ogs_nas_5gs_decode_5gs_registration_type(ogs_nas_5gs_registration_type_t *registration_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_5gs_registration_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(registration_type, pkbuf->data - size, size);

    ogs_trace("  5GS_REGISTRATION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_registration_type(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_registration_type_t *registration_type)
{
    int size = sizeof(ogs_nas_5gs_registration_type_t);
    ogs_nas_5gs_registration_type_t target;

    memcpy(&target, registration_type, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_REGISTRATION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.70 Truncated 5G-S-TMSI configuration
 * O TLV 3 */
int ogs_nas_5gs_decode_truncated_5g_s_tmsi_configuration(ogs_nas_truncated_5g_s_tmsi_configuration_t *truncated_s_tmsi_configuration, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    truncated_s_tmsi_configuration->length = *pkbuf->data;
    size = sizeof(uint8_t) + truncated_s_tmsi_configuration->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*truncated_s_tmsi_configuration) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(truncated_s_tmsi_configuration, pkbuf->data - size, size);

    ogs_trace("  TRUNCATED_5G_S_TMSI_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_truncated_5g_s_tmsi_configuration(ogs_pkbuf_t *pkbuf, ogs_nas_truncated_5g_s_tmsi_configuration_t *truncated_s_tmsi_configuration)
{
    int size = truncated_s_tmsi_configuration->length + sizeof(truncated_s_tmsi_configuration->length);
    ogs_nas_truncated_5g_s_tmsi_configuration_t target;

    if (sizeof(ogs_nas_truncated_5g_s_tmsi_configuration_t) < size) {
       ogs_error("TRUNCATED_5G_S_TMSI_CONFIGURATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, truncated_s_tmsi_configuration, sizeof(ogs_nas_truncated_5g_s_tmsi_configuration_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  TRUNCATED_5G_S_TMSI_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.71 WUS assistance information
 * O TLV 3 */
int ogs_nas_5gs_decode_wus_assistance_information(ogs_nas_wus_assistance_information_t *wus_assistance_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    wus_assistance_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + wus_assistance_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*wus_assistance_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(wus_assistance_information, pkbuf->data - size, size);

    ogs_trace("  WUS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_wus_assistance_information(ogs_pkbuf_t *pkbuf, ogs_nas_wus_assistance_information_t *wus_assistance_information)
{
    int size = wus_assistance_information->length + sizeof(wus_assistance_information->length);
    ogs_nas_wus_assistance_information_t target;

    if (sizeof(ogs_nas_wus_assistance_information_t) < size) {
       ogs_error("WUS_ASSISTANCE_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, wus_assistance_information, sizeof(ogs_nas_wus_assistance_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  WUS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.72 N5GC indication
 * O TV 1 */
int ogs_nas_5gs_decode_n5gc_indication(ogs_nas_n5gc_indication_t *n5gc_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_n5gc_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(n5gc_indication, pkbuf->data - size, size);

    ogs_trace("  N5GC_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_n5gc_indication(ogs_pkbuf_t *pkbuf, ogs_nas_n5gc_indication_t *n5gc_indication)
{
    int size = sizeof(ogs_nas_n5gc_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, n5gc_indication, size);

    ogs_trace("  N5GC_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.73 NB-N1 mode DRX parameters
 * O TLV 3 */
int ogs_nas_5gs_decode_nb_n1_mode_drx_parameters(ogs_nas_nb_n1_mode_drx_parameters_t *nb_n1_mode_drx_parameters, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    nb_n1_mode_drx_parameters->length = *pkbuf->data;
    size = sizeof(uint8_t) + nb_n1_mode_drx_parameters->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*nb_n1_mode_drx_parameters) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(nb_n1_mode_drx_parameters, pkbuf->data - size, size);

    ogs_trace("  NB_N1_MODE_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_nb_n1_mode_drx_parameters(ogs_pkbuf_t *pkbuf, ogs_nas_nb_n1_mode_drx_parameters_t *nb_n1_mode_drx_parameters)
{
    int size = nb_n1_mode_drx_parameters->length + sizeof(nb_n1_mode_drx_parameters->length);
    ogs_nas_nb_n1_mode_drx_parameters_t target;

    if (sizeof(ogs_nas_nb_n1_mode_drx_parameters_t) < size) {
       ogs_error("NB_N1_MODE_DRX_PARAMETERS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, nb_n1_mode_drx_parameters, sizeof(ogs_nas_nb_n1_mode_drx_parameters_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NB_N1_MODE_DRX_PARAMETERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.74 Additional configuration indication
 * O TV 1 */
int ogs_nas_5gs_decode_additional_configuration_indication(ogs_nas_additional_configuration_indication_t *additional_configuration_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_additional_configuration_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(additional_configuration_indication, pkbuf->data - size, size);

    ogs_trace("  ADDITIONAL_CONFIGURATION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_additional_configuration_indication(ogs_pkbuf_t *pkbuf, ogs_nas_additional_configuration_indication_t *additional_configuration_indication)
{
    int size = sizeof(ogs_nas_additional_configuration_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, additional_configuration_indication, size);

    ogs_trace("  ADDITIONAL_CONFIGURATION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.75 Extended rejected NSSAI
 * O TLV 5-90 */
int ogs_nas_5gs_decode_extended_rejected_nssai(ogs_nas_extended_rejected_nssai_t *extended_rejected_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    extended_rejected_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + extended_rejected_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*extended_rejected_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(extended_rejected_nssai, pkbuf->data - size, size);

    ogs_trace("  EXTENDED_REJECTED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_extended_rejected_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_extended_rejected_nssai_t *extended_rejected_nssai)
{
    int size = extended_rejected_nssai->length + sizeof(extended_rejected_nssai->length);
    ogs_nas_extended_rejected_nssai_t target;

    if (sizeof(ogs_nas_extended_rejected_nssai_t) < size) {
       ogs_error("EXTENDED_REJECTED_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, extended_rejected_nssai, sizeof(ogs_nas_extended_rejected_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  EXTENDED_REJECTED_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.76 UE request type
 * O TLV 3 */
int ogs_nas_5gs_decode_ue_request_type(ogs_nas_ue_request_type_t *ue_request_type, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_request_type->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_request_type->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_request_type) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_request_type, pkbuf->data - size, size);

    ogs_trace("  UE_REQUEST_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_request_type(ogs_pkbuf_t *pkbuf, ogs_nas_ue_request_type_t *ue_request_type)
{
    int size = ue_request_type->length + sizeof(ue_request_type->length);
    ogs_nas_ue_request_type_t target;

    if (sizeof(ogs_nas_ue_request_type_t) < size) {
       ogs_error("UE_REQUEST_TYPE too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_request_type, sizeof(ogs_nas_ue_request_type_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_REQUEST_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.77 Paging restriction
 * O TLV 3-35 */
int ogs_nas_5gs_decode_paging_restriction(ogs_nas_paging_restriction_t *paging_restriction, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    paging_restriction->length = *pkbuf->data;
    size = sizeof(uint8_t) + paging_restriction->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*paging_restriction) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(paging_restriction, pkbuf->data - size, size);

    ogs_trace("  PAGING_RESTRICTION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_paging_restriction(ogs_pkbuf_t *pkbuf, ogs_nas_paging_restriction_t *paging_restriction)
{
    int size = paging_restriction->length + sizeof(paging_restriction->length);
    ogs_nas_paging_restriction_t target;

    if (sizeof(ogs_nas_paging_restriction_t) < size) {
       ogs_error("PAGING_RESTRICTION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, paging_restriction, sizeof(ogs_nas_paging_restriction_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PAGING_RESTRICTION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.79 NID
 * O TLV 8 */
int ogs_nas_5gs_decode_nid(ogs_nas_nid_t *nid, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    nid->length = *pkbuf->data;
    size = sizeof(uint8_t) + nid->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*nid) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(nid, pkbuf->data - size, size);

    ogs_trace("  NID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_nid(ogs_pkbuf_t *pkbuf, ogs_nas_nid_t *nid)
{
    int size = nid->length + sizeof(nid->length);
    ogs_nas_nid_t target;

    if (sizeof(ogs_nas_nid_t) < size) {
       ogs_error("NID too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, nid, sizeof(ogs_nas_nid_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.8 5GS tracking area identity
 * O TV 7 */
int ogs_nas_5gs_decode_5gs_tracking_area_identity(ogs_nas_5gs_tracking_area_identity_t *tracking_area_identity, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_5gs_tracking_area_identity_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(tracking_area_identity, pkbuf->data - size, size);

    tracking_area_identity->tac = ogs_be24toh(tracking_area_identity->tac);

    ogs_trace("  5GS_TRACKING_AREA_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_tracking_area_identity(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_tracking_area_identity_t *tracking_area_identity)
{
    int size = sizeof(ogs_nas_5gs_tracking_area_identity_t);
    ogs_nas_5gs_tracking_area_identity_t target;

    memcpy(&target, tracking_area_identity, size);
    target.tac = ogs_htobe24(tracking_area_identity->tac);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_TRACKING_AREA_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.80 PEIPS assistance information
 * O TLV 3 */
int ogs_nas_5gs_decode_peips_assistance_information(ogs_nas_peips_assistance_information_t *peips_assistance_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    peips_assistance_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + peips_assistance_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*peips_assistance_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(peips_assistance_information, pkbuf->data - size, size);

    ogs_trace("  PEIPS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_peips_assistance_information(ogs_pkbuf_t *pkbuf, ogs_nas_peips_assistance_information_t *peips_assistance_information)
{
    int size = peips_assistance_information->length + sizeof(peips_assistance_information->length);
    ogs_nas_peips_assistance_information_t target;

    if (sizeof(ogs_nas_peips_assistance_information_t) < size) {
       ogs_error("PEIPS_ASSISTANCE_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, peips_assistance_information, sizeof(ogs_nas_peips_assistance_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PEIPS_ASSISTANCE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.81 5GS additional request result
 * O TLV 3 */
int ogs_nas_5gs_decode_5gs_additional_request_result(ogs_nas_5gs_additional_request_result_t *additional_request_result, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    additional_request_result->length = *pkbuf->data;
    size = sizeof(uint8_t) + additional_request_result->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*additional_request_result) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(additional_request_result, pkbuf->data - size, size);

    ogs_trace("  5GS_ADDITIONAL_REQUEST_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_additional_request_result(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_additional_request_result_t *additional_request_result)
{
    int size = additional_request_result->length + sizeof(additional_request_result->length);
    ogs_nas_5gs_additional_request_result_t target;

    if (sizeof(ogs_nas_5gs_additional_request_result_t) < size) {
       ogs_error("5GS_ADDITIONAL_REQUEST_RESULT too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, additional_request_result, sizeof(ogs_nas_5gs_additional_request_result_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_ADDITIONAL_REQUEST_RESULT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.82 NSSRG information
 * O TLV-E 7-4099 */
int ogs_nas_5gs_decode_nssrg_information(ogs_nas_nssrg_information_t *nssrg_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    nssrg_information->length = be16toh(len_be);
    nssrg_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + nssrg_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  NSSRG_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)nssrg_information->buffer, nssrg_information->length);

    return size;
}

int ogs_nas_5gs_encode_nssrg_information(ogs_pkbuf_t *pkbuf, ogs_nas_nssrg_information_t *nssrg_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(nssrg_information);
    ogs_assert(nssrg_information->buffer);

    size = sizeof(target) + nssrg_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(nssrg_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - nssrg_information->length, nssrg_information->buffer, nssrg_information->length);

    ogs_trace("  NSSRG_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, nssrg_information->buffer, nssrg_information->length);

    return size;
}

/* 9.11.3.83 List of PLMNs to be used in disaster condition
 * O TLV 2-n */
int ogs_nas_5gs_decode_list_of_plmns_to_be_used_in_disaster_condition(ogs_nas_list_of_plmns_to_be_used_in_disaster_condition_t *list_of_plmns_to_be_used_in_disaster_condition, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    list_of_plmns_to_be_used_in_disaster_condition->length = *pkbuf->data;
    size = sizeof(uint8_t) + list_of_plmns_to_be_used_in_disaster_condition->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*list_of_plmns_to_be_used_in_disaster_condition) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(list_of_plmns_to_be_used_in_disaster_condition, pkbuf->data - size, size);

    ogs_trace("  LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_list_of_plmns_to_be_used_in_disaster_condition(ogs_pkbuf_t *pkbuf, ogs_nas_list_of_plmns_to_be_used_in_disaster_condition_t *list_of_plmns_to_be_used_in_disaster_condition)
{
    int size = list_of_plmns_to_be_used_in_disaster_condition->length + sizeof(list_of_plmns_to_be_used_in_disaster_condition->length);
    ogs_nas_list_of_plmns_to_be_used_in_disaster_condition_t target;

    if (sizeof(ogs_nas_list_of_plmns_to_be_used_in_disaster_condition_t) < size) {
       ogs_error("LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, list_of_plmns_to_be_used_in_disaster_condition, sizeof(ogs_nas_list_of_plmns_to_be_used_in_disaster_condition_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  LIST_OF_PLMNS_TO_BE_USED_IN_DISASTER_CONDITION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.84 Registration wait range
 * O TLV 4 */
int ogs_nas_5gs_decode_registration_wait_range(ogs_nas_registration_wait_range_t *registration_wait_range, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    registration_wait_range->length = *pkbuf->data;
    size = sizeof(uint8_t) + registration_wait_range->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*registration_wait_range) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(registration_wait_range, pkbuf->data - size, size);

    ogs_trace("  REGISTRATION_WAIT_RANGE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_registration_wait_range(ogs_pkbuf_t *pkbuf, ogs_nas_registration_wait_range_t *registration_wait_range)
{
    int size = registration_wait_range->length + sizeof(registration_wait_range->length);
    ogs_nas_registration_wait_range_t target;

    if (sizeof(ogs_nas_registration_wait_range_t) < size) {
       ogs_error("REGISTRATION_WAIT_RANGE too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, registration_wait_range, sizeof(ogs_nas_registration_wait_range_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  REGISTRATION_WAIT_RANGE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.85 PLMN identity
 * O TLV 5 */
int ogs_nas_5gs_decode_plmn_identity(ogs_nas_plmn_identity_t *plmn_identity, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    plmn_identity->length = *pkbuf->data;
    size = sizeof(uint8_t) + plmn_identity->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*plmn_identity) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(plmn_identity, pkbuf->data - size, size);

    ogs_trace("  PLMN_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_plmn_identity(ogs_pkbuf_t *pkbuf, ogs_nas_plmn_identity_t *plmn_identity)
{
    int size = plmn_identity->length + sizeof(plmn_identity->length);
    ogs_nas_plmn_identity_t target;

    if (sizeof(ogs_nas_plmn_identity_t) < size) {
       ogs_error("PLMN_IDENTITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, plmn_identity, sizeof(ogs_nas_plmn_identity_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PLMN_IDENTITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.86 Extended CAG information list
 * O TLV-E 3-n */
int ogs_nas_5gs_decode_extended_cag_information_list(ogs_nas_extended_cag_information_list_t *extended_cag_information_list, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    extended_cag_information_list->length = be16toh(len_be);
    extended_cag_information_list->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + extended_cag_information_list->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EXTENDED_CAG_INFORMATION_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)extended_cag_information_list->buffer, extended_cag_information_list->length);

    return size;
}

int ogs_nas_5gs_encode_extended_cag_information_list(ogs_pkbuf_t *pkbuf, ogs_nas_extended_cag_information_list_t *extended_cag_information_list)
{
    int size = 0;
    uint16_t target;

    ogs_assert(extended_cag_information_list);
    ogs_assert(extended_cag_information_list->buffer);

    size = sizeof(target) + extended_cag_information_list->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(extended_cag_information_list->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - extended_cag_information_list->length, extended_cag_information_list->buffer, extended_cag_information_list->length);

    ogs_trace("  EXTENDED_CAG_INFORMATION_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, extended_cag_information_list->buffer, extended_cag_information_list->length);

    return size;
}

/* 9.11.3.87 NSAG information
 * O TLV-E 9-3143 */
int ogs_nas_5gs_decode_nsag_information(ogs_nas_nsag_information_t *nsag_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    nsag_information->length = be16toh(len_be);
    nsag_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + nsag_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  NSAG_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)nsag_information->buffer, nsag_information->length);

    return size;
}

int ogs_nas_5gs_encode_nsag_information(ogs_pkbuf_t *pkbuf, ogs_nas_nsag_information_t *nsag_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(nsag_information);
    ogs_assert(nsag_information->buffer);

    size = sizeof(target) + nsag_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(nsag_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - nsag_information->length, nsag_information->buffer, nsag_information->length);

    ogs_trace("  NSAG_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, nsag_information->buffer, nsag_information->length);

    return size;
}

/* 9.11.3.9 5GS tracking area identity list
 * O TLV 9-114 */
int ogs_nas_5gs_decode_5gs_tracking_area_identity_list(ogs_nas_5gs_tracking_area_identity_list_t *tracking_area_identity_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    tracking_area_identity_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + tracking_area_identity_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*tracking_area_identity_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(tracking_area_identity_list, pkbuf->data - size, size);

    ogs_trace("  5GS_TRACKING_AREA_IDENTITY_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_tracking_area_identity_list(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_tracking_area_identity_list_t *tracking_area_identity_list)
{
    int size = tracking_area_identity_list->length + sizeof(tracking_area_identity_list->length);
    ogs_nas_5gs_tracking_area_identity_list_t target;

    if (sizeof(ogs_nas_5gs_tracking_area_identity_list_t) < size) {
       ogs_error("5GS_TRACKING_AREA_IDENTITY_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, tracking_area_identity_list, sizeof(ogs_nas_5gs_tracking_area_identity_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_TRACKING_AREA_IDENTITY_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.91 Priority indicator
 * O TV 1 */
int ogs_nas_5gs_decode_priority_indicator(ogs_nas_priority_indicator_t *priority_indicator, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_priority_indicator_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(priority_indicator, pkbuf->data - size, size);

    ogs_trace("  PRIORITY_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_priority_indicator(ogs_pkbuf_t *pkbuf, ogs_nas_priority_indicator_t *priority_indicator)
{
    int size = sizeof(ogs_nas_priority_indicator_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, priority_indicator, size);

    ogs_trace("  PRIORITY_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.92 SNPN list
 * O TLV 11-137 */
int ogs_nas_5gs_decode_snpn_list(ogs_nas_snpn_list_t *snpn_list, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    snpn_list->length = *pkbuf->data;
    size = sizeof(uint8_t) + snpn_list->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*snpn_list) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(snpn_list, pkbuf->data - size, size);

    ogs_trace("  SNPN_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_snpn_list(ogs_pkbuf_t *pkbuf, ogs_nas_snpn_list_t *snpn_list)
{
    int size = snpn_list->length + sizeof(snpn_list->length);
    ogs_nas_snpn_list_t target;

    if (sizeof(ogs_nas_snpn_list_t) < size) {
       ogs_error("SNPN_LIST too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, snpn_list, sizeof(ogs_nas_snpn_list_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SNPN_LIST - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.93 N3IWF identifier
 * O TLV 7-n */
int ogs_nas_5gs_decode_n3iwf_identifier(ogs_nas_n3iwf_identifier_t *n3iwf_identifier, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    n3iwf_identifier->length = *pkbuf->data;
    size = sizeof(uint8_t) + n3iwf_identifier->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*n3iwf_identifier) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(n3iwf_identifier, pkbuf->data - size, size);

    ogs_trace("  N3IWF_IDENTIFIER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_n3iwf_identifier(ogs_pkbuf_t *pkbuf, ogs_nas_n3iwf_identifier_t *n3iwf_identifier)
{
    int size = n3iwf_identifier->length + sizeof(n3iwf_identifier->length);
    ogs_nas_n3iwf_identifier_t target;

    if (sizeof(ogs_nas_n3iwf_identifier_t) < size) {
       ogs_error("N3IWF_IDENTIFIER too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, n3iwf_identifier, sizeof(ogs_nas_n3iwf_identifier_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  N3IWF_IDENTIFIER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.94 TNAN information
 * O TLV 3-n */
int ogs_nas_5gs_decode_tnan_information(ogs_nas_tnan_information_t *tnan_information, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    tnan_information->length = *pkbuf->data;
    size = sizeof(uint8_t) + tnan_information->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*tnan_information) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(tnan_information, pkbuf->data - size, size);

    ogs_trace("  TNAN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_tnan_information(ogs_pkbuf_t *pkbuf, ogs_nas_tnan_information_t *tnan_information)
{
    int size = tnan_information->length + sizeof(tnan_information->length);
    ogs_nas_tnan_information_t target;

    if (sizeof(ogs_nas_tnan_information_t) < size) {
       ogs_error("TNAN_INFORMATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, tnan_information, sizeof(ogs_nas_tnan_information_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  TNAN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.95 RAN timing synchronization
 * O TLV 3 */
int ogs_nas_5gs_decode_ran_timing_synchronization(ogs_nas_ran_timing_synchronization_t *ran_timing_synchronization, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ran_timing_synchronization->length = *pkbuf->data;
    size = sizeof(uint8_t) + ran_timing_synchronization->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ran_timing_synchronization) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ran_timing_synchronization, pkbuf->data - size, size);

    ogs_trace("  RAN_TIMING_SYNCHRONIZATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ran_timing_synchronization(ogs_pkbuf_t *pkbuf, ogs_nas_ran_timing_synchronization_t *ran_timing_synchronization)
{
    int size = ran_timing_synchronization->length + sizeof(ran_timing_synchronization->length);
    ogs_nas_ran_timing_synchronization_t target;

    if (sizeof(ogs_nas_ran_timing_synchronization_t) < size) {
       ogs_error("RAN_TIMING_SYNCHRONIZATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ran_timing_synchronization, sizeof(ogs_nas_ran_timing_synchronization_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  RAN_TIMING_SYNCHRONIZATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.96 Extended LADN information
 * O TLV-E 3-1787 */
int ogs_nas_5gs_decode_extended_ladn_information(ogs_nas_extended_ladn_information_t *extended_ladn_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    extended_ladn_information->length = be16toh(len_be);
    extended_ladn_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + extended_ladn_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EXTENDED_LADN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)extended_ladn_information->buffer, extended_ladn_information->length);

    return size;
}

int ogs_nas_5gs_encode_extended_ladn_information(ogs_pkbuf_t *pkbuf, ogs_nas_extended_ladn_information_t *extended_ladn_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(extended_ladn_information);
    ogs_assert(extended_ladn_information->buffer);

    size = sizeof(target) + extended_ladn_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(extended_ladn_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - extended_ladn_information->length, extended_ladn_information->buffer, extended_ladn_information->length);

    ogs_trace("  EXTENDED_LADN_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, extended_ladn_information->buffer, extended_ladn_information->length);

    return size;
}

/* 9.11.3.97 Alternative NSSAI
 * O TLV 2-146 */
int ogs_nas_5gs_decode_alternative_nssai(ogs_nas_alternative_nssai_t *alternative_nssai, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    alternative_nssai->length = *pkbuf->data;
    size = sizeof(uint8_t) + alternative_nssai->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*alternative_nssai) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(alternative_nssai, pkbuf->data - size, size);

    ogs_trace("  ALTERNATIVE_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_alternative_nssai(ogs_pkbuf_t *pkbuf, ogs_nas_alternative_nssai_t *alternative_nssai)
{
    int size = alternative_nssai->length + sizeof(alternative_nssai->length);
    ogs_nas_alternative_nssai_t target;

    if (sizeof(ogs_nas_alternative_nssai_t) < size) {
       ogs_error("ALTERNATIVE_NSSAI too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, alternative_nssai, sizeof(ogs_nas_alternative_nssai_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ALTERNATIVE_NSSAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.98 Type 6 IE container
 * O TLV-E 6-65538 */
int ogs_nas_5gs_decode_type_6_ie_container(ogs_nas_type_6_ie_container_t *type_6_ie_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    type_6_ie_container->length = be16toh(len_be);
    type_6_ie_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + type_6_ie_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  TYPE_6_IE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)type_6_ie_container->buffer, type_6_ie_container->length);

    return size;
}

int ogs_nas_5gs_encode_type_6_ie_container(ogs_pkbuf_t *pkbuf, ogs_nas_type_6_ie_container_t *type_6_ie_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(type_6_ie_container);
    ogs_assert(type_6_ie_container->buffer);

    size = sizeof(target) + type_6_ie_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(type_6_ie_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - type_6_ie_container->length, type_6_ie_container->buffer, type_6_ie_container->length);

    ogs_trace("  TYPE_6_IE_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, type_6_ie_container->buffer, type_6_ie_container->length);

    return size;
}

/* 9.11.3.99 Non-3GPP access path switching indication
 * O TLV 3 */
int ogs_nas_5gs_decode_non_3gpp_access_path_switching_indication(ogs_nas_non_3gpp_access_path_switching_indication_t *non_3gpp_access_path_switching_indication, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    non_3gpp_access_path_switching_indication->length = *pkbuf->data;
    size = sizeof(uint8_t) + non_3gpp_access_path_switching_indication->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*non_3gpp_access_path_switching_indication) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(non_3gpp_access_path_switching_indication, pkbuf->data - size, size);

    ogs_trace("  NON_3GPP_ACCESS_PATH_SWITCHING_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_non_3gpp_access_path_switching_indication(ogs_pkbuf_t *pkbuf, ogs_nas_non_3gpp_access_path_switching_indication_t *non_3gpp_access_path_switching_indication)
{
    int size = non_3gpp_access_path_switching_indication->length + sizeof(non_3gpp_access_path_switching_indication->length);
    ogs_nas_non_3gpp_access_path_switching_indication_t target;

    if (sizeof(ogs_nas_non_3gpp_access_path_switching_indication_t) < size) {
       ogs_error("NON_3GPP_ACCESS_PATH_SWITCHING_INDICATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, non_3gpp_access_path_switching_indication, sizeof(ogs_nas_non_3gpp_access_path_switching_indication_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  NON_3GPP_ACCESS_PATH_SWITCHING_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.3.9A 5GS update type
 * O TLV 3 */
int ogs_nas_5gs_decode_5gs_update_type(ogs_nas_5gs_update_type_t *update_type, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    update_type->length = *pkbuf->data;
    size = sizeof(uint8_t) + update_type->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*update_type) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(update_type, pkbuf->data - size, size);

    ogs_trace("  5GS_UPDATE_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gs_update_type(ogs_pkbuf_t *pkbuf, ogs_nas_5gs_update_type_t *update_type)
{
    int size = update_type->length + sizeof(update_type->length);
    ogs_nas_5gs_update_type_t target;

    if (sizeof(ogs_nas_5gs_update_type_t) < size) {
       ogs_error("5GS_UPDATE_TYPE too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, update_type, sizeof(ogs_nas_5gs_update_type_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GS_UPDATE_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.1 5GSM capability
 * O TLV 3-15 */
int ogs_nas_5gs_decode_5gsm_capability(ogs_nas_5gsm_capability_t *gsm_capability, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gsm_capability->length = *pkbuf->data;
    size = sizeof(uint8_t) + gsm_capability->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gsm_capability) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gsm_capability, pkbuf->data - size, size);

    ogs_trace("  5GSM_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gsm_capability(ogs_pkbuf_t *pkbuf, ogs_nas_5gsm_capability_t *gsm_capability)
{
    int size = gsm_capability->length + sizeof(gsm_capability->length);
    ogs_nas_5gsm_capability_t target;

    if (sizeof(ogs_nas_5gsm_capability_t) < size) {
       ogs_error("5GSM_CAPABILITY too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gsm_capability, sizeof(ogs_nas_5gsm_capability_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GSM_CAPABILITY - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.10 PDU address
 * O TLV 11 */
int ogs_nas_5gs_decode_pdu_address(ogs_nas_pdu_address_t *pdu_address, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    pdu_address->length = *pkbuf->data;
    size = sizeof(uint8_t) + pdu_address->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*pdu_address) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(pdu_address, pkbuf->data - size, size);

    ogs_trace("  PDU_ADDRESS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_address(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_address_t *pdu_address)
{
    int size = pdu_address->length + sizeof(pdu_address->length);
    ogs_nas_pdu_address_t target;

    if (sizeof(ogs_nas_pdu_address_t) < size) {
       ogs_error("PDU_ADDRESS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, pdu_address, sizeof(ogs_nas_pdu_address_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PDU_ADDRESS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.11 PDU session type
 * O TV 1 */
int ogs_nas_5gs_decode_pdu_session_type(ogs_nas_pdu_session_type_t *pdu_session_type, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_pdu_session_type_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(pdu_session_type, pkbuf->data - size, size);

    ogs_trace("  PDU_SESSION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_type(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_type_t *pdu_session_type)
{
    int size = sizeof(ogs_nas_pdu_session_type_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, pdu_session_type, size);

    ogs_trace("  PDU_SESSION_TYPE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.12 QoS flow descriptions
 * O TLV-E 6-65538 */
int ogs_nas_5gs_decode_qos_flow_descriptions(ogs_nas_qos_flow_descriptions_t *qos_flow_descriptions, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    qos_flow_descriptions->length = be16toh(len_be);
    qos_flow_descriptions->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + qos_flow_descriptions->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  QOS_FLOW_DESCRIPTIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)qos_flow_descriptions->buffer, qos_flow_descriptions->length);

    return size;
}

int ogs_nas_5gs_encode_qos_flow_descriptions(ogs_pkbuf_t *pkbuf, ogs_nas_qos_flow_descriptions_t *qos_flow_descriptions)
{
    int size = 0;
    uint16_t target;

    ogs_assert(qos_flow_descriptions);
    ogs_assert(qos_flow_descriptions->buffer);

    size = sizeof(target) + qos_flow_descriptions->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(qos_flow_descriptions->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - qos_flow_descriptions->length, qos_flow_descriptions->buffer, qos_flow_descriptions->length);

    ogs_trace("  QOS_FLOW_DESCRIPTIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, qos_flow_descriptions->buffer, qos_flow_descriptions->length);

    return size;
}

/* 9.11.4.13 QoS rules
 * M LV-E 6-65538 */
int ogs_nas_5gs_decode_qos_rules(ogs_nas_qos_rules_t *qos_rules, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    qos_rules->length = be16toh(len_be);
    qos_rules->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + qos_rules->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  QOS_RULES - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)qos_rules->buffer, qos_rules->length);

    return size;
}

int ogs_nas_5gs_encode_qos_rules(ogs_pkbuf_t *pkbuf, ogs_nas_qos_rules_t *qos_rules)
{
    int size = 0;
    uint16_t target;

    ogs_assert(qos_rules);
    ogs_assert(qos_rules->buffer);

    size = sizeof(target) + qos_rules->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(qos_rules->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - qos_rules->length, qos_rules->buffer, qos_rules->length);

    ogs_trace("  QOS_RULES - ");
    ogs_log_hexdump(OGS_LOG_TRACE, qos_rules->buffer, qos_rules->length);

    return size;
}

/* 9.11.4.14 Session-AMBR
 * M LV 7 */
int ogs_nas_5gs_decode_session_ambr(ogs_nas_session_ambr_t *session_ambr, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    session_ambr->length = *pkbuf->data;
    size = sizeof(uint8_t) + session_ambr->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*session_ambr) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(session_ambr, pkbuf->data - size, size);

    if (size != (int)sizeof(*session_ambr)) {
        ogs_error("Invalid Session-AMBR length [%d]",
                session_ambr->length);
        return -1;
    }

    session_ambr->downlink.value = be16toh(session_ambr->downlink.value);
    session_ambr->uplink.value = be16toh(session_ambr->uplink.value);

    ogs_trace("  SESSION_AMBR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_session_ambr(ogs_pkbuf_t *pkbuf, ogs_nas_session_ambr_t *session_ambr)
{
    int size = session_ambr->length + sizeof(session_ambr->length);
    ogs_nas_session_ambr_t target;

    if (sizeof(ogs_nas_session_ambr_t) < size) {
       ogs_error("SESSION_AMBR too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, session_ambr, sizeof(ogs_nas_session_ambr_t));
    target.downlink.value = htobe16(session_ambr->downlink.value);
    target.uplink.value = htobe16(session_ambr->uplink.value);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SESSION_AMBR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.15 SM PDU DN request container
 * O TLV 3-255 */
int ogs_nas_5gs_decode_sm_pdu_dn_request_container(ogs_nas_sm_pdu_dn_request_container_t *sm_pdu_dn_request_container, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    sm_pdu_dn_request_container->length = *pkbuf->data;
    size = sizeof(uint8_t) + sm_pdu_dn_request_container->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*sm_pdu_dn_request_container) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(sm_pdu_dn_request_container, pkbuf->data - size, size);

    ogs_trace("  SM_PDU_DN_REQUEST_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_sm_pdu_dn_request_container(ogs_pkbuf_t *pkbuf, ogs_nas_sm_pdu_dn_request_container_t *sm_pdu_dn_request_container)
{
    int size = sm_pdu_dn_request_container->length + sizeof(sm_pdu_dn_request_container->length);
    ogs_nas_sm_pdu_dn_request_container_t target;

    if (sizeof(ogs_nas_sm_pdu_dn_request_container_t) < size) {
       ogs_error("SM_PDU_DN_REQUEST_CONTAINER too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, sm_pdu_dn_request_container, sizeof(ogs_nas_sm_pdu_dn_request_container_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SM_PDU_DN_REQUEST_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.16 SSC mode
 * O TV 1 */
int ogs_nas_5gs_decode_ssc_mode(ogs_nas_ssc_mode_t *ssc_mode, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_ssc_mode_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(ssc_mode, pkbuf->data - size, size);

    ogs_trace("  SSC_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ssc_mode(ogs_pkbuf_t *pkbuf, ogs_nas_ssc_mode_t *ssc_mode)
{
    int size = sizeof(ogs_nas_ssc_mode_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, ssc_mode, size);

    ogs_trace("  SSC_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.17 Re-attempt indicator
 * O TLV 3 */
int ogs_nas_5gs_decode_re_attempt_indicator(ogs_nas_re_attempt_indicator_t *re_attempt_indicator, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    re_attempt_indicator->length = *pkbuf->data;
    size = sizeof(uint8_t) + re_attempt_indicator->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*re_attempt_indicator) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(re_attempt_indicator, pkbuf->data - size, size);

    ogs_trace("  RE_ATTEMPT_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_re_attempt_indicator(ogs_pkbuf_t *pkbuf, ogs_nas_re_attempt_indicator_t *re_attempt_indicator)
{
    int size = re_attempt_indicator->length + sizeof(re_attempt_indicator->length);
    ogs_nas_re_attempt_indicator_t target;

    if (sizeof(ogs_nas_re_attempt_indicator_t) < size) {
       ogs_error("RE_ATTEMPT_INDICATOR too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, re_attempt_indicator, sizeof(ogs_nas_re_attempt_indicator_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  RE_ATTEMPT_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.18 5GSM network feature support
 * O TLV 3-15 */
int ogs_nas_5gs_decode_5gsm_network_feature_support(ogs_nas_5gsm_network_feature_support_t *gsm_network_feature_support, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gsm_network_feature_support->length = *pkbuf->data;
    size = sizeof(uint8_t) + gsm_network_feature_support->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gsm_network_feature_support) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gsm_network_feature_support, pkbuf->data - size, size);

    ogs_trace("  5GSM_NETWORK_FEATURE_SUPPORT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gsm_network_feature_support(ogs_pkbuf_t *pkbuf, ogs_nas_5gsm_network_feature_support_t *gsm_network_feature_support)
{
    int size = gsm_network_feature_support->length + sizeof(gsm_network_feature_support->length);
    ogs_nas_5gsm_network_feature_support_t target;

    if (sizeof(ogs_nas_5gsm_network_feature_support_t) < size) {
       ogs_error("5GSM_NETWORK_FEATURE_SUPPORT too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gsm_network_feature_support, sizeof(ogs_nas_5gsm_network_feature_support_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GSM_NETWORK_FEATURE_SUPPORT - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.2 5GSM cause
 * O TV 2 */
int ogs_nas_5gs_decode_5gsm_cause(ogs_nas_5gsm_cause_t *gsm_cause, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_5gsm_cause_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(gsm_cause, pkbuf->data - size, size);

    ogs_trace("  5GSM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gsm_cause(ogs_pkbuf_t *pkbuf, ogs_nas_5gsm_cause_t *gsm_cause)
{
    int size = sizeof(ogs_nas_5gsm_cause_t);
    ogs_nas_5gsm_cause_t target;

    memcpy(&target, gsm_cause, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GSM_CAUSE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.20 Serving PLMN rate control
 * O TLV 4 */
int ogs_nas_5gs_decode_serving_plmn_rate_control(ogs_nas_serving_plmn_rate_control_t *serving_plmn_rate_control, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    serving_plmn_rate_control->length = *pkbuf->data;
    size = sizeof(uint8_t) + serving_plmn_rate_control->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*serving_plmn_rate_control) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(serving_plmn_rate_control, pkbuf->data - size, size);

    ogs_trace("  SERVING_PLMN_RATE_CONTROL - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_serving_plmn_rate_control(ogs_pkbuf_t *pkbuf, ogs_nas_serving_plmn_rate_control_t *serving_plmn_rate_control)
{
    int size = serving_plmn_rate_control->length + sizeof(serving_plmn_rate_control->length);
    ogs_nas_serving_plmn_rate_control_t target;

    if (sizeof(ogs_nas_serving_plmn_rate_control_t) < size) {
       ogs_error("SERVING_PLMN_RATE_CONTROL too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, serving_plmn_rate_control, sizeof(ogs_nas_serving_plmn_rate_control_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  SERVING_PLMN_RATE_CONTROL - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.21 5GSM congestion re-attempt indicator
 * O TLV 3 */
int ogs_nas_5gs_decode_5gsm_congestion_re_attempt_indicator(ogs_nas_5gsm_congestion_re_attempt_indicator_t *gsm_congestion_re_attempt_indicator, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    gsm_congestion_re_attempt_indicator->length = *pkbuf->data;
    size = sizeof(uint8_t) + gsm_congestion_re_attempt_indicator->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*gsm_congestion_re_attempt_indicator) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(gsm_congestion_re_attempt_indicator, pkbuf->data - size, size);

    ogs_trace("  5GSM_CONGESTION_RE_ATTEMPT_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_5gsm_congestion_re_attempt_indicator(ogs_pkbuf_t *pkbuf, ogs_nas_5gsm_congestion_re_attempt_indicator_t *gsm_congestion_re_attempt_indicator)
{
    int size = gsm_congestion_re_attempt_indicator->length + sizeof(gsm_congestion_re_attempt_indicator->length);
    ogs_nas_5gsm_congestion_re_attempt_indicator_t target;

    if (sizeof(ogs_nas_5gsm_congestion_re_attempt_indicator_t) < size) {
       ogs_error("5GSM_CONGESTION_RE_ATTEMPT_INDICATOR too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, gsm_congestion_re_attempt_indicator, sizeof(ogs_nas_5gsm_congestion_re_attempt_indicator_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  5GSM_CONGESTION_RE_ATTEMPT_INDICATOR - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.22 ATSSS container
 * O TLV-E 3-65538 */
int ogs_nas_5gs_decode_atsss_container(ogs_nas_atsss_container_t *atsss_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    atsss_container->length = be16toh(len_be);
    atsss_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + atsss_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  ATSSS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)atsss_container->buffer, atsss_container->length);

    return size;
}

int ogs_nas_5gs_encode_atsss_container(ogs_pkbuf_t *pkbuf, ogs_nas_atsss_container_t *atsss_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(atsss_container);
    ogs_assert(atsss_container->buffer);

    size = sizeof(target) + atsss_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(atsss_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - atsss_container->length, atsss_container->buffer, atsss_container->length);

    ogs_trace("  ATSSS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, atsss_container->buffer, atsss_container->length);

    return size;
}

/* 9.11.4.23 Control plane only indication
 * O TV 1 */
int ogs_nas_5gs_decode_control_plane_only_indication(ogs_nas_control_plane_only_indication_t *control_plane_only_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_control_plane_only_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(control_plane_only_indication, pkbuf->data - size, size);

    ogs_trace("  CONTROL_PLANE_ONLY_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_control_plane_only_indication(ogs_pkbuf_t *pkbuf, ogs_nas_control_plane_only_indication_t *control_plane_only_indication)
{
    int size = sizeof(ogs_nas_control_plane_only_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, control_plane_only_indication, size);

    ogs_trace("  CONTROL_PLANE_ONLY_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.24 IP header compression configuration
 * O TLV 5-257 */
int ogs_nas_5gs_decode_ip_header_compression_configuration(ogs_nas_ip_header_compression_configuration_t *ip_header_compression_configuration, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ip_header_compression_configuration->length = *pkbuf->data;
    size = sizeof(uint8_t) + ip_header_compression_configuration->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ip_header_compression_configuration) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ip_header_compression_configuration, pkbuf->data - size, size);

    ogs_trace("  IP_HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ip_header_compression_configuration(ogs_pkbuf_t *pkbuf, ogs_nas_ip_header_compression_configuration_t *ip_header_compression_configuration)
{
    int size = ip_header_compression_configuration->length + sizeof(ip_header_compression_configuration->length);
    ogs_nas_ip_header_compression_configuration_t target;

    if (sizeof(ogs_nas_ip_header_compression_configuration_t) < size) {
       ogs_error("IP_HEADER_COMPRESSION_CONFIGURATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ip_header_compression_configuration, sizeof(ogs_nas_ip_header_compression_configuration_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  IP_HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.24 Header compression configuration
 * O TLV 5-257 */
int ogs_nas_5gs_decode_header_compression_configuration(ogs_nas_header_compression_configuration_t *header_compression_configuration, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    header_compression_configuration->length = *pkbuf->data;
    size = sizeof(uint8_t) + header_compression_configuration->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*header_compression_configuration) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(header_compression_configuration, pkbuf->data - size, size);

    header_compression_configuration->max_cid = be16toh(header_compression_configuration->max_cid);

    ogs_trace("  HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_header_compression_configuration(ogs_pkbuf_t *pkbuf, ogs_nas_header_compression_configuration_t *header_compression_configuration)
{
    int size = header_compression_configuration->length + sizeof(header_compression_configuration->length);
    ogs_nas_header_compression_configuration_t target;

    if (sizeof(ogs_nas_header_compression_configuration_t) < size) {
       ogs_error("HEADER_COMPRESSION_CONFIGURATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, header_compression_configuration, sizeof(ogs_nas_header_compression_configuration_t));
    target.max_cid = htobe16(header_compression_configuration->max_cid);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.25 DS-TT Ethernet port MAC address
 * O TLV 8 */
int ogs_nas_5gs_decode_ds_tt_ethernet_port_mac_address(ogs_nas_ds_tt_ethernet_port_mac_address_t *ds_tt_ethernet_port_mac_address, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ds_tt_ethernet_port_mac_address->length = *pkbuf->data;
    size = sizeof(uint8_t) + ds_tt_ethernet_port_mac_address->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ds_tt_ethernet_port_mac_address) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ds_tt_ethernet_port_mac_address, pkbuf->data - size, size);

    ogs_trace("  DS_TT_ETHERNET_PORT_MAC_ADDRESS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ds_tt_ethernet_port_mac_address(ogs_pkbuf_t *pkbuf, ogs_nas_ds_tt_ethernet_port_mac_address_t *ds_tt_ethernet_port_mac_address)
{
    int size = ds_tt_ethernet_port_mac_address->length + sizeof(ds_tt_ethernet_port_mac_address->length);
    ogs_nas_ds_tt_ethernet_port_mac_address_t target;

    if (sizeof(ogs_nas_ds_tt_ethernet_port_mac_address_t) < size) {
       ogs_error("DS_TT_ETHERNET_PORT_MAC_ADDRESS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ds_tt_ethernet_port_mac_address, sizeof(ogs_nas_ds_tt_ethernet_port_mac_address_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  DS_TT_ETHERNET_PORT_MAC_ADDRESS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.26 UE-DS-TT residence time
 * O TLV 10 */
int ogs_nas_5gs_decode_ue_ds_tt_residence_time(ogs_nas_ue_ds_tt_residence_time_t *ue_ds_tt_residence_time, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ue_ds_tt_residence_time->length = *pkbuf->data;
    size = sizeof(uint8_t) + ue_ds_tt_residence_time->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ue_ds_tt_residence_time) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ue_ds_tt_residence_time, pkbuf->data - size, size);

    ogs_trace("  UE_DS_TT_RESIDENCE_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ue_ds_tt_residence_time(ogs_pkbuf_t *pkbuf, ogs_nas_ue_ds_tt_residence_time_t *ue_ds_tt_residence_time)
{
    int size = ue_ds_tt_residence_time->length + sizeof(ue_ds_tt_residence_time->length);
    ogs_nas_ue_ds_tt_residence_time_t target;

    if (sizeof(ogs_nas_ue_ds_tt_residence_time_t) < size) {
       ogs_error("UE_DS_TT_RESIDENCE_TIME too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ue_ds_tt_residence_time, sizeof(ogs_nas_ue_ds_tt_residence_time_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  UE_DS_TT_RESIDENCE_TIME - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.27 Port management information container
 * O TLV-E 8-65538 */
int ogs_nas_5gs_decode_port_management_information_container(ogs_nas_port_management_information_container_t *port_management_information_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    port_management_information_container->length = be16toh(len_be);
    port_management_information_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + port_management_information_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  PORT_MANAGEMENT_INFORMATION_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)port_management_information_container->buffer, port_management_information_container->length);

    return size;
}

int ogs_nas_5gs_encode_port_management_information_container(ogs_pkbuf_t *pkbuf, ogs_nas_port_management_information_container_t *port_management_information_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(port_management_information_container);
    ogs_assert(port_management_information_container->buffer);

    size = sizeof(target) + port_management_information_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(port_management_information_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - port_management_information_container->length, port_management_information_container->buffer, port_management_information_container->length);

    ogs_trace("  PORT_MANAGEMENT_INFORMATION_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, port_management_information_container->buffer, port_management_information_container->length);

    return size;
}

/* 9.11.4.28 Ethernet header compression configuration
 * O TLV 3 */
int ogs_nas_5gs_decode_ethernet_header_compression_configuration(ogs_nas_ethernet_header_compression_configuration_t *ethernet_header_compression_configuration, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ethernet_header_compression_configuration->length = *pkbuf->data;
    size = sizeof(uint8_t) + ethernet_header_compression_configuration->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ethernet_header_compression_configuration) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ethernet_header_compression_configuration, pkbuf->data - size, size);

    ogs_trace("  ETHERNET_HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ethernet_header_compression_configuration(ogs_pkbuf_t *pkbuf, ogs_nas_ethernet_header_compression_configuration_t *ethernet_header_compression_configuration)
{
    int size = ethernet_header_compression_configuration->length + sizeof(ethernet_header_compression_configuration->length);
    ogs_nas_ethernet_header_compression_configuration_t target;

    if (sizeof(ogs_nas_ethernet_header_compression_configuration_t) < size) {
       ogs_error("ETHERNET_HEADER_COMPRESSION_CONFIGURATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ethernet_header_compression_configuration, sizeof(ogs_nas_ethernet_header_compression_configuration_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ETHERNET_HEADER_COMPRESSION_CONFIGURATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.3 Always-on PDU session indication
 * O TV 1 */
int ogs_nas_5gs_decode_always_on_pdu_session_indication(ogs_nas_always_on_pdu_session_indication_t *always_on_pdu_session_indication, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_always_on_pdu_session_indication_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(always_on_pdu_session_indication, pkbuf->data - size, size);

    ogs_trace("  ALWAYS_ON_PDU_SESSION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_always_on_pdu_session_indication(ogs_pkbuf_t *pkbuf, ogs_nas_always_on_pdu_session_indication_t *always_on_pdu_session_indication)
{
    int size = sizeof(ogs_nas_always_on_pdu_session_indication_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, always_on_pdu_session_indication, size);

    ogs_trace("  ALWAYS_ON_PDU_SESSION_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.30 Requested MBS container
 * O TLV-E 8-65538 */
int ogs_nas_5gs_decode_requested_mbs_container(ogs_nas_requested_mbs_container_t *requested_mbs_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    requested_mbs_container->length = be16toh(len_be);
    requested_mbs_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + requested_mbs_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  REQUESTED_MBS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)requested_mbs_container->buffer, requested_mbs_container->length);

    return size;
}

int ogs_nas_5gs_encode_requested_mbs_container(ogs_pkbuf_t *pkbuf, ogs_nas_requested_mbs_container_t *requested_mbs_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(requested_mbs_container);
    ogs_assert(requested_mbs_container->buffer);

    size = sizeof(target) + requested_mbs_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(requested_mbs_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - requested_mbs_container->length, requested_mbs_container->buffer, requested_mbs_container->length);

    ogs_trace("  REQUESTED_MBS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, requested_mbs_container->buffer, requested_mbs_container->length);

    return size;
}

/* 9.11.4.31 Received MBS container
 * O TLV-E 9-65538 */
int ogs_nas_5gs_decode_received_mbs_container(ogs_nas_received_mbs_container_t *received_mbs_container, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    received_mbs_container->length = be16toh(len_be);
    received_mbs_container->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + received_mbs_container->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  RECEIVED_MBS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)received_mbs_container->buffer, received_mbs_container->length);

    return size;
}

int ogs_nas_5gs_encode_received_mbs_container(ogs_pkbuf_t *pkbuf, ogs_nas_received_mbs_container_t *received_mbs_container)
{
    int size = 0;
    uint16_t target;

    ogs_assert(received_mbs_container);
    ogs_assert(received_mbs_container->buffer);

    size = sizeof(target) + received_mbs_container->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(received_mbs_container->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - received_mbs_container->length, received_mbs_container->buffer, received_mbs_container->length);

    ogs_trace("  RECEIVED_MBS_CONTAINER - ");
    ogs_log_hexdump(OGS_LOG_TRACE, received_mbs_container->buffer, received_mbs_container->length);

    return size;
}

/* 9.11.4.32 PDU session pair ID
 * O TLV 3 */
int ogs_nas_5gs_decode_pdu_session_pair_id(ogs_nas_pdu_session_pair_id_t *pdu_session_pair_id, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    pdu_session_pair_id->length = *pkbuf->data;
    size = sizeof(uint8_t) + pdu_session_pair_id->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*pdu_session_pair_id) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(pdu_session_pair_id, pkbuf->data - size, size);

    ogs_trace("  PDU_SESSION_PAIR_ID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_pdu_session_pair_id(ogs_pkbuf_t *pkbuf, ogs_nas_pdu_session_pair_id_t *pdu_session_pair_id)
{
    int size = pdu_session_pair_id->length + sizeof(pdu_session_pair_id->length);
    ogs_nas_pdu_session_pair_id_t target;

    if (sizeof(ogs_nas_pdu_session_pair_id_t) < size) {
       ogs_error("PDU_SESSION_PAIR_ID too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, pdu_session_pair_id, sizeof(ogs_nas_pdu_session_pair_id_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  PDU_SESSION_PAIR_ID - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.33 RSN
 * O TLV 3 */
int ogs_nas_5gs_decode_rsn(ogs_nas_rsn_t *rsn, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    rsn->length = *pkbuf->data;
    size = sizeof(uint8_t) + rsn->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*rsn) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(rsn, pkbuf->data - size, size);

    ogs_trace("  RSN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_rsn(ogs_pkbuf_t *pkbuf, ogs_nas_rsn_t *rsn)
{
    int size = rsn->length + sizeof(rsn->length);
    ogs_nas_rsn_t target;

    if (sizeof(ogs_nas_rsn_t) < size) {
       ogs_error("RSN too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, rsn, sizeof(ogs_nas_rsn_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  RSN - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.36 N3QAI
 * O TLV-E 9-n */
int ogs_nas_5gs_decode_n3qai(ogs_nas_n3qai_t *n3qai, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    n3qai->length = be16toh(len_be);
    n3qai->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + n3qai->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  N3QAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)n3qai->buffer, n3qai->length);

    return size;
}

int ogs_nas_5gs_encode_n3qai(ogs_pkbuf_t *pkbuf, ogs_nas_n3qai_t *n3qai)
{
    int size = 0;
    uint16_t target;

    ogs_assert(n3qai);
    ogs_assert(n3qai->buffer);

    size = sizeof(target) + n3qai->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(n3qai->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - n3qai->length, n3qai->buffer, n3qai->length);

    ogs_trace("  N3QAI - ");
    ogs_log_hexdump(OGS_LOG_TRACE, n3qai->buffer, n3qai->length);

    return size;
}

/* 9.11.4.37 Non-3GPP delay budget
 * O TLV-E 6-n */
int ogs_nas_5gs_decode_non_3gpp_delay_budget(ogs_nas_non_3gpp_delay_budget_t *non_3gpp_delay_budget, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    non_3gpp_delay_budget->length = be16toh(len_be);
    non_3gpp_delay_budget->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + non_3gpp_delay_budget->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  NON_3GPP_DELAY_BUDGET - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)non_3gpp_delay_budget->buffer, non_3gpp_delay_budget->length);

    return size;
}

int ogs_nas_5gs_encode_non_3gpp_delay_budget(ogs_pkbuf_t *pkbuf, ogs_nas_non_3gpp_delay_budget_t *non_3gpp_delay_budget)
{
    int size = 0;
    uint16_t target;

    ogs_assert(non_3gpp_delay_budget);
    ogs_assert(non_3gpp_delay_budget->buffer);

    size = sizeof(target) + non_3gpp_delay_budget->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(non_3gpp_delay_budget->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - non_3gpp_delay_budget->length, non_3gpp_delay_budget->buffer, non_3gpp_delay_budget->length);

    ogs_trace("  NON_3GPP_DELAY_BUDGET - ");
    ogs_log_hexdump(OGS_LOG_TRACE, non_3gpp_delay_budget->buffer, non_3gpp_delay_budget->length);

    return size;
}

/* 9.11.4.38 URSP rule enforcement reports
 * O TLV 4-n */
int ogs_nas_5gs_decode_ursp_rule_enforcement_reports(ogs_nas_ursp_rule_enforcement_reports_t *ursp_rule_enforcement_reports, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ursp_rule_enforcement_reports->length = *pkbuf->data;
    size = sizeof(uint8_t) + ursp_rule_enforcement_reports->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ursp_rule_enforcement_reports) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ursp_rule_enforcement_reports, pkbuf->data - size, size);

    ogs_trace("  URSP_RULE_ENFORCEMENT_REPORTS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ursp_rule_enforcement_reports(ogs_pkbuf_t *pkbuf, ogs_nas_ursp_rule_enforcement_reports_t *ursp_rule_enforcement_reports)
{
    int size = ursp_rule_enforcement_reports->length + sizeof(ursp_rule_enforcement_reports->length);
    ogs_nas_ursp_rule_enforcement_reports_t target;

    if (sizeof(ogs_nas_ursp_rule_enforcement_reports_t) < size) {
       ogs_error("URSP_RULE_ENFORCEMENT_REPORTS too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ursp_rule_enforcement_reports, sizeof(ogs_nas_ursp_rule_enforcement_reports_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  URSP_RULE_ENFORCEMENT_REPORTS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.39 Protocol description
 * O TLV-E 6-n */
int ogs_nas_5gs_decode_protocol_description(ogs_nas_protocol_description_t *protocol_description, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    protocol_description->length = be16toh(len_be);
    protocol_description->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + protocol_description->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  PROTOCOL_DESCRIPTION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)protocol_description->buffer, protocol_description->length);

    return size;
}

int ogs_nas_5gs_encode_protocol_description(ogs_pkbuf_t *pkbuf, ogs_nas_protocol_description_t *protocol_description)
{
    int size = 0;
    uint16_t target;

    ogs_assert(protocol_description);
    ogs_assert(protocol_description->buffer);

    size = sizeof(target) + protocol_description->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(protocol_description->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - protocol_description->length, protocol_description->buffer, protocol_description->length);

    ogs_trace("  PROTOCOL_DESCRIPTION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, protocol_description->buffer, protocol_description->length);

    return size;
}

/* 9.11.4.4 Always-on PDU session requested
 * O TV 1 */
int ogs_nas_5gs_decode_always_on_pdu_session_requested(ogs_nas_always_on_pdu_session_requested_t *always_on_pdu_session_requested, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_always_on_pdu_session_requested_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(always_on_pdu_session_requested, pkbuf->data - size, size);

    ogs_trace("  ALWAYS_ON_PDU_SESSION_REQUESTED - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_always_on_pdu_session_requested(ogs_pkbuf_t *pkbuf, ogs_nas_always_on_pdu_session_requested_t *always_on_pdu_session_requested)
{
    int size = sizeof(ogs_nas_always_on_pdu_session_requested_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, always_on_pdu_session_requested, size);

    ogs_trace("  ALWAYS_ON_PDU_SESSION_REQUESTED - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.40 ECN marking for L4S indication
 * O TLV 2-257 */
int ogs_nas_5gs_decode_ecn_marking_for_l4s_indication(ogs_nas_ecn_marking_for_l4s_indication_t *ecn_marking_for_l4s_indication, ogs_pkbuf_t *pkbuf)
{
    int size = 0;
    if (pkbuf->len < sizeof(uint8_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    ecn_marking_for_l4s_indication->length = *pkbuf->data;
    size = sizeof(uint8_t) + ecn_marking_for_l4s_indication->length;

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    if (sizeof(*ecn_marking_for_l4s_indication) < size) {
        ogs_error("IE size too big [size:%d]", (int)size);
        return -1;
    }

    memcpy(ecn_marking_for_l4s_indication, pkbuf->data - size, size);

    ogs_trace("  ECN_MARKING_FOR_L4S_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_ecn_marking_for_l4s_indication(ogs_pkbuf_t *pkbuf, ogs_nas_ecn_marking_for_l4s_indication_t *ecn_marking_for_l4s_indication)
{
    int size = ecn_marking_for_l4s_indication->length + sizeof(ecn_marking_for_l4s_indication->length);
    ogs_nas_ecn_marking_for_l4s_indication_t target;

    if (sizeof(ogs_nas_ecn_marking_for_l4s_indication_t) < size) {
       ogs_error("ECN_MARKING_FOR_L4S_INDICATION too long [size:%d]", (int)size);
       return -1;
    }

    memcpy(&target, ecn_marking_for_l4s_indication, sizeof(ogs_nas_ecn_marking_for_l4s_indication_t));
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  ECN_MARKING_FOR_L4S_INDICATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.41 Non-3GPP device information
 * O TLV-E 7-n */
int ogs_nas_5gs_decode_non_3gpp_device_information(ogs_nas_non_3gpp_device_information_t *non_3gpp_device_information, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    non_3gpp_device_information->length = be16toh(len_be);
    non_3gpp_device_information->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + non_3gpp_device_information->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  NON_3GPP_DEVICE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)non_3gpp_device_information->buffer, non_3gpp_device_information->length);

    return size;
}

int ogs_nas_5gs_encode_non_3gpp_device_information(ogs_pkbuf_t *pkbuf, ogs_nas_non_3gpp_device_information_t *non_3gpp_device_information)
{
    int size = 0;
    uint16_t target;

    ogs_assert(non_3gpp_device_information);
    ogs_assert(non_3gpp_device_information->buffer);

    size = sizeof(target) + non_3gpp_device_information->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(non_3gpp_device_information->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - non_3gpp_device_information->length, non_3gpp_device_information->buffer, non_3gpp_device_information->length);

    ogs_trace("  NON_3GPP_DEVICE_INFORMATION - ");
    ogs_log_hexdump(OGS_LOG_TRACE, non_3gpp_device_information->buffer, non_3gpp_device_information->length);

    return size;
}

/* 9.11.4.5 Allowed SSC mode
 * O TV 1 */
int ogs_nas_5gs_decode_allowed_ssc_mode(ogs_nas_allowed_ssc_mode_t *allowed_ssc_mode, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_allowed_ssc_mode_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(allowed_ssc_mode, pkbuf->data - size, size);

    ogs_trace("  ALLOWED_SSC_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_allowed_ssc_mode(ogs_pkbuf_t *pkbuf, ogs_nas_allowed_ssc_mode_t *allowed_ssc_mode)
{
    int size = sizeof(ogs_nas_allowed_ssc_mode_t);

    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, allowed_ssc_mode, size);

    ogs_trace("  ALLOWED_SSC_MODE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.6 Extended protocol configuration options
 * O TLV-E 4-65538 */
int ogs_nas_5gs_decode_extended_protocol_configuration_options(ogs_nas_extended_protocol_configuration_options_t *extended_protocol_configuration_options, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    extended_protocol_configuration_options->length = be16toh(len_be);
    extended_protocol_configuration_options->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + extended_protocol_configuration_options->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)extended_protocol_configuration_options->buffer, extended_protocol_configuration_options->length);

    return size;
}

int ogs_nas_5gs_encode_extended_protocol_configuration_options(ogs_pkbuf_t *pkbuf, ogs_nas_extended_protocol_configuration_options_t *extended_protocol_configuration_options)
{
    int size = 0;
    uint16_t target;

    ogs_assert(extended_protocol_configuration_options);
    ogs_assert(extended_protocol_configuration_options->buffer);

    size = sizeof(target) + extended_protocol_configuration_options->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(extended_protocol_configuration_options->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - extended_protocol_configuration_options->length, extended_protocol_configuration_options->buffer, extended_protocol_configuration_options->length);

    ogs_trace("  EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, extended_protocol_configuration_options->buffer, extended_protocol_configuration_options->length);

    return size;
}

/* 9.11.4.7 Integrity protection maximum data rate
 * M V 2 */
int ogs_nas_5gs_decode_integrity_protection_maximum_data_rate(ogs_nas_integrity_protection_maximum_data_rate_t *integrity_protection_maximum_data_rate, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_integrity_protection_maximum_data_rate_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(integrity_protection_maximum_data_rate, pkbuf->data - size, size);

    ogs_trace("  INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_integrity_protection_maximum_data_rate(ogs_pkbuf_t *pkbuf, ogs_nas_integrity_protection_maximum_data_rate_t *integrity_protection_maximum_data_rate)
{
    int size = sizeof(ogs_nas_integrity_protection_maximum_data_rate_t);
    ogs_nas_integrity_protection_maximum_data_rate_t target;

    memcpy(&target, integrity_protection_maximum_data_rate, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

/* 9.11.4.8 Mapped EPS bearer contexts
 * O TLV-E 7-65538 */
int ogs_nas_5gs_decode_mapped_eps_bearer_contexts(ogs_nas_mapped_eps_bearer_contexts_t *mapped_eps_bearer_contexts, ogs_pkbuf_t *pkbuf)
{
    size_t size = 0;
    uint16_t len_be;

    if (pkbuf->len < sizeof(uint16_t)) {
       ogs_error("Not enough pkbuf [len:%d]", pkbuf->len);
       return -1;
    }

    memcpy(&len_be, pkbuf->data, sizeof(uint16_t));
    mapped_eps_bearer_contexts->length = be16toh(len_be);
    mapped_eps_bearer_contexts->buffer = pkbuf->data + sizeof(uint16_t);

    size = sizeof(uint16_t) + mapped_eps_bearer_contexts->length;
    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%zu]", size);
       return -1;
    }

    ogs_trace("  MAPPED_EPS_BEARER_CONTEXTS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, (void*)mapped_eps_bearer_contexts->buffer, mapped_eps_bearer_contexts->length);

    return size;
}

int ogs_nas_5gs_encode_mapped_eps_bearer_contexts(ogs_pkbuf_t *pkbuf, ogs_nas_mapped_eps_bearer_contexts_t *mapped_eps_bearer_contexts)
{
    int size = 0;
    uint16_t target;

    ogs_assert(mapped_eps_bearer_contexts);
    ogs_assert(mapped_eps_bearer_contexts->buffer);

    size = sizeof(target) + mapped_eps_bearer_contexts->length;
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    target = htobe16(mapped_eps_bearer_contexts->length);
    memcpy(pkbuf->data - size, &target, sizeof(target));
    memcpy(pkbuf->data - mapped_eps_bearer_contexts->length, mapped_eps_bearer_contexts->buffer, mapped_eps_bearer_contexts->length);

    ogs_trace("  MAPPED_EPS_BEARER_CONTEXTS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, mapped_eps_bearer_contexts->buffer, mapped_eps_bearer_contexts->length);

    return size;
}

/* 9.11.4.9 Maximum number of supported packet filters
 * O TV 3 */
int ogs_nas_5gs_decode_maximum_number_of_supported_packet_filters(ogs_nas_maximum_number_of_supported_packet_filters_t *maximum_number_of_supported_packet_filters, ogs_pkbuf_t *pkbuf)
{
    int size = sizeof(ogs_nas_maximum_number_of_supported_packet_filters_t);

    if (ogs_pkbuf_pull(pkbuf, size) == NULL) {
       ogs_error("ogs_pkbuf_pull() failed [size:%d]", (int)size);
       return -1;
    }

    memcpy(maximum_number_of_supported_packet_filters, pkbuf->data - size, size);

    ogs_trace("  MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

int ogs_nas_5gs_encode_maximum_number_of_supported_packet_filters(ogs_pkbuf_t *pkbuf, ogs_nas_maximum_number_of_supported_packet_filters_t *maximum_number_of_supported_packet_filters)
{
    int size = sizeof(ogs_nas_maximum_number_of_supported_packet_filters_t);
    ogs_nas_maximum_number_of_supported_packet_filters_t target;

    memcpy(&target, maximum_number_of_supported_packet_filters, size);
    if (!ogs_pkbuf_pull(pkbuf, size)) {
        ogs_error("%s: insufficient NAS buffer [required:%d, remaining:%u]",
                __func__, size, pkbuf->len);
        return OGS_ERROR;
    }
    memcpy(pkbuf->data - size, &target, size);

    ogs_trace("  MAXIMUM_NUMBER_OF_SUPPORTED_PACKET_FILTERS - ");
    ogs_log_hexdump(OGS_LOG_TRACE, pkbuf->data - size, size);

    return size;
}

