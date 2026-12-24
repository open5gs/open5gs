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

#include "ogs-dbi.h"

static ogs_dbi_policy_context_t self;

static OGS_POOL(policy_pool, ogs_dbi_policy_t);
static OGS_POOL(slice_pool, ogs_dbi_policy_slice_t);
static OGS_POOL(session_pool, ogs_dbi_policy_session_t);

static int context_initialized = 0;

static void session_remove(ogs_dbi_policy_session_t *session)
{
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(session);
    slice = session->slice;
    ogs_assert(slice);

    ogs_list_remove(&slice->sess_list, session);

    OGS_SESSION_DATA_FREE(&session->data);

    ogs_pool_free(&session_pool, session);

    ogs_info("SESSION config removed [%d]",
            ogs_list_count(&slice->sess_list));
}

static void session_remove_all(ogs_dbi_policy_slice_t *slice)
{
    ogs_dbi_policy_session_t *session = NULL, *next = NULL;

    ogs_assert(slice);

    ogs_list_for_each_safe(&slice->sess_list, next, session)
        session_remove(session);
}

ogs_dbi_policy_session_t *ogs_dbi_policy_session_add(
        ogs_dbi_policy_slice_t *slice, const char *name)
{
    ogs_dbi_policy_session_t *session = NULL;

    ogs_assert(slice);
    ogs_assert(name);

    ogs_pool_alloc(&session_pool, &session);
    if (!session) {
        ogs_error("Maximum number of session[%d] reached",
                OGS_MAX_NUM_OF_SLICE*OGS_MAX_NUM_OF_SESS);
        return NULL;
    }
    memset(session, 0, sizeof *session);

    session->data.session.name = ogs_strdup(name);
    if (!session->data.session.name) {
        ogs_error("No memory for DNN[%s]", name);
        ogs_pool_free(&session_pool, session);
        return NULL;
    }

    ogs_list_add(&slice->sess_list, session);

    session->slice = slice;

    ogs_info("SESSION config added [%d]",
            ogs_list_count(&slice->sess_list));

    return session;
}

ogs_dbi_policy_session_t *ogs_dbi_policy_session_find_by_dnn(
        ogs_dbi_policy_slice_t *slice, const char *name)
{
    ogs_dbi_policy_session_t *session = NULL;

    ogs_assert(slice);
    ogs_assert(name);

    ogs_list_for_each(&slice->sess_list, session) {
        ogs_assert(session->data.session.name);
        if (strcmp(session->data.session.name, name) == 0)
            break;
    }

    return session;
}

static void slice_remove(ogs_dbi_policy_slice_t *slice)
{
    ogs_dbi_policy_t *policy = NULL;

    ogs_assert(slice);
    policy = slice->policy;
    ogs_assert(policy);

    ogs_list_remove(&policy->slice_list, slice);

    session_remove_all(slice);

    ogs_pool_free(&slice_pool, slice);

    ogs_info("SLICE config removed [%d]",
            ogs_list_count(&policy->slice_list));
}

static void slice_remove_all(ogs_dbi_policy_t *policy)
{
    ogs_dbi_policy_slice_t *slice = NULL, *next = NULL;

    ogs_assert(policy);

    ogs_list_for_each_safe(&policy->slice_list, next, slice)
        slice_remove(slice);
}

ogs_dbi_policy_slice_t *ogs_dbi_policy_slice_add(
        ogs_dbi_policy_t *policy, const ogs_s_nssai_t *s_nssai)
{
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(policy);
    ogs_assert(s_nssai);

    ogs_pool_alloc(&slice_pool, &slice);
    if (!slice) {
        ogs_error("Maximum number of slice[%d] reached",
                OGS_MAX_NUM_OF_SLICE);
        return NULL;
    }
    memset(slice, 0, sizeof *slice);

    slice->data.s_nssai.sst = s_nssai->sst;
    slice->data.s_nssai.sd.v = s_nssai->sd.v;

    ogs_list_init(&slice->sess_list);

    ogs_list_add(&policy->slice_list, slice);

    slice->policy = policy;

    ogs_info("SLICE config added [%d]",
            ogs_list_count(&policy->slice_list));
    return slice;
}

static ogs_dbi_policy_slice_t *slice_find_by_s_nssai(
        ogs_dbi_policy_t *policy, const ogs_s_nssai_t *s_nssai)
{
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(policy);
    ogs_assert(s_nssai);

    ogs_list_for_each(&policy->slice_list, slice) {
        if (slice->data.s_nssai.sst == s_nssai->sst &&
                slice->data.s_nssai.sd.v == s_nssai->sd.v)
            break;
    }

    return slice;
}

