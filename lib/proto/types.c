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

#include "ogs-proto.h"

#define PLMN_ID_DIGIT1(x) (((x) / 100) % 10)
#define PLMN_ID_DIGIT2(x) (((x) / 10) % 10)
#define PLMN_ID_DIGIT3(x) ((x) % 10)

uint32_t ogs_plmn_id_hexdump(const void *plmn_id)
{
    uint32_t hex;
    ogs_assert(plmn_id);
    memcpy(&hex, plmn_id, sizeof(ogs_plmn_id_t));
    hex = be32toh(hex) >> 8;
    return hex;
}

uint16_t ogs_plmn_id_mcc(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return plmn_id->mcc1 * 100 + plmn_id->mcc2 * 10 + plmn_id->mcc3;
}
uint16_t ogs_plmn_id_mnc(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return plmn_id->mnc1 == 0xf ? plmn_id->mnc2 * 10 + plmn_id->mnc3 :
        plmn_id->mnc1 * 100 + plmn_id->mnc2 * 10 + plmn_id->mnc3;
}
uint16_t ogs_plmn_id_mnc_len(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return plmn_id->mnc1 == 0xf ? 2 : 3;
}

void *ogs_plmn_id_build(ogs_plmn_id_t *plmn_id,
        uint16_t mcc, uint16_t mnc, uint16_t mnc_len)
{
    ogs_assert(plmn_id);

    plmn_id->mcc1 = PLMN_ID_DIGIT1(mcc);
    plmn_id->mcc2 = PLMN_ID_DIGIT2(mcc);
    plmn_id->mcc3 = PLMN_ID_DIGIT3(mcc);

    if (mnc_len == 2)
        plmn_id->mnc1 = 0xf;
    else
        plmn_id->mnc1 = PLMN_ID_DIGIT1(mnc);

    plmn_id->mnc2 = PLMN_ID_DIGIT2(mnc);
    plmn_id->mnc3 = PLMN_ID_DIGIT3(mnc);

    return plmn_id;
}

void *ogs_nas_from_plmn_id(
        ogs_nas_plmn_id_t *ogs_nas_plmn_id, const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(ogs_nas_plmn_id);
    ogs_assert(plmn_id);

    memcpy(ogs_nas_plmn_id, plmn_id, OGS_PLMN_ID_LEN);
    if (plmn_id->mnc1 != 0xf) {
        ogs_nas_plmn_id->mnc1 = plmn_id->mnc1;
        ogs_nas_plmn_id->mnc2 = plmn_id->mnc2;
        ogs_nas_plmn_id->mnc3 = plmn_id->mnc3;
    }
    return ogs_nas_plmn_id;
}
void *ogs_nas_to_plmn_id(
        ogs_plmn_id_t *plmn_id, const ogs_nas_plmn_id_t *ogs_nas_plmn_id)
{
    ogs_assert(plmn_id);
    ogs_assert(ogs_nas_plmn_id);

    memcpy(plmn_id, ogs_nas_plmn_id, OGS_PLMN_ID_LEN);
    if (plmn_id->mnc1 != 0xf) {
        plmn_id->mnc1 = ogs_nas_plmn_id->mnc1;
        plmn_id->mnc2 = ogs_nas_plmn_id->mnc2;
        plmn_id->mnc3 = ogs_nas_plmn_id->mnc3;
    }
    return plmn_id;
}

char *ogs_plmn_id_mcc_string(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return ogs_msprintf("%03d", ogs_plmn_id_mcc(plmn_id));
}

char *ogs_plmn_id_mnc_string(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    if (ogs_plmn_id_mnc_len(plmn_id) == 2)
        return ogs_msprintf("%02d", ogs_plmn_id_mnc(plmn_id));
    else
        return ogs_msprintf("%03d", ogs_plmn_id_mnc(plmn_id));
}

char *ogs_plmn_id_to_string(const ogs_plmn_id_t *plmn_id, char *buf)
{
    ogs_assert(plmn_id);
    ogs_assert(buf);

    if (ogs_plmn_id_mnc_len(plmn_id) == 2)
        ogs_snprintf(buf, OGS_PLMNIDSTRLEN, "%03d%02d",
                ogs_plmn_id_mcc(plmn_id), ogs_plmn_id_mnc(plmn_id));
    else
        ogs_snprintf(buf, OGS_PLMNIDSTRLEN, "%03d%03d",
                ogs_plmn_id_mcc(plmn_id), ogs_plmn_id_mnc(plmn_id));

    return buf;
}

#define FQDN_3GPPNETWORK_ORG ".3gppnetwork.org"
#define FQDN_GPRS ".gprs"
#define FQDN_MCC ".mcc"
#define FQDN_MNC ".mnc"

