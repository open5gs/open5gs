/*
 * Copyright (C) 2026 by Sukchan Lee <acetcom@gmail.com>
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
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#if !defined(OGS_DBI_INSIDE) && !defined(OGS_DBI_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_DBI_POLICY_H
#define OGS_DBI_POLICY_H

#ifdef __cplusplus
extern "C" {
#endif

/* The media types in qos_profiles. Rx and N5 have their own values. */
typedef enum {
    OGS_DBI_MEDIA_TYPE_NONE = 0,
    OGS_DBI_MEDIA_TYPE_AUDIO,
    OGS_DBI_MEDIA_TYPE_VIDEO,
    OGS_DBI_MEDIA_TYPE_CONTROL,
    OGS_DBI_MEDIA_TYPE_APPLICATION,
} ogs_dbi_media_type_e;

/* One entry of qos_profiles, with a reference, a media_type, or both */
typedef struct ogs_dbi_qos_profile_s {
    char *reference;                    /* qosReference on N5, or NULL */
    ogs_dbi_media_type_e media_type;    /* or OGS_DBI_MEDIA_TYPE_NONE */
    uint8_t qos_index;                  /* 5QI in the PCF, QCI in the PCRF */
} ogs_dbi_qos_profile_t;

/* Structure for SUPI-range */
typedef struct {
    int num;
#define OGS_MAX_NUM_OF_SUPI_RANGE 16
    uint64_t start[OGS_MAX_NUM_OF_SUPI_RANGE];
    uint64_t end[OGS_MAX_NUM_OF_SUPI_RANGE];
} ogs_supi_range_t;

/* One entry of policy, with a supi_range, a plmn_id, or both */
typedef struct ogs_dbi_policy_s {
    ogs_lnode_t lnode;

    ogs_supi_range_t supi_range;

    bool plmn_id_valid;
    ogs_plmn_id_t plmn_id;

    ogs_list_t slice_list;
} ogs_dbi_policy_t;

typedef struct ogs_dbi_policy_slice_s {
    ogs_lnode_t lnode;

    ogs_slice_data_t data;

    ogs_list_t sess_list;
    ogs_dbi_policy_t *policy;
} ogs_dbi_policy_slice_t;

typedef struct ogs_dbi_policy_session_s {
    ogs_lnode_t lnode;

    ogs_session_data_t data;

    ogs_dbi_policy_slice_t *slice;
} ogs_dbi_policy_session_t;

/* The policies and QoS profiles of the PCF or PCRF */
typedef struct ogs_dbi_policy_context_s {
    ogs_list_t policy_list;
    bool policy_presence;           /* Also if the list is empty */

#define OGS_DBI_MAX_NUM_OF_QOS_PROFILE 64
    ogs_dbi_qos_profile_t qos_profile[OGS_DBI_MAX_NUM_OF_QOS_PROFILE];
    int num_of_qos_profile;
} ogs_dbi_policy_context_t;

/* Only for the PCF and PCRF. Call ogs_dbi_policy_init() before the policies
 * are parsed. ogs_dbi_policy_final() is safe without it. */
void ogs_dbi_policy_init(void);
void ogs_dbi_policy_final(void);
ogs_dbi_policy_context_t *ogs_dbi_policy_self(void);

ogs_dbi_policy_t *ogs_dbi_policy_add(
        ogs_supi_range_t *supi_range, ogs_plmn_id_t *plmn_id);

/* Return the first policy that matches, or NULL. plmn_id can be NULL. Then, a
 * policy for one PLMN does not match. */
ogs_dbi_policy_t *ogs_dbi_policy_find(
        const char *supi, const ogs_plmn_id_t *plmn_id);

ogs_dbi_policy_slice_t *ogs_dbi_policy_slice_add(
        ogs_dbi_policy_t *policy, const ogs_s_nssai_t *s_nssai);

ogs_dbi_policy_session_t *ogs_dbi_policy_session_add(
        ogs_dbi_policy_slice_t *slice, const char *name);
ogs_dbi_policy_session_t *ogs_dbi_policy_session_find_by_dnn(
        ogs_dbi_policy_slice_t *slice, const char *name);

/*
 * Copy the session of the first policy that matches. Without s_nssai, use the
 * default slice of the policy. The caller frees session_data with
 * OGS_SESSION_DATA_FREE().
 *
 * Return OGS_NOTFOUND if no policy matches, and OGS_ERROR if the policy that
 * matches does not have the slice or the DNN.
 */
int ogs_dbi_policy_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data);

/* Return NULL if no profile has this reference or media type */
const ogs_dbi_qos_profile_t *ogs_dbi_qos_profile_find_by_reference(
        const char *reference);
const ogs_dbi_qos_profile_t *ogs_dbi_qos_profile_find_by_media_type(
        ogs_dbi_media_type_e media_type);

/*
 * Store the 5QI/QCI candidates for a media type in qos_index, most preferred
 * first, and return how many there are. A profile with this media_type gives
 * the only candidate. Otherwise, use the default mapping.
 */
#define OGS_DBI_MAX_NUM_OF_QOS_CANDIDATE 2
int ogs_dbi_qos_candidates_from_media_type(
        ogs_dbi_media_type_e media_type, uint8_t *qos_index);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_POLICY_H */
