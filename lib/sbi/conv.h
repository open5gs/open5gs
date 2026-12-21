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

#if !defined(OGS_SBI_INSIDE) && !defined(OGS_SBI_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_SBI_CONV_H
#define OGS_SBI_CONV_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ogs_sbi_server_s ogs_sbi_server_t;
typedef struct ogs_sbi_client_s ogs_sbi_client_t;
typedef struct ogs_sbi_header_s ogs_sbi_header_t;

char *ogs_supi_from_suci(const char *suci);
char *ogs_supi_from_supi_or_suci(const char *supi_or_suci);

char *ogs_uridup(
        OpenAPI_uri_scheme_e scheme,
        const char *fqdn,
        const ogs_sockaddr_t *addr,
        const ogs_sockaddr_t *addr6,
        uint16_t port,
        const ogs_sbi_header_t *h);
uint16_t ogs_sbi_uri_port_from_scheme_and_addr(
        OpenAPI_uri_scheme_e scheme,
        const ogs_sockaddr_t *addr);
char *ogs_sbi_sockaddr_uri(
        OpenAPI_uri_scheme_e scheme,
        const ogs_sockaddr_t *sa_list,
        const ogs_sbi_header_t *h);
char *ogs_sbi_server_uri(
        const ogs_sbi_server_t *server,
        const ogs_sbi_header_t *h);
char *ogs_sbi_client_apiroot(const ogs_sbi_client_t *client);
char *ogs_sbi_client_uri(
        const ogs_sbi_client_t *client,
        const ogs_sbi_header_t *h);

char *ogs_sbi_url_encode(const char *str);
char *ogs_sbi_url_decode(const char *str);

char *ogs_sbi_parse_uri(char *uri, const char *delim, char **saveptr);

bool ogs_sbi_getaddr_from_uri(
        OpenAPI_uri_scheme_e *scheme,
        char **fqdn, uint16_t *fqdn_port,
        ogs_sockaddr_t **addr, ogs_sockaddr_t **addr6,
        char *uri);
bool ogs_sbi_getpath_from_uri(char **path, const char *uri);

bool ogs_sbi_teid_from_string(uint32_t *teid, const char *str);
bool ogs_sbi_resource_index_from_string(uint32_t *index, const char *str);
bool ogs_sbi_supported_features_from_string(
        uint64_t *features, const char *str);

char *ogs_sbi_client_resolve(
        OpenAPI_uri_scheme_e scheme,
        char *fqdn, uint16_t fqdn_port,
        const char **resolve, int num_of_resolve);

#define OGS_SBI_BITRATE_BPS     0
#define OGS_SBI_BITRATE_KBPS    1
#define OGS_SBI_BITRATE_MBPS    2
#define OGS_SBI_BITRATE_GBPS    3
#define OGS_SBI_BITRATE_TBPS    4
char *ogs_sbi_bitrate_to_string(uint64_t bitrate, int unit);
bool ogs_sbi_parse_bitrate(uint64_t *bitrate, const char *str);
bool ogs_sbi_parse_ambr(ogs_bitrate_t *ambr,
        const char *uplink, const char *downlink);

int ogs_strftimezone(char *str, size_t size, int tm_gmtoff);
char *ogs_sbi_localtime_string(ogs_time_t time);
char *ogs_sbi_gmtime_string(ogs_time_t time);
char *ogs_sbi_timezone_string(int tm_gmtoff);
bool ogs_sbi_time_from_string(ogs_time_t *time, const char *str);

#define OGS_SBI_RFC7231_DATE_LEN (34)
int ogs_sbi_rfc7231_string(char *date_str, ogs_time_t time);

char *ogs_sbi_s_nssai_to_json(const ogs_s_nssai_t *s_nssai);
bool ogs_sbi_s_nssai_from_json(ogs_s_nssai_t *s_nssai, const char *str);

char *ogs_sbi_s_nssai_to_string(const ogs_s_nssai_t *s_nssai);
bool ogs_sbi_s_nssai_from_string(ogs_s_nssai_t *s_nssai, const char *str);

OpenAPI_plmn_id_t *ogs_sbi_build_plmn_id(const ogs_plmn_id_t *plmn_id);
bool ogs_sbi_parse_plmn_id(
        ogs_plmn_id_t *plmn_id, const OpenAPI_plmn_id_t *PlmnId);
void ogs_sbi_free_plmn_id(OpenAPI_plmn_id_t *PlmnId);

OpenAPI_list_t *ogs_sbi_build_plmn_list(
        const ogs_plmn_id_t *plmn_list, int num_of_plmn_list);
int ogs_sbi_parse_plmn_list(
        ogs_plmn_id_t *plmn_list, const OpenAPI_list_t *PlmnList);
void ogs_sbi_free_plmn_list(OpenAPI_list_t *PlmnList);
bool ogs_sbi_compare_plmn_list(
        const ogs_plmn_id_t *plmn_id, const OpenAPI_plmn_id_t *PlmnId);

OpenAPI_plmn_id_nid_t *ogs_sbi_build_plmn_id_nid(const ogs_plmn_id_t *plmn_id);
bool ogs_sbi_parse_plmn_id_nid(
        ogs_plmn_id_t *plmn_id, const OpenAPI_plmn_id_nid_t *PlmnIdNid);
void ogs_sbi_free_plmn_id_nid(OpenAPI_plmn_id_nid_t *PlmnIdNid);

OpenAPI_guami_t *ogs_sbi_build_guami(const ogs_guami_t *guami);
bool ogs_sbi_parse_guami(ogs_guami_t *guami, const OpenAPI_guami_t *Guami);
void ogs_sbi_free_guami(OpenAPI_guami_t *Guami);

OpenAPI_nr_location_t *ogs_sbi_build_nr_location(
    const ogs_5gs_tai_t *tai, const ogs_nr_cgi_t *nr_cgi);
bool ogs_sbi_parse_nr_location(ogs_5gs_tai_t *tai, ogs_nr_cgi_t *nr_cgi,
        const OpenAPI_nr_location_t *NrLocation);
void ogs_sbi_free_nr_location(OpenAPI_nr_location_t *NrLocation);

OpenAPI_pcc_rule_t *ogs_sbi_build_pcc_rule(
        const ogs_pcc_rule_t *pcc_rule, int flow_presence);
void ogs_sbi_free_pcc_rule(OpenAPI_pcc_rule_t *PccRule);
OpenAPI_qos_data_t *ogs_sbi_build_qos_data(ogs_pcc_rule_t *pcc_rule);
void ogs_sbi_free_qos_data(OpenAPI_qos_data_t *QosData);

#ifdef __cplusplus
}
#endif

#endif /* OGS_SBI_CONV_H */
