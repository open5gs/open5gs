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

#if !defined(OGS_APP_INSIDE) && !defined(OGS_APP_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_APP_CONFIG_H
#define OGS_APP_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OGS_EIR_ACTION_ALLOW = 0, /* Default for zero-initialized configuration. */
    OGS_EIR_ACTION_REJECT,
} ogs_eir_action_e;

typedef struct ogs_global_conf_s {
    struct {
        /* Element */
        int no_mme;
        int no_hss;
        int no_sgw;
        int no_sgwc;
        int no_sgwu;
        int no_pgw;
        int no_pcrf;

        int no_amf;
        int no_smf;
        int no_upf;
        int no_ausf;
        int no_udm;
        int no_pcf;
        int no_nssf;
        int no_bsf;
        int no_udr;
        int no_eir;
        int no_sepp;
        int no_scp;
        int no_nrf;

        int amf_count;
        int smf_count;
        int upf_count;
        int ausf_count;
        int udm_count;
        int pcf_count;
        int nssf_count;
        int bsf_count;
        int udr_count;
        int eir_count;

        /* Network */
        int no_ipv4;
        int no_ipv6;
        int prefer_ipv4;
        int multicast;

        int use_openair;
        int fake_csfb;
        int no_ims;
        int allow_unsecured_redirection;
        int use_upg_vpp;
        int no_ipv4v6_local_addr_in_packet_filter;

        int no_pfcp_rr_select;
        int no_time_zone_information;
    } parameter;

    struct {
        uint64_t ue;
        uint64_t peer;
        uint64_t gtp_peer;
    } max;

    struct {
        int no_delay;
        int l_onoff;
        int l_linger;
    } sockopt;

    ogs_pkbuf_config_t pkbuf_config;

} ogs_app_global_conf_t;

/* The media types in qos_profiles. Rx and N5 have their own values. */
typedef enum {
    OGS_APP_MEDIA_TYPE_NONE = 0,
    OGS_APP_MEDIA_TYPE_AUDIO,
    OGS_APP_MEDIA_TYPE_VIDEO,
    OGS_APP_MEDIA_TYPE_CONTROL,
    OGS_APP_MEDIA_TYPE_APPLICATION,
} ogs_app_media_type_e;

/* One entry of qos_profiles, with a reference, a media_type, or both */
typedef struct ogs_app_qos_profile_s {
    char *reference;                    /* qosReference on N5, or NULL */
    ogs_app_media_type_e media_type;    /* or OGS_APP_MEDIA_TYPE_NONE */
    uint8_t qos_index;                  /* 5QI in the PCF, QCI in the PCRF */
} ogs_app_qos_profile_t;

typedef struct ogs_local_conf_s {
    struct {
        struct {
            int heartbeat_interval;
            int no_heartbeat_margin;
            int validity_duration;
        } nf_instance;
        struct {
            int validity_duration;
        } subscription;

        struct {
            ogs_time_t duration;
            struct {
                ogs_time_t client_wait_duration;
                ogs_time_t connection_deadline;
                ogs_time_t reconnect_interval;
                ogs_time_t reconnect_interval_in_exception;
            } sbi;

            struct {
                ogs_time_t t3_response_duration;
                int n3_response_rcount;
                ogs_time_t t3_holding_duration;
                int n3_holding_rcount;
            } gtp;

            struct {
                ogs_time_t t1_response_duration;
                int n1_response_rcount;
                ogs_time_t t1_holding_duration;
                int n1_holding_rcount;
                ogs_time_t association_interval;
                ogs_time_t no_heartbeat_duration;
            } pfcp;
        } message;

        struct {
            ogs_time_t duration;
            ogs_time_t complete_delay;
        } handover;

    } time;

    ogs_plmn_id_t serving_plmn_id[OGS_MAX_NUM_OF_PLMN];
    int num_of_serving_plmn_id;

    ogs_list_t policy_list;

#define OGS_APP_MAX_NUM_OF_QOS_PROFILE 64
    ogs_app_qos_profile_t qos_profile[OGS_APP_MAX_NUM_OF_QOS_PROFILE];
    int num_of_qos_profile;

} ogs_app_local_conf_t;

/* Structure for SUPI-range */
typedef struct {
    int num;
#define OGS_MAX_NUM_OF_SUPI_RANGE 16
    uint64_t start[OGS_MAX_NUM_OF_SUPI_RANGE];
    uint64_t end[OGS_MAX_NUM_OF_SUPI_RANGE];
} ogs_supi_range_t;


/* Policy configuration structure.  In a real system, additional fields
 * (e.g., for plmn_id, slice list, etc.) would be added.
 */
typedef struct ogs_app_policy_conf_s {
    ogs_lnode_t lnode;

    ogs_supi_range_t supi_range;

    bool plmn_id_valid;
    ogs_plmn_id_t plmn_id;

    ogs_list_t slice_list;
} ogs_app_policy_conf_t;

typedef struct ogs_app_slice_conf_s {
    ogs_lnode_t lnode;

    ogs_slice_data_t data;

    ogs_list_t sess_list;
    ogs_app_policy_conf_t *policy_conf;
} ogs_app_slice_conf_t;

typedef struct ogs_app_session_conf_s {
    ogs_lnode_t lnode;

    ogs_session_data_t data;

    ogs_app_slice_conf_t *slice_conf;
} ogs_app_session_conf_t;