char *ogs_serving_network_name_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return ogs_msprintf("5G:mnc%03d.mcc%03d" FQDN_3GPPNETWORK_ORG,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_home_network_domain_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return ogs_msprintf("5gc.mnc%03d.mcc%03d" FQDN_3GPPNETWORK_ORG,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_epc_domain_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    ogs_assert(plmn_id);
    return ogs_msprintf("epc.mnc%03d.mcc%03d" FQDN_3GPPNETWORK_ORG,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_nrf_fqdn_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    return ogs_msprintf("nrf.5gc.mnc%03d.mcc%03d" FQDN_3GPPNETWORK_ORG,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_nssf_fqdn_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    return ogs_msprintf("nssf.5gc.mnc%03d.mcc%03d" FQDN_3GPPNETWORK_ORG,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_dnn_oi_from_plmn_id(const ogs_plmn_id_t *plmn_id)
{
    return ogs_msprintf("mnc%03d.mcc%03d" FQDN_GPRS,
            ogs_plmn_id_mnc(plmn_id), ogs_plmn_id_mcc(plmn_id));
}

char *ogs_dnn_oi_from_fqdn(char *fqdn)
{
    char *mnc_pos = NULL;

    ogs_assert(fqdn);

    /* Find ".mnc" from right side */
    mnc_pos = ogs_strrstr(fqdn, FQDN_MNC);
    if (!mnc_pos)
        return NULL;

    /* Ensure minimum required length for parsing */
    if ((mnc_pos + strlen(FQDN_MNC) + 3 + strlen(FQDN_MCC) + 3) >
        fqdn + strlen(fqdn))
        return NULL;

    /* Validate that ".mnc" is followed by 3 digits */
    if (!isdigit(mnc_pos[4]) ||
        !isdigit(mnc_pos[5]) ||
        !isdigit(mnc_pos[6]))
        return NULL;

    /* Check format ".mcc" after MNC */
    if (strncmp(mnc_pos + 7, FQDN_MCC, strlen(FQDN_MCC)) != 0)
        return NULL;

    /* Validate MCC digits */
    if (!isdigit(mnc_pos[11]) ||
        !isdigit(mnc_pos[12]) ||
        !isdigit(mnc_pos[13]))
        return NULL;

    return mnc_pos+1;   /* caller will parse MNC, MCC from here */
}

uint16_t ogs_plmn_id_mcc_from_fqdn(char *fqdn)
{
    char *p = ogs_dnn_oi_from_fqdn(fqdn);
    if (!p) {
        ogs_error("Invalid FQDN [%d:%s]", (int)strlen(fqdn), fqdn);
        return 0;
    }
    return (uint16_t)atoi(p + 10); /* after ".mcc" */
}

uint16_t ogs_plmn_id_mnc_from_fqdn(char *fqdn)
{
    char *p = ogs_dnn_oi_from_fqdn(fqdn);
    if (!p) {
        ogs_error("Invalid FQDN [%d:%s]", (int)strlen(fqdn), fqdn);
        return 0;
    }
    return (uint16_t)atoi(p + 3); /* after "mnc" */
}

uint32_t ogs_amf_id_hexdump(const ogs_amf_id_t *amf_id)
{
    uint32_t hex;

    ogs_assert(amf_id);

    memcpy(&hex, amf_id, sizeof(ogs_amf_id_t));
    hex = be32toh(hex) >> 8;

    return hex;
}

ogs_amf_id_t *ogs_amf_id_from_string(ogs_amf_id_t *amf_id, const char *hex)
{
    char hexbuf[sizeof(ogs_amf_id_t)];

    ogs_assert(amf_id);
    ogs_assert(hex);

    if (ogs_hex_from_string_checked(hex, hexbuf, sizeof(hexbuf)) != OGS_OK) {
        ogs_error("Invalid AMF ID [%s]", hex);
        return NULL;
    }

    amf_id->region = hexbuf[0];
    amf_id->set1 = hexbuf[1];
    amf_id->set2 = (hexbuf[2] & 0xc0) >> 6;
    amf_id->pointer = hexbuf[2] & 0x3f;

    return amf_id;
}

#define OGS_AMFIDSTRLEN    (sizeof(ogs_amf_id_t)*2+1)
char *ogs_amf_id_to_string(const ogs_amf_id_t *amf_id)
{
    char *str = NULL;
    ogs_assert(amf_id);

    str = ogs_calloc(1, OGS_AMFIDSTRLEN);
    if (!str) {
        ogs_error("ogs_calloc() failed");
        return NULL;
    }

    ogs_hex_to_ascii(amf_id, sizeof(ogs_amf_id_t), str, OGS_AMFIDSTRLEN);

    return str;
}

uint8_t ogs_amf_region_id(const ogs_amf_id_t *amf_id)
{
    ogs_assert(amf_id);
    return amf_id->region;
}
uint16_t ogs_amf_set_id(const ogs_amf_id_t *amf_id)
{
    ogs_assert(amf_id);
    return (amf_id->set1 << 2) + amf_id->set2;
}
uint8_t ogs_amf_pointer(const ogs_amf_id_t *amf_id)
{
    ogs_assert(amf_id);
    return amf_id->pointer;
}

ogs_amf_id_t *ogs_amf_id_build(ogs_amf_id_t *amf_id,
        uint8_t region, uint16_t set, uint8_t pointer)
{
    amf_id->region = region;
    amf_id->set1 = set >> 2;
    amf_id->set2 = set & 0x3;
    amf_id->pointer = pointer;

    return amf_id;
}

char *ogs_id_get_type(const char *str)
{
    char *token, *p, *tmp;
    char *type = NULL;

    ogs_assert(str);
    tmp = ogs_strdup(str);
    if (!tmp) {
        ogs_error("ogs_strdup[%s] failed", str);
        goto cleanup;
    }

    p = tmp;
    token = strsep(&p, "-");
    if (!token) {
        ogs_error("strsep[%s] failed", str);
        goto cleanup;
    }
    type = ogs_strdup(token);
    if (!type) {
        ogs_error("ogs_strdup[%s:%s] failed", str, token);
        goto cleanup;
    }

cleanup:
    if (tmp)
        ogs_free(tmp);
    return type;
}

char *ogs_id_get_value(const char *str)
{
    char *token, *p, *tmp;
    char *ueid = NULL;

    ogs_assert(str);
    tmp = ogs_strdup(str);
    if (!tmp) {
        ogs_error("ogs_strdup[%s] failed", str);
        goto cleanup;
    }

    p = tmp;
    token = strsep(&p, "-");
    if (!token) {
        ogs_error("strsep[%s] failed", str);
        goto cleanup;
    }
    token = strsep(&p, "-");
    if (!token) {
        ogs_error("strsep[%s] failed", str);
        goto cleanup;
    }
    ueid = ogs_strdup(token);
    if (!ueid) {
        ogs_error("ogs_strdup[%s:%s] failed", str, token);
        goto cleanup;
    }

cleanup:
    if (tmp)
        ogs_free(tmp);
    return ueid;
}

bool ogs_id_get_type_value(const char *str, char **type, char **value)
{
    ogs_assert(str);
    ogs_assert(type);
    ogs_assert(value);

    *type = ogs_id_get_type(str);
    *value = ogs_id_get_value(str);

    if (!*type || !*value || !strlen(*type) || !strlen(*value)) {
        ogs_error("Identity type or value is missing");
        goto cleanup;
    }

    /* Reject extra '-' components that ogs_id_get_value() ignores. */
    if (strlen(str) != strlen(*type) + 1 + strlen(*value)) {
        ogs_error("Identity contains extra components");
        goto cleanup;
    }

    return true;

cleanup:
    if (*type) {
        ogs_free(*type);
        *type = NULL;
    }
    if (*value) {
        ogs_free(*value);
        *value = NULL;
    }

    return false;
}

bool ogs_bcd_string_is_valid_n(
        const char *bcd, size_t len, int min_len, int max_len)
{
    size_t i;

    ogs_assert(min_len > 0);
    ogs_assert(max_len >= min_len);

    if (!bcd) {
        ogs_warn("Missing BCD string");
        return false;
    }

    if (len < (size_t)min_len || len > (size_t)max_len) {
        ogs_warn("Invalid BCD string length [%zu], expected [%d..%d]",
                len, min_len, max_len);
        return false;
    }

    for (i = 0; i < len; i++) {
        if (bcd[i] < '0' || bcd[i] > '9') {
            ogs_warn("Invalid BCD character [0x%02x] at offset [%zu]",
                    (unsigned char)bcd[i], i);
            return false;
        }
    }

    return true;
}

bool ogs_bcd_string_is_valid(const char *bcd, int max_len)
{
    ogs_assert(bcd);
    ogs_assert(max_len > 0);

    return ogs_bcd_string_is_valid_n(bcd, strlen(bcd), 1, max_len);
}

bool ogs_id_bcd_is_valid(
        const char *str, const char *type, int min_len, int max_len)
{
    size_t type_len;

    ogs_assert(type && type[0]);
    ogs_assert(min_len > 0);
    ogs_assert(max_len >= min_len);

    if (!str) {
        ogs_warn("Missing identity, expected type [%s]", type);
        return false;
    }

    type_len = strlen(type);
    if (strncmp(str, type, type_len) || str[type_len] != '-') {
        ogs_warn("Invalid identity prefix, expected [%s-]", type);
        return false;
    }

    str += type_len + 1;
    return ogs_bcd_string_is_valid_n(str, strlen(str), min_len, max_len);
}

bool ogs_pei_is_valid(const char *pei)
{
    if (!pei) {
        ogs_warn("Missing equipment identity");
        return false;
    }

    if (!strncmp(pei, OGS_ID_PEI_TYPE_IMEI "-",
                sizeof(OGS_ID_PEI_TYPE_IMEI "-") - 1))
        return ogs_id_bcd_is_valid(pei, OGS_ID_PEI_TYPE_IMEI,
                OGS_MAX_IMEI_BCD_LEN, OGS_MAX_IMEI_BCD_LEN);

    if (!strncmp(pei, OGS_ID_SUPI_TYPE_IMEISV "-",
                sizeof(OGS_ID_SUPI_TYPE_IMEISV "-") - 1))
        return ogs_id_bcd_is_valid(pei, OGS_ID_SUPI_TYPE_IMEISV,
                OGS_MAX_IMEISV_BCD_LEN, OGS_MAX_IMEISV_BCD_LEN);

    ogs_warn("Unsupported PEI type; expected imei- or imeisv-");
    return false;
}

bool ogs_pdu_session_id_is_valid(int psi)
{
    return psi > OGS_PDU_SESSION_ID_UNASSIGNED &&
           psi <= OGS_PDU_SESSION_ID_MAX;
}

bool ogs_pdu_session_id_is_for_4g_only_ue(int psi)
{
    return psi >= OGS_PDU_SESSION_ID_FOR_4G_ONLY_UE_MIN &&
           psi <= OGS_PDU_SESSION_ID_FOR_4G_ONLY_UE_MAX;
}

int ogs_pdu_session_id_from_string(const char *str)
{
    uint64_t psi = 0;

    if (ogs_uint64_from_string_decimal(&psi, str) == false) {
        ogs_error("PDU Session ID is not a decimal number [%s]",
                str ? str : "NULL");
        return OGS_PDU_SESSION_ID_UNASSIGNED;
    }

    if (psi > UINT8_MAX) {
        ogs_error("PDU Session ID is out of range [%s]", str);
        return OGS_PDU_SESSION_ID_UNASSIGNED;
    }

    return (int)psi;
}

/*
 * ogs_bcd_to_buffer() only converts bytes. It does not validate that
 * the input is a bounded decimal IMSI string, so check it first.
 */
bool ogs_imsi_bcd_is_valid(const char *imsi_bcd)
{
    return ogs_bcd_string_is_valid(imsi_bcd, OGS_MAX_IMSI_BCD_LEN);
}

bool ogs_imeisv_bcd_is_valid(const char *imeisv_bcd)
{
    return ogs_bcd_string_is_valid(imeisv_bcd, OGS_MAX_IMEISV_BCD_LEN);
}

bool ogs_supi_is_valid(const char *supi)
{
    bool valid = true;
    char *type = NULL, *value = NULL;

    if (!supi) {
        ogs_warn("Missing SUPI");
        return false;
    }

    if (ogs_id_get_type_value(supi, &type, &value) == false)
        return false;

    if (strcmp(type, OGS_ID_SUPI_TYPE_IMSI) == 0)
        valid = ogs_imsi_bcd_is_valid(value);

    ogs_free(type);
    ogs_free(value);

    return valid;
}

/*
 * Return the decimal IMSI string only for IMSI-type SUPI.  Other SUPI
 * types cannot be used as EPC IMSI keys and remain SUPI-only.
 *
 * Return OGS_ERROR for malformed SUPIs. On failure or for a non-IMSI
 * SUPI, leave imsi_bcd untouched and set imsi_supi to false.
 */
int ogs_supi_to_imsi_bcd(
        const char *supi, char *imsi_bcd, bool *imsi_supi)
{
    const size_t imsi_prefix_len = sizeof(OGS_ID_SUPI_TYPE_IMSI "-") - 1;

    ogs_assert(supi);
    ogs_assert(imsi_bcd);
    ogs_assert(imsi_supi);

    *imsi_supi = false;

    if (ogs_supi_is_valid(supi) == false) {
        ogs_error("Invalid SUPI [%s]", supi);
        return OGS_ERROR;
    }

    /* Non-IMSI SUPI is valid, but has no EPC IMSI alias. */
    if (strncmp(supi, OGS_ID_SUPI_TYPE_IMSI "-", imsi_prefix_len) != 0)
        return OGS_OK;

    /* Validation bounds the IMSI length; allow overlapping input/output. */
    memmove(imsi_bcd, supi + imsi_prefix_len,
            strlen(supi + imsi_prefix_len) + 1);
    *imsi_supi = true;

    return OGS_OK;
}

char *ogs_s_nssai_sd_to_string(const ogs_uint24_t sd)
{
    char *string = NULL;

    if (sd.v == OGS_S_NSSAI_NO_SD_VALUE)
        return NULL;

    string = ogs_uint24_to_0string(sd);
    ogs_expect(string);

    return string;
}

ogs_uint24_t ogs_s_nssai_sd_from_string(const char *hex)
{
    ogs_uint24_t sd;

    sd.v = OGS_S_NSSAI_NO_SD_VALUE;
    if (hex == NULL)
        return sd;

    /*
     * Keep this function's interface, which has no failure result, and
     * treat an invalid SD like an absent one instead of using a partial
     * or truncated value. On failure 'sd' still holds NO_SD.
     */
    if (ogs_uint24_from_string_hexadecimal(&sd, hex) == false) {
        ogs_error("Invalid SD [%s]", hex);
        return sd;
    }

    return sd;
}

char *ogs_framed_route_build(const char *cidr)
{
    char *value = NULL;

    ogs_assert(cidr);

    /*
     * RFC 2865 5.22 / RFC 3162 2.5: a gateway of 0.0.0.0 (or ::) means
     * "use the user's own address"; Open5GS uses metric 1.
     */
    if (strchr(cidr, ':'))
        value = ogs_msprintf("%s :: 1", cidr);
    else
        value = ogs_msprintf("%s 0.0.0.0 1", cidr);
    ogs_assert(value);

    return value;
}

char *ogs_framed_route_parse(const char *value, int length)
{
    const char *end = NULL;
    char *cidr = NULL;

    ogs_assert(value);

    /* Prefix ends at the first space; gateway and metric are ignored. */
    if (length > 0) {
        end = memchr(value, ' ', length);
        if (end)
            length = end - value;
    }

    if (length <= 0) {
        ogs_warn("Empty framed route prefix");
        return NULL;
    }

    /* AVP/IE values are length-delimited, not NUL-terminated. */
    if (memchr(value, '\0', length)) {
        ogs_warn("NUL byte in framed route prefix");
        return NULL;
    }

    /*
     * The length is chosen by the peer, so the copy can fail. Return NULL
     * as for the errors above; the caller decides what to do with the route.
     */
    cidr = ogs_strndup(value, length);
    if (!cidr) {
        ogs_error("Cannot allocate framed route prefix [length:%d]", length);
        return NULL;
    }

    /*
     * RFC 2865 5.22 defines classful defaults for IPv4 prefixes without
     * a length. Validate the dotted-quad address before deriving one;
     * there is no classful default for class D/E addresses.
     * RFC 3162 2.5 also permits an omitted IPv6 prefix length, but does
     * not define a default. Leave IPv6 prefixes unchanged; the caller
     * interprets an omitted length and validates the resulting subnet.
     */
    if (!strchr(cidr, '/') && !strchr(cidr, ':')) {
        ogs_sockaddr_t addr;
        int first, bits;
        char *classful = NULL;

        if (ogs_inet_pton(AF_INET, cidr, &addr) != OGS_OK) {
            ogs_warn("Invalid framed route IPv4 address [%s]", cidr);
            ogs_free(cidr);
            return NULL;
        }

        first = be32toh(addr.sin.sin_addr.s_addr) >> 24;
        if (first < 128)
            bits = 8;
        else if (first < 192)
            bits = 16;
        else if (first < 224)
            bits = 24;
        else {
            ogs_warn("No classful prefix length for IPv4 route [%s]", cidr);
            ogs_free(cidr);
            return NULL;
        }

        classful = ogs_msprintf("%s/%d", cidr, bits);
        if (!classful) {
            ogs_error("Cannot allocate framed route prefix [%s/%d]",
                    cidr, bits);
            ogs_free(cidr);
            return NULL;
        }
        ogs_free(cidr);
        cidr = classful;
    }

    return cidr;
}

/*
 * TS 23.003 9.1 : the labels of an APN/DNN are sent with a length octet in
 * front of each one, so the encoded form is one octet longer than the dotted
 * string and a name as long as the destination does not fit.
 *
 * The name reaches this function straight from a peer (Service-Selection
 * over S6a, dnn over N11/N16, the DNN key of the UDR subscription), none of
 * which is length limited, so refuse to encode what does not fit instead of
 * running past the end of dst.
 */
int ogs_fqdn_build(char *dst, int dst_len, const char *src, int length)
{
    int i = 0, j = 0;

    ogs_assert(dst);
    ogs_assert(src);

    if (length < 0 || length >= dst_len) {
        ogs_error("FQDN does not fit [length:%d, dst_len:%d]",
                length, dst_len);
        return OGS_ERROR;
    }

    for (i = 0, j = 0; i < length; i++, j++) {
        if (src[i] == '.') {
            dst[i-j] = j;
            j = -1;
        } else {
            dst[i+1] = src[i];
        }
    }
    dst[i-j] = j;

    return length+1;
}

int ogs_fqdn_parse(char *dst, const char *src, int length)
{
    int i = 0, j = 0;
    uint8_t len = 0;

    while (i+1 <= length) {
        len = src[i++];
        /*
         * Check the INPUT offset as well: near the end of the input the '.'
         * separator is not written, so j can lag behind i and j + len + 1
         * alone does not bound the read of src[i..i+len).
         */
        if ((j + len + 1) > length || (i + len) > length) {
            ogs_error("Invalid FQDN encoding[i:%d j:%d+len:%d] > length[%d]",
                    i, j, len, length);
            ogs_log_hexdump(OGS_LOG_ERROR, (unsigned char *)src, length);
            return -EINVAL;
        }
        memcpy(&dst[j], &src[i], len);

        i += len;
        j += len;

        if (i+1 < length)
            dst[j++] = '.';
        else
            dst[j] = 0;
    }

    return j;
}

/* 8.13 Protocol Configuration Options (PCO)
 * 10.5.6.3 Protocol configuration options in 3GPP TS 24.008 */
int ogs_pco_parse(ogs_pco_t *pco, unsigned char *data, int data_len)
{
    int size = 0;
    int i = 0;

    ogs_assert(pco);
    ogs_assert(data);
    ogs_assert(data_len);

    memset(pco, 0, sizeof(ogs_pco_t));

    if (data_len < 1) {
        ogs_error("PCO/EPCO too short [%d]", data_len);
        return -EINVAL;
    }

    pco->ext = *data >> 7;
    pco->configuration_protocol = *data & 0x7;
    size++;

    while(size < data_len && i < OGS_MAX_NUM_OF_PROTOCOL_OR_CONTAINER_ID) {
        ogs_pco_id_t *id = &pco->ids[i];

        if (size + (int)sizeof(id->id) > data_len) {
            ogs_error("PCO/EPCO truncated before Container-ID "
                    "[offset:%d len:%d]", size, data_len);
            return -EINVAL;
        }
        memcpy(&id->id, data + size, sizeof(id->id));
        id->id = be16toh(id->id);
        size += sizeof(id->id);

        if (size + (int)sizeof(id->len) > data_len) {
            ogs_error("PCO/EPCO truncated before Container-Length "
                    "[id:0x%x offset:%d len:%d]",
                    id->id, size, data_len);
            return -EINVAL;
        }
        memcpy(&id->len, data + size, sizeof(id->len));
        size += sizeof(id->len);

        if (size + id->len > data_len) {
            ogs_error("PCO/EPCO truncated Container data "
                    "[id:0x%x container-len:%u offset:%d len:%d]",
                    id->id, id->len, size, data_len);
            return -EINVAL;
        }

        id->data = data + size;
        size += id->len;

        i++;
    }

    if (size < data_len) {
        ogs_error("PCO/EPCO exceeds maximum number of containers "
                "[%d]", OGS_MAX_NUM_OF_PROTOCOL_OR_CONTAINER_ID);
        return -EINVAL;
    }

    pco->num_of_id = i;
    ogs_expect(size == data_len);

    return size;
}
int ogs_pco_build(unsigned char *data, unsigned int data_len, const ogs_pco_t *pco)
{
    unsigned int i;
    unsigned int size;

    ogs_assert(pco);
    ogs_assert(data);

    if (data_len < 1)
        return -ENOBUFS;

    memcpy(data, pco, 1);
    size = 1;

    ogs_assert(pco->num_of_id <= OGS_MAX_NUM_OF_PROTOCOL_OR_CONTAINER_ID);
    for (i = 0; i < pco->num_of_id; i++) {
        const ogs_pco_id_t *id = &pco->ids[i];
        const uint16_t id_val = htobe16(id->id);

        if (size + sizeof(id_val) + sizeof(id->len) + id->len > data_len)
            return -ENOBUFS;

        memcpy(data + size, &id_val, sizeof(id_val));
        size += sizeof(id_val);

        memcpy(data + size, &id->len, sizeof(id->len));
        size += sizeof(id->len);

        if (id->len > 0) {
            memcpy(data + size, id->data, id->len);
            size += id->len;
        }
    }

    return size;
}

int ogs_ip_to_sockaddr(ogs_ip_t *ip, uint16_t port, ogs_sockaddr_t **list)
{
    ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

    ogs_assert(ip);
    ogs_assert(list);

    addr = ogs_calloc(1, sizeof(ogs_sockaddr_t));
    if (!addr) {
        ogs_error("ogs_calloc() failed");
        return OGS_ERROR;
    }
    addr->ogs_sa_family = AF_INET;
    addr->ogs_sin_port = htobe16(port);

    addr6 = ogs_calloc(1, sizeof(ogs_sockaddr_t));
    if (!addr6) {
        ogs_error("ogs_calloc() failed");
        ogs_free(addr);
        return OGS_ERROR;
    }
    addr6->ogs_sa_family = AF_INET6;
    addr6->ogs_sin_port = htobe16(port);

    if (ip->ipv4 && ip->ipv6) {
        addr->next = addr6;

        addr->sin.sin_addr.s_addr = ip->addr;
        memcpy(addr6->sin6.sin6_addr.s6_addr, ip->addr6, OGS_IPV6_LEN);

        *list = addr;
    } else if (ip->ipv4) {
        addr->sin.sin_addr.s_addr = ip->addr;
        ogs_free(addr6);

        *list = addr;
    } else if (ip->ipv6) {
        memcpy(addr6->sin6.sin6_addr.s6_addr, ip->addr6, OGS_IPV6_LEN);
        ogs_free(addr);

        *list = addr6;
    } else {
        ogs_error("No IPv4 and IPv6");
        ogs_free(addr);
        ogs_free(addr6);
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_sockaddr_to_ip(
        ogs_sockaddr_t *addr, ogs_sockaddr_t *addr6, ogs_ip_t *ip)
{
    if (!ip) {
        ogs_error("No IP");
        return OGS_ERROR;
    }
    if (!addr && !addr6) {
        ogs_error("No Address");
        return OGS_ERROR;
    }

    memset(ip, 0, sizeof(ogs_ip_t));

    if (addr && addr6) {
        ip->ipv4 = 1;
        ip->ipv6 = 1;
        ip->len = OGS_IPV4V6_LEN;
        ip->addr = addr->sin.sin_addr.s_addr;
        memcpy(ip->addr6, addr6->sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);
    } else if (addr) {
        ip->ipv4 = 1;
        ip->len = OGS_IPV4_LEN;
        ip->addr = addr->sin.sin_addr.s_addr;
    } else if (addr6) {
        ip->ipv6 = 1;
        ip->len = OGS_IPV6_LEN;
        memcpy(ip->addr6, addr6->sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);
    } else
        ogs_assert_if_reached();

    return OGS_OK;
}

char *ogs_ipv4_to_string(uint32_t addr)
{
    char *buf = NULL;

    buf = ogs_calloc(1, OGS_ADDRSTRLEN);
    if (!buf) {
        ogs_error("ogs_calloc() failed");
        return NULL;
    }

    return (char*)OGS_INET_NTOP(&addr, buf);
}

char *ogs_ipv6addr_to_string(const uint8_t *addr6)
{
    char *buf = NULL;
    ogs_assert(addr6);

    buf = ogs_calloc(1, OGS_ADDRSTRLEN);
    if (!buf) {
        ogs_error("ogs_calloc() failed");
        return NULL;
    }

    return (char *)OGS_INET6_NTOP(addr6, buf);
}

char *ogs_ipv6prefix_to_string(const uint8_t *addr6, uint8_t prefixlen)
{
    char *buf = NULL;
    uint8_t tmp[OGS_IPV6_LEN];
    ogs_assert(addr6);

    memset(tmp, 0, OGS_IPV6_LEN);
    memcpy(tmp, addr6, prefixlen >> 3);

    buf = ogs_calloc(1, OGS_ADDRSTRLEN);
    if (!buf) {
        ogs_error("ogs_calloc() failed");
        return NULL;
    }

    if (OGS_INET6_NTOP(tmp, buf) == NULL) {
        ogs_fatal("Invalid IPv6 address");
        ogs_log_hexdump(OGS_LOG_FATAL, addr6, OGS_IPV6_LEN);
        ogs_assert_if_reached();
    }
    return ogs_mstrcatf(buf, "/%d", prefixlen);
}

int ogs_ipv4_from_string(uint32_t *addr, const char *string)
{
    int rv;
    ogs_sockaddr_t tmp;

    ogs_assert(addr);
    ogs_assert(string);

    rv = ogs_inet_pton(AF_INET, string, &tmp);
    if (rv != OGS_OK) {
        ogs_error("Invalid IPv4 string = %s", string);
        return OGS_ERROR;
    }

    *addr = tmp.sin.sin_addr.s_addr;

    return OGS_OK;
}

int ogs_ipv6addr_from_string(uint8_t *addr6, const char *string)
{
    int rv;
    ogs_sockaddr_t tmp;

    ogs_assert(addr6);
    ogs_assert(string);

    rv = ogs_inet_pton(AF_INET6, string, &tmp);
    if (rv != OGS_OK) {
        ogs_error("Invalid IPv6 string = %s", string);
        return OGS_ERROR;
    }

    memcpy(addr6, tmp.sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);

    return OGS_OK;
}

int ogs_ipv6prefix_from_string(uint8_t *addr6, uint8_t *prefixlen, const char *string)
{
    int rv = OGS_ERROR;
    ogs_sockaddr_t tmp;
    char *v = NULL, *pv = NULL, *ipstr = NULL, *mask_or_numbits = NULL;
    char *endptr = NULL;
    long bits;

    ogs_assert(addr6);
    ogs_assert(prefixlen);
    ogs_assert(string);

    pv = v = ogs_strdup(string);
    if (!v) {
        ogs_error("ogs_strdup() failed");
        return OGS_ERROR;
    }

    ipstr = strsep(&v, "/");
    mask_or_numbits = v;

    if (!ipstr || !mask_or_numbits) {
        ogs_error("Invalid IPv6 Prefix string = %s", string);
        goto cleanup;
    }

    if (ogs_inet_pton(AF_INET6, ipstr, &tmp) != OGS_OK) {
        ogs_error("ogs_inet_pton() failed [%s]", string);
        goto cleanup;
    }

    /* The prefix length is narrowed into a uint8_t, so out-of-range values
     * from a peer would wrap (e.g. /384 -> /128) and slip past callers that
     * gate on an exact length. Parse and range-check it like ogs_ipsubnet(). */
    bits = strtol(mask_or_numbits, &endptr, 10);
    if (*mask_or_numbits == '\0' || *endptr != '\0' ||
            bits < 0 || bits > OGS_IPV6_128_PREFIX_LEN) {
        ogs_error("Invalid IPv6 prefix length [%s]", string);
        goto cleanup;
    }

    memcpy(addr6, tmp.sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);
    *prefixlen = (uint8_t)bits;
    rv = OGS_OK;

cleanup:
    ogs_free(pv);
    return rv;
}

int ogs_check_br_conf(ogs_bitrate_t *br)
{
    ogs_assert(br);

    if (br->downlink == 0) {
        ogs_error("No Downlink");
        return OGS_ERROR;
    }
    if (br->uplink == 0) {
        ogs_error("No Uplink");
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_check_qos_conf(ogs_qos_t *qos)
{
    ogs_assert(qos);

    if (!qos->index) {
        ogs_error("No QCI");
        return OGS_ERROR;
    }

    if (!qos->arp.priority_level) {
        ogs_error("No Priority Level");
        return OGS_ERROR;
    }
    if (!qos->arp.pre_emption_capability) {
        ogs_error("No Pre-emption Capability");
        return OGS_ERROR;
    }
    if (!qos->arp.pre_emption_vulnerability) {
        ogs_error("No Pre-emption Vulnerability ");
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_sockaddr_to_user_plane_ip_resource_info(
    ogs_sockaddr_t *addr, ogs_sockaddr_t *addr6,
    ogs_user_plane_ip_resource_info_t *info)
{
    ogs_assert(addr || addr6);
    ogs_assert(info);

    if (addr) {
        info->v4 = 1;
        info->addr = addr->sin.sin_addr.s_addr;
    }
    if (addr6) {
        info->v6 = 1;
        memcpy(info->addr6, addr6->sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);
    }

    return OGS_OK;
}

ogs_slice_data_t *ogs_slice_find_by_s_nssai(
        ogs_slice_data_t *slice_data, int num_of_slice_data,
        ogs_s_nssai_t *s_nssai)
{
    int i;

    ogs_assert(slice_data);
    ogs_assert(num_of_slice_data);
    ogs_assert(s_nssai);

    /* Compare S-NSSAI */
    for (i = 0; i < num_of_slice_data; i++) {
        if (s_nssai->sst == slice_data[i].s_nssai.sst &&
                s_nssai->sd.v == slice_data[i].s_nssai.sd.v) {
            return slice_data + i;
        }
    }

    return NULL;
}

void ogs_subscription_data_free(ogs_subscription_data_t *subscription_data)
{
    int i, j, k;

    ogs_assert(subscription_data);

    if (subscription_data->imsi)
        ogs_free(subscription_data->imsi);
    if (subscription_data->mme_host)
        ogs_free(subscription_data->mme_host);
    if (subscription_data->mme_realm)
        ogs_free(subscription_data->mme_realm);

    for (i = 0; i < subscription_data->num_of_slice; i++) {
        ogs_slice_data_t *slice_data = &subscription_data->slice[i];

        for (j = 0; j < slice_data->num_of_session; j++) {
            ogs_session_t *session = &slice_data->session[j];

            if (session->name)
                ogs_free(session->name);

            if (session->ipv4_framed_routes) {
                for (k = 0; k < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI &&
                        session->ipv4_framed_routes[k]; k++)
                    ogs_free(session->ipv4_framed_routes[k]);
                ogs_free(session->ipv4_framed_routes);
            }
            if (session->ipv6_framed_routes) {
                for (k = 0; k < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI &&
                        session->ipv6_framed_routes[k]; k++)
                    ogs_free(session->ipv6_framed_routes[k]);
                ogs_free(session->ipv6_framed_routes);
            }
        }

        slice_data->num_of_session = 0;
    }

    subscription_data->num_of_slice = 0;

    subscription_data->num_of_msisdn = 0;
}

void ogs_ims_data_free(ogs_ims_data_t *ims_data)
{
    int i, j, k;

    ogs_assert(ims_data);

    for (i = 0; i < ims_data->num_of_media_component; i++) {
        ogs_media_component_t *media_component = &ims_data->media_component[i];

        for (j = 0; j < media_component->num_of_sub; j++) {
            ogs_media_sub_component_t *sub = &media_component->sub[j];

            for (k = 0; k < sub->num_of_flow; k++) {
                ogs_flow_t *flow = &sub->flow[k];

                if (flow->description) {
                    ogs_free(flow->description);
                } else
                    ogs_assert_if_reached();
            }
        }
    }

    for (i = 0; i < ims_data->num_of_ifc; i++) {
        ogs_ifc_t *ifc = &ims_data->ifc[i];

        if (ifc->application_server.server_name)
            ogs_free((char *)ifc->application_server.server_name);

        for (j = 0; j < ifc->trigger_point.num_of_spt; j++) {
            ogs_spt_t *spt = &ifc->trigger_point.spt[j];

            if (spt->method)
                ogs_free((char *)spt->method);
            if (spt->header)
                ogs_free((char *)spt->header);
            if (spt->header_content)
                ogs_free((char *)spt->header_content);
            if (spt->sdp_line)
                ogs_free((char *)spt->sdp_line);
            if (spt->sdp_line_content)
                ogs_free((char *)spt->sdp_line_content);
            if (spt->request_uri)
                ogs_free((char *)spt->request_uri);
        }
    }
}

/*
 * TS29.214 4.4.5, TS29.514 4.2.6.7
 * Subscription to Notification of Signalling Path Status
 *
 * Media component number 0 with a single AF signalling sub-component
 * whose flow number is 0. The rest of the attributes shall not be used,
 * and the PCC rules for AF signalling are expected to be provisioned
 * already, so no PCC rule is derived from this media component.
 */
bool ogs_media_is_signalling_path_status(
        ogs_media_component_t *media_component)
{
    ogs_media_sub_component_t *sub = NULL;

    ogs_assert(media_component);

    if (media_component->media_component_number != 0 ||
        media_component->num_of_sub != 1)
        return false;

    sub = &media_component->sub[0];

    return sub->flow_number == 0 &&
        sub->flow_usage == OGS_FLOW_USAGE_AF_SIGNALLING;
}

static int flow_rx_to_gx(ogs_flow_t *rx_flow, ogs_flow_t *gx_flow)
{
    int len;
    char *from_str, *to_str;

    ogs_assert(rx_flow);
    ogs_assert(gx_flow);

    if (!rx_flow->description) {
        ogs_error("No Flow Description");
        return OGS_ERROR;
    }

    if (!strncmp(rx_flow->description,
                "permit out", strlen("permit out"))) {
        gx_flow->direction = OGS_FLOW_DOWNLINK_ONLY;
        gx_flow->description = ogs_strdup(rx_flow->description);
        ogs_assert(gx_flow->description);

    } else if (!strncmp(rx_flow->description,
                "permit in", strlen("permit in"))) {
        gx_flow->direction = OGS_FLOW_UPLINK_ONLY;

        /* 'permit in' should be changed
         * 'permit out' in Gx Diameter */
        len = strlen(rx_flow->description)+2;
        gx_flow->description = ogs_calloc(1, len);
        ogs_assert(gx_flow->description);
        strcpy(gx_flow->description, "permit out");

        /*
         * Match "from" and "to" as space-padded tokens, and ensure
         * "to" follows "from" before using pointer-length arithmetic.
         */
        from_str = strstr(&rx_flow->description[strlen("permit in")],
                " from ");
        if (!from_str) {
            ogs_error("Invalid Flow Description : [%s] (missing 'from')",
                    rx_flow->description);
            ogs_free(gx_flow->description);
            gx_flow->description = NULL;
            return OGS_ERROR;
        }

        to_str = strstr(&rx_flow->description[strlen("permit in")],
                " to ");
        if (!to_str || to_str <= from_str) {
            ogs_error("Invalid Flow Description : [%s] "
                    "(missing 'to' or 'to' precedes 'from')",
                    rx_flow->description);
            ogs_free(gx_flow->description);
            gx_flow->description = NULL;
            return OGS_ERROR;
        }

        from_str++;
        to_str++;

        strncat(gx_flow->description,
            &rx_flow->description[strlen("permit in")],
            strlen(rx_flow->description) -
                strlen("permit in") - strlen(from_str));
        strcat(gx_flow->description, "from");
        strcat(gx_flow->description, &to_str[strlen("to")]);
        strcat(gx_flow->description, " to");
        strncat(gx_flow->description, &from_str[strlen("from")],
                strlen(from_str) - strlen(to_str) - strlen("from") - 1);
        ogs_assert(len == strlen(gx_flow->description)+1);
    } else {
        ogs_error("Invalid Flow Descripton : [%s]", rx_flow->description);
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_pcc_rule_num_of_flow_equal_to_media(
        ogs_pcc_rule_t *pcc_rule, ogs_media_component_t *media_component)
{
    int rv;
    int i, j, k;
    int matched = 0;
    int new = 0;

    ogs_assert(pcc_rule);
    ogs_assert(media_component);

    for (i = 0; i < media_component->num_of_sub; i++) {
        ogs_media_sub_component_t *sub = &media_component->sub[i];

        for (j = 0; j < sub->num_of_flow; j++) {
            new++;
        }
    }

    if (new == 0) {
        /* No new flow in Media-Component */
        return pcc_rule->num_of_flow;
    }

    for (i = 0; i < media_component->num_of_sub; i++) {
        ogs_media_sub_component_t *sub = &media_component->sub[i];

        for (j = 0; j < sub->num_of_flow &&
                    j < OGS_MAX_NUM_OF_FLOW_IN_MEDIA_SUB_COMPONENT; j++) {
            ogs_flow_t gx_flow;
            ogs_flow_t *rx_flow = &sub->flow[j];

            rv = flow_rx_to_gx(rx_flow, &gx_flow);
            if (rv != OGS_OK) {
                ogs_error("flow reformatting error");
                return OGS_ERROR;
            }

            for (k = 0; k < pcc_rule->num_of_flow; k++) {
                if (gx_flow.direction == pcc_rule->flow[k].direction &&
                    !strcmp(gx_flow.description,
                        pcc_rule->flow[k].description)) {
                    matched++;
                    break;
                }
            }

            OGS_FLOW_FREE(&gx_flow);
        }
    }

    return matched;
}

int ogs_pcc_rule_install_flow_from_media(
        ogs_pcc_rule_t *pcc_rule, ogs_media_component_t *media_component)
{
    int rv;
    int i, j;

    ogs_assert(pcc_rule);
    ogs_assert(media_component);

    /* Remove Flow from PCC Rule */
    for (i = 0; i < pcc_rule->num_of_flow; i++) {
        OGS_FLOW_FREE(&pcc_rule->flow[i]);
    }
    pcc_rule->num_of_flow = 0;

    for (i = 0; i < media_component->num_of_sub; i++) {
        ogs_media_sub_component_t *sub = &media_component->sub[i];

        /* Copy Flow to PCC Rule */
        for (j = 0; j < sub->num_of_flow &&
                    j < OGS_MAX_NUM_OF_FLOW_IN_MEDIA_SUB_COMPONENT; j++) {
            ogs_flow_t *rx_flow = NULL;
            ogs_flow_t *gx_flow = NULL;

            if (pcc_rule->num_of_flow < OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE) {
                rx_flow = &sub->flow[j];
                gx_flow = &pcc_rule->flow[pcc_rule->num_of_flow];

                rv = flow_rx_to_gx(rx_flow, gx_flow);
                if (rv != OGS_OK) {
                    ogs_error("flow reformatting error");
                    return OGS_ERROR;
                }

                pcc_rule->num_of_flow++;
            } else {
                ogs_error("Overflow: Number of Flow");
                return OGS_ERROR;
            }
        }
    }

    return OGS_OK;
}

bool ogs_qos_index_is_non_gbr(uint8_t index)
{
    switch (index) {
    case 5: case 6: case 7: case 8: case 9: case 10:
    case 69: case 70: case 79: case 80:
        return true;
    default:
        return false;
    }
}

int ogs_pcc_rule_update_qos_from_media(
        ogs_pcc_rule_t *pcc_rule, ogs_media_component_t *media_component)
{
    int rv;
    int i, j;

    ogs_assert(pcc_rule);
    ogs_assert(media_component);

    pcc_rule->qos.mbr.downlink = 0;
    pcc_rule->qos.mbr.uplink = 0;
    pcc_rule->qos.gbr.downlink = 0;
    pcc_rule->qos.gbr.uplink = 0;

    for (i = 0; i < media_component->num_of_sub; i++) {
        ogs_media_sub_component_t *sub = &media_component->sub[i];

        for (j = 0; j < sub->num_of_flow &&
                    j < OGS_MAX_NUM_OF_FLOW_IN_MEDIA_SUB_COMPONENT; j++) {
            ogs_flow_t gx_flow;
            ogs_flow_t *rx_flow = &sub->flow[j];

            rv = flow_rx_to_gx(rx_flow, &gx_flow);
            if (rv != OGS_OK) {
                ogs_error("flow reformatting error");
                return OGS_ERROR;
            }

            if (gx_flow.direction == OGS_FLOW_DOWNLINK_ONLY) {
                if (sub->flow_usage == OGS_FLOW_USAGE_RTCP) {
                    if (media_component->rr_bandwidth &&
                        media_component->rs_bandwidth) {
                        pcc_rule->qos.mbr.downlink +=
                            (media_component->rr_bandwidth +
                            media_component->rs_bandwidth);
                    } else if (media_component->max_requested_bandwidth_dl) {
                        if (media_component->rr_bandwidth &&
                            !media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.downlink +=
                                ogs_max(0.05 *
                                    media_component->max_requested_bandwidth_dl,
                                    media_component->rr_bandwidth);
                        }
                        if (!media_component->rr_bandwidth &&
                            media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.downlink +=
                                ogs_max(0.05 *
                                    media_component->max_requested_bandwidth_dl,
                                    media_component->rs_bandwidth);
                        }
                        if (!media_component->rr_bandwidth &&
                            !media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.downlink +=
                                0.05 *
                                    media_component->max_requested_bandwidth_dl;
                        }
                    }
                } else {
                    if (gx_flow.description) {
                        pcc_rule->qos.mbr.downlink +=
                            media_component->max_requested_bandwidth_dl;
                        pcc_rule->qos.gbr.downlink +=
                            media_component->min_requested_bandwidth_dl;
                    }
                }
            } else if (gx_flow.direction == OGS_FLOW_UPLINK_ONLY) {
                if (sub->flow_usage == OGS_FLOW_USAGE_RTCP) {
                    if (media_component->rr_bandwidth &&
                        media_component->rs_bandwidth) {
                        pcc_rule->qos.mbr.uplink +=
                            (media_component->rr_bandwidth +
                            media_component->rs_bandwidth);
                    } else if (media_component->max_requested_bandwidth_ul) {
                        if (media_component->rr_bandwidth &&
                            !media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.uplink +=
                                ogs_max(0.05 *
                                    media_component->max_requested_bandwidth_ul,
                                    media_component->rr_bandwidth);
                        }
                        if (!media_component->rr_bandwidth &&
                            media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.uplink +=
                                ogs_max(0.05 *
                                    media_component->max_requested_bandwidth_ul,
                                    media_component->rs_bandwidth);
                        }
                        if (!media_component->rr_bandwidth &&
                            !media_component->rs_bandwidth) {
                            pcc_rule->qos.mbr.uplink +=
                                0.05 *
                                    media_component->max_requested_bandwidth_ul;
                        }
                    }
                } else {
                    if (gx_flow.description) {
                        pcc_rule->qos.mbr.uplink +=
                            media_component->max_requested_bandwidth_ul;
                        pcc_rule->qos.gbr.uplink +=
                            media_component->min_requested_bandwidth_ul;
                    }
                }
            } else
                ogs_assert_if_reached();

            OGS_FLOW_FREE(&gx_flow);
        }
    }

    if (pcc_rule->qos.mbr.downlink == 0) {
        pcc_rule->qos.mbr.downlink +=
            media_component->max_requested_bandwidth_dl;
        pcc_rule->qos.mbr.downlink +=
            (media_component->rr_bandwidth + media_component->rs_bandwidth);
    }

    if (pcc_rule->qos.mbr.uplink == 0) {
        pcc_rule->qos.mbr.uplink +=
            media_component->max_requested_bandwidth_ul;
        pcc_rule->qos.mbr.uplink +=
            (media_component->rr_bandwidth + media_component->rs_bandwidth);
    }

    if (pcc_rule->qos.gbr.downlink == 0)
        pcc_rule->qos.gbr.downlink = pcc_rule->qos.mbr.downlink;
    if (pcc_rule->qos.gbr.uplink == 0)
        pcc_rule->qos.gbr.uplink = pcc_rule->qos.mbr.uplink;

    return OGS_OK;
}

/* Returns true if any ARP field of the PCC rule was changed */
bool ogs_pcc_rule_update_arp_from_media(
        ogs_pcc_rule_t *pcc_rule, ogs_media_component_t *media_component)
{
    bool changed = false;

    ogs_assert(pcc_rule);
    ogs_assert(media_component);

    if (media_component->arp.priority_level &&
        media_component->arp.priority_level !=
            pcc_rule->qos.arp.priority_level) {
        pcc_rule->qos.arp.priority_level =
            media_component->arp.priority_level;
        changed = true;
    }
    if (media_component->arp.pre_emption_capability &&
        media_component->arp.pre_emption_capability !=
            pcc_rule->qos.arp.pre_emption_capability) {
        pcc_rule->qos.arp.pre_emption_capability =
            media_component->arp.pre_emption_capability;
        changed = true;
    }
    if (media_component->arp.pre_emption_vulnerability &&
        media_component->arp.pre_emption_vulnerability !=
            pcc_rule->qos.arp.pre_emption_vulnerability) {
        pcc_rule->qos.arp.pre_emption_vulnerability =
            media_component->arp.pre_emption_vulnerability;
        changed = true;
    }

    return changed;
}