/* The first slice with default_indicator, if there is more than one */
static ogs_dbi_policy_slice_t *slice_find_default(ogs_dbi_policy_t *policy)
{
    ogs_dbi_policy_slice_t *slice = NULL;

    ogs_assert(policy);

    ogs_list_for_each(&policy->slice_list, slice) {
        if (slice->data.default_indicator == true)
            break;
    }

    return slice;
}

static void policy_remove(ogs_dbi_policy_t *policy)
{
    ogs_assert(policy);

    ogs_list_remove(&self.policy_list, policy);

    slice_remove_all(policy);

    ogs_pool_free(&policy_pool, policy);

    ogs_info("POLICY config removed [%d]",
            ogs_list_count(&self.policy_list));
}

static void policy_remove_all(void)
{
    ogs_dbi_policy_t *policy = NULL, *next = NULL;

    ogs_list_for_each_safe(&self.policy_list, next, policy)
        policy_remove(policy);
}

ogs_dbi_policy_t *ogs_dbi_policy_add(
        ogs_supi_range_t *supi_range, ogs_plmn_id_t *plmn_id)
{
    ogs_dbi_policy_t *policy = NULL;

    ogs_assert(supi_range || plmn_id);

    ogs_pool_alloc(&policy_pool, &policy);
    if (!policy) {
        ogs_error("Maximum number of policy[%d] reached",
                OGS_MAX_NUM_OF_PLMN);
        return NULL;
    }
    memset(policy, 0, sizeof *policy);

    if (supi_range) {
        int i;

        memcpy(&policy->supi_range, supi_range, sizeof(ogs_supi_range_t));

        ogs_info("SUPI[%d]", policy->supi_range.num);
        for (i = 0; i < policy->supi_range.num; i++)
            ogs_info("    START[%lld]-END[%lld]",
                    (long long)policy->supi_range.start[i],
                    (long long)policy->supi_range.end[i]);

    }
    if (plmn_id) {
        policy->plmn_id_valid = true;
        memcpy(&policy->plmn_id, plmn_id, sizeof(ogs_plmn_id_t));
        ogs_info("PLMN_ID[MCC:%03d.MNC:%03d]",
                ogs_plmn_id_mcc(&policy->plmn_id),
                ogs_plmn_id_mnc(&policy->plmn_id));
    }

    ogs_list_init(&policy->slice_list);

    ogs_list_add(&self.policy_list, policy);

    ogs_info("POLICY config added [%d]",
            ogs_list_count(&self.policy_list));
    return policy;
}

ogs_dbi_policy_t *ogs_dbi_policy_find(
        const char *supi, const ogs_plmn_id_t *plmn_id)
{
    ogs_dbi_policy_t *policy;
    int i;

    char *supi_type = NULL;
    char *supi_id = NULL;
    uint64_t supi_decimal = 0;
    bool supi_decimal_valid;

    ogs_assert(supi);

    /* Do not log an error for a SUPI that is not decimal without a policy */
    if (!ogs_list_first(&self.policy_list))
        return NULL;

    supi_type = ogs_id_get_type(supi);
    ogs_assert(supi_type);
    supi_id = ogs_id_get_value(supi);
    ogs_assert(supi_id);

    /*
     * A SUPI value that is not a decimal number (for example an NAI)
     * cannot fall within any supi_range, so such policies are skipped.
     */
    supi_decimal_valid = ogs_uint64_from_string_decimal(&supi_decimal, supi_id);
    if (supi_decimal_valid == false)
        ogs_warn("SUPI is not decimal; skip policies with supi_range [%s]",
                supi);

    ogs_free(supi_type);
    ogs_free(supi_id);

    ogs_list_for_each(&self.policy_list, policy) {
        /* If supi_range is set, check if supi_decimal falls within
         * any of the defined ranges.
         */
        if (policy->supi_range.num > 0) {
            int in_range = 0;

            if (supi_decimal_valid == false)
                continue;

            for (i = 0; i < policy->supi_range.num; i++) {
                if ((supi_decimal >= policy->supi_range.start[i]) &&
                    (supi_decimal <= policy->supi_range.end[i])) {
                    in_range = 1;
                    break;
                }
            }
            if (!in_range) {
                continue;
            }
        }

        /* If this policy is for one PLMN, skip it unless plmn_id is the
         * same. plmn_id is NULL in the PCRF, and in the PCF if the SMF did
         * not send servingNetwork.
         */
        if (policy->plmn_id_valid &&
            (!plmn_id || memcmp(&policy->plmn_id, plmn_id,
                    sizeof(ogs_plmn_id_t)) != 0)) {
            continue;
        }

        /* Both conditions met; return this policy configuration */
        return policy;
    }

    return NULL;
}