int ogs_app_config_init(void);
void ogs_app_config_final(void);

ogs_app_global_conf_t *ogs_global_conf(void);
ogs_app_local_conf_t *ogs_local_conf(void);

int ogs_app_count_nf_conf_sections(const char *conf_section);
int ogs_app_global_conf_prepare(void);
int ogs_app_parse_global_conf(ogs_yaml_iter_t *parent);
int ogs_app_parse_local_conf(const char *local);

/*
 * Parse <local>.time.<name>.duration, a whole decimal number of
 * milliseconds within min_msec..max_msec. On failure, log the reason and
 * leave *duration unchanged.
 */
int ogs_app_parse_duration_msec(ogs_time_t *duration,
        const char *local, const char *name, const char *v,
        uint64_t min_msec, uint64_t max_msec);

/* Parse lowercase allow/reject; a NULL value defaults to allow.
 * Leave the output unchanged on an invalid value. */
int ogs_app_parse_eir_action(
        ogs_yaml_iter_t *iter, const char *key, ogs_eir_action_e *action);

/* Parse <local>.time.<timer>: { value: <non-negative whole seconds> }.
 * Reject duplicate timer keys within the same time mapping.
 * Store seconds in *seconds; leave the output unchanged on error.
 * Zero is accepted here. Timer-specific zero rules and NAS encoding limits
 * are outside the scope of this parser. */
int ogs_app_parse_timer_seconds(
        const char *local, ogs_yaml_iter_t *parent, ogs_time_t *seconds);

/* Parse the same seconds-based configuration for a local timer.
 * Store a positive, poll-safe duration in microseconds; unchanged on error. */
int ogs_app_parse_timer_duration(
        const char *local, ogs_yaml_iter_t *parent, ogs_time_t *duration);

int ogs_app_parse_sockopt_config(
        ogs_yaml_iter_t *parent, ogs_sockopt_t *option);

int ogs_app_parse_supi_range_conf(
        ogs_yaml_iter_t *parent, ogs_supi_range_t *supi_range);

/* Parse a list of policies, each with a supi_range and/or plmn_id and its
 * slices. The policies are added to ogs_local_conf()->policy_list. */
int ogs_app_parse_policy_conf(ogs_yaml_iter_t *parent);

/* Parse a list of QoS profiles into ogs_local_conf()->qos_profile. An entry
 * that is incomplete, invalid or repeated is ignored with a warning. */
int ogs_app_parse_qos_profiles_conf(ogs_yaml_iter_t *parent);

/*
 * Parse the policies and QoS profiles in policy_file, for the PCF and PCRF.
 * Do nothing if policy_file is not configured.
 *
 * Call this after the NF has parsed its own configuration. If that already
 * has the same section, return OGS_ERROR instead of mixing the two.
 */
int ogs_app_parse_policy_file(void);

/* Return NULL if no profile has this reference */
const ogs_app_qos_profile_t *ogs_app_qos_profile_find_by_reference(
        const char *reference);

/*
 * Store the 5QI/QCI candidates for a media type in qos_index, most preferred
 * first, and return how many there are. A profile with this media_type gives
 * the only candidate. Otherwise, use the default mapping.
 */
#define OGS_APP_MAX_NUM_OF_QOS_CANDIDATE 2
int ogs_app_qos_candidates_from_media_type(
        ogs_app_media_type_e media_type, uint8_t *qos_index);

int ogs_app_check_policy_conf(void);
int ogs_app_parse_session_conf(
        ogs_yaml_iter_t *parent, ogs_app_slice_conf_t *slice_conf);

ogs_app_policy_conf_t *ogs_app_policy_conf_add(
        ogs_supi_range_t *supi_range, ogs_plmn_id_t *plmn_id);
ogs_app_policy_conf_t *ogs_app_policy_conf_find(
        const char *supi, const ogs_plmn_id_t *plmn_id);
void ogs_app_policy_conf_remove(ogs_app_policy_conf_t *policy_conf);
void ogs_app_policy_conf_remove_all(void);

ogs_app_slice_conf_t *ogs_app_slice_conf_add(
        ogs_app_policy_conf_t *policy_conf, const ogs_s_nssai_t *s_nssai);
ogs_app_slice_conf_t *ogs_app_slice_conf_find_by_s_nssai(
        ogs_app_policy_conf_t *policy_conf, const ogs_s_nssai_t *s_nssai);
void ogs_app_slice_conf_remove(ogs_app_slice_conf_t *slice_conf);
void ogs_app_slice_conf_remove_all(ogs_app_policy_conf_t *policy_conf);

ogs_app_session_conf_t *ogs_app_session_conf_add(
        ogs_app_slice_conf_t *slice_conf, const char *name);
ogs_app_session_conf_t *ogs_app_session_conf_find_by_dnn(
        ogs_app_slice_conf_t *slice_conf, const char *name);
void ogs_app_session_conf_remove(ogs_app_session_conf_t *session_conf);
void ogs_app_session_conf_remove_all(
        ogs_app_slice_conf_t *slice_conf);

int ogs_app_config_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data);

#ifdef __cplusplus
}
#endif

#endif /* OGS_APP_CONFIG_H */