int ogs_dbi_policy_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data)
{
    ogs_dbi_policy_t *policy = NULL;
    ogs_dbi_policy_slice_t *slice = NULL;
    ogs_dbi_policy_session_t *session = NULL;

    ogs_assert(supi);
    ogs_assert(dnn);
    ogs_assert(session_data);

    /* This is not an error. The subscriber can be in subscriber_file or in
     * MongoDB. */
    policy = ogs_dbi_policy_find(supi, plmn_id);
    if (!policy)
        return OGS_NOTFOUND;

    if (s_nssai) {
        slice = slice_find_by_s_nssai(policy, s_nssai);
        if (!slice) {
            ogs_error("No SLICE [SST:%d, SD:0x%x]",
                    s_nssai->sst, s_nssai->sd.v);
            return OGS_ERROR;
        }
    } else {
        /* EPC has no S-NSSAI. pcrf.policy makes one default slice, but
         * policy_file can have other slices before the default one. */
        slice = slice_find_default(policy);
        if (!slice) {
            ogs_error("No default SLICE for EPC");
            return OGS_ERROR;
        }
    }
    session = ogs_dbi_policy_session_find_by_dnn(slice, dnn);
    if (!session) {
        ogs_error("No SESSION [%s]", dnn);
        return OGS_ERROR;
    }

    OGS_STORE_SESSION_DATA(session_data, &session->data);

    return OGS_OK;
}

static void qos_profile_remove_all(void)
{
    int i;

    for (i = 0; i < self.num_of_qos_profile; i++) {
        if (self.qos_profile[i].reference)
            ogs_free(self.qos_profile[i].reference);
    }

    memset(self.qos_profile, 0, sizeof(self.qos_profile));
    self.num_of_qos_profile = 0;
}

const ogs_dbi_qos_profile_t *ogs_dbi_qos_profile_find_by_reference(
        const char *reference)
{
    int i;

    ogs_assert(reference);

    for (i = 0; i < self.num_of_qos_profile; i++) {
        if (self.qos_profile[i].reference &&
            !strcmp(self.qos_profile[i].reference, reference))
            return &self.qos_profile[i];
    }

    return NULL;
}

const ogs_dbi_qos_profile_t *ogs_dbi_qos_profile_find_by_media_type(
        ogs_dbi_media_type_e media_type)
{
    int i;

    ogs_assert(media_type != OGS_DBI_MEDIA_TYPE_NONE);

    for (i = 0; i < self.num_of_qos_profile; i++) {
        if (self.qos_profile[i].media_type == media_type)
            return &self.qos_profile[i];
    }

    return NULL;
}

int ogs_dbi_qos_candidates_from_media_type(
        ogs_dbi_media_type_e media_type, uint8_t *qos_index)
{
    const ogs_dbi_qos_profile_t *qos_profile = NULL;

    ogs_assert(qos_index);

    qos_profile = ogs_dbi_qos_profile_find_by_media_type(media_type);
    if (qos_profile) {
        qos_index[0] = qos_profile->qos_index;
        return 1;
    }

    /*
     * The example derivation in TS 29.213 Table 6.3.1 for the QCI and
     * TS 29.513 clause 7.3.3 for the 5QI. CONTROL keeps 5, the default
     * bearer or flow used for IMS signalling.
     */
    switch (media_type) {
    case OGS_DBI_MEDIA_TYPE_AUDIO:
        qos_index[0] = OGS_QOS_INDEX_1;
        return 1;
    case OGS_DBI_MEDIA_TYPE_VIDEO:
        qos_index[0] = OGS_QOS_INDEX_2;
        return 1;
    case OGS_DBI_MEDIA_TYPE_CONTROL:
        qos_index[0] = OGS_QOS_INDEX_5;
        return 1;
    case OGS_DBI_MEDIA_TYPE_APPLICATION:
        /* 1 or 2; 2 when the SSD is unknown (TS 29.213 NOTE 6) */
        qos_index[0] = OGS_QOS_INDEX_2;
        qos_index[1] = OGS_QOS_INDEX_1;
        return 2;
    default:
        /* The callers pass only the media types above */
        ogs_assert_if_reached();
        return 0;
    }
}

void ogs_dbi_policy_init(void)
{
    ogs_assert(context_initialized == 0);

    memset(&self, 0, sizeof(self));

    ogs_pool_init(&policy_pool, OGS_MAX_NUM_OF_PLMN);
    ogs_pool_init(&slice_pool, OGS_MAX_NUM_OF_SLICE);
    ogs_pool_init(&session_pool, OGS_MAX_NUM_OF_SLICE*OGS_MAX_NUM_OF_SESS);

    context_initialized = 1;
}

void ogs_dbi_policy_final(void)
{
    if (!context_initialized)
        return;

    policy_remove_all();
    qos_profile_remove_all();

    ogs_pool_final(&policy_pool);
    ogs_pool_final(&slice_pool);
    ogs_pool_final(&session_pool);

    context_initialized = 0;
}

ogs_dbi_policy_context_t *ogs_dbi_policy_self(void)
{
    return &self;
}
