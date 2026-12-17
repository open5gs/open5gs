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

#include "sbi-path.h"

static pcf_context_t self;

int __pcf_log_domain;

static OGS_POOL(pcf_ue_am_pool, pcf_ue_am_t);
static OGS_POOL(pcf_ue_sm_pool, pcf_ue_sm_t);
static OGS_POOL(pcf_sess_pool, pcf_sess_t);
static OGS_POOL(pcf_app_pool, pcf_app_t);

static int context_initialized = 0;

static void pcf_qos_profile_clear(void);
static void clear_ipv4addr(pcf_sess_t *sess);
static void clear_ipv6prefix(pcf_sess_t *sess);

void pcf_context_init(void)
{
    ogs_assert(context_initialized == 0);

    /* Initialize PCF context */
    memset(&self, 0, sizeof(pcf_context_t));

    ogs_log_install_domain(&__ogs_dbi_domain, "dbi", ogs_core()->log.level);
    ogs_log_install_domain(&__pcf_log_domain, "pcf", ogs_core()->log.level);

    ogs_pool_init(&pcf_ue_am_pool, ogs_global_conf()->max.ue);
    ogs_pool_init(&pcf_ue_sm_pool, ogs_global_conf()->max.ue);
    ogs_pool_init(&pcf_sess_pool, ogs_app()->pool.sess);
    ogs_pool_init(&pcf_app_pool, ogs_app()->pool.sess);

    ogs_list_init(&self.pcf_ue_am_list);
    ogs_list_init(&self.pcf_ue_sm_list);

    self.supi_am_hash = ogs_hash_make();
    ogs_assert(self.supi_am_hash);
    self.supi_sm_hash = ogs_hash_make();
    ogs_assert(self.supi_sm_hash);
    self.ipv4addr_hash = ogs_hash_make();
    ogs_assert(self.ipv4addr_hash);
    self.ipv6prefix_hash = ogs_hash_make();
    ogs_assert(self.ipv6prefix_hash);

    context_initialized = 1;
}

void pcf_context_final(void)
{
    ogs_assert(context_initialized == 1);

    pcf_ue_am_remove_all();
    pcf_ue_sm_remove_all();

    pcf_qos_profile_clear();

    ogs_assert(self.supi_am_hash);
    ogs_hash_destroy(self.supi_am_hash);
    ogs_assert(self.supi_sm_hash);
    ogs_hash_destroy(self.supi_sm_hash);
    ogs_assert(self.ipv4addr_hash);
    ogs_hash_destroy(self.ipv4addr_hash);
    ogs_assert(self.ipv6prefix_hash);
    ogs_hash_destroy(self.ipv6prefix_hash);

    ogs_pool_final(&pcf_app_pool);
    ogs_pool_final(&pcf_sess_pool);
    ogs_pool_final(&pcf_ue_am_pool);
    ogs_pool_final(&pcf_ue_sm_pool);

    context_initialized = 0;
}

pcf_context_t *pcf_self(void)
{
    return &self;
}

static void pcf_qos_profile_clear(void)
{
    int i;

    for (i = 0; i < self.num_of_qos_profile; i++)
        ogs_free(self.qos_profile[i].reference);

    memset(self.qos_profile, 0, sizeof(self.qos_profile));
    self.num_of_qos_profile = 0;
}

static int pcf_context_prepare(void)
{
    pcf_qos_profile_clear();
    memset(self.arp_priority_level, 0, sizeof(self.arp_priority_level));
    return OGS_OK;
}

static int pcf_context_validation(void)
{
    return OGS_OK;
}

static int slice_conf_prepare(void)
{
    return OGS_OK;
}

static int slice_conf_validation(void)
{
    return OGS_OK;
}

static int parse_slice_conf(
        ogs_yaml_iter_t *parent, ogs_app_policy_conf_t *policy_conf)
{
    int rv;
    ogs_yaml_iter_t slice_array, slice_iter;

    ogs_assert(parent);
    ogs_assert(policy_conf);

    rv = slice_conf_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_recurse(parent, &slice_array);
    do {
        ogs_app_slice_conf_t *slice_conf = NULL;
        ogs_s_nssai_t s_nssai;
        bool sst_presence = false;
        bool default_indicator = false;

        s_nssai.sst = 0;
        s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

        OGS_YAML_ARRAY_NEXT(&slice_array, &slice_iter);
        while (ogs_yaml_iter_next(&slice_iter)) {
            const char *slice_key = ogs_yaml_iter_key(&slice_iter);
            if (!slice_key) {
                ogs_error("Invalid key in pcf.policy.slice");
                return OGS_ERROR;
            }
            if (!strcmp(slice_key, OGS_SST_STRING)) {
                const char *v = ogs_yaml_iter_value(&slice_iter);
                if (!v) {
                    ogs_error("Cannot read pcf.policy.slice.sst");
                    return OGS_ERROR;
                }
                sst_presence = true;
                s_nssai.sst = atoi(v);
            } else if (!strcmp(slice_key, OGS_SD_STRING)) {
                const char *v = ogs_yaml_iter_value(&slice_iter);
                if (!v) {
                    ogs_error("Cannot read pcf.policy.slice.sd");
                    return OGS_ERROR;
                }
                s_nssai.sd = ogs_s_nssai_sd_from_string(v);
            } else if (!strcmp(slice_key, OGS_DEFAULT_INDICATOR_STRING)) {
                int enabled = ogs_yaml_iter_bool(&slice_iter);
                if (enabled == OGS_ERROR) {
                    ogs_error("Cannot read pcf.policy.slice.default_indicator");
                    return OGS_ERROR;
                }
                default_indicator = enabled;
            }
        }

        if (sst_presence) {
            slice_conf = ogs_app_slice_conf_add(policy_conf, &s_nssai);
            if (!slice_conf) {
                ogs_error("ogs_app_slice_conf_add() failed [SST:%d,SD:0x%x]",
                        s_nssai.sst, s_nssai.sd.v);
                return OGS_ERROR;
            }
            slice_conf->data.default_indicator = default_indicator;
        } else {
            ogs_error("No SST");
            return OGS_ERROR;
        }

        OGS_YAML_ARRAY_RECURSE(&slice_array, &slice_iter);
        while (ogs_yaml_iter_next(&slice_iter)) {
            const char *slice_key = ogs_yaml_iter_key(&slice_iter);
            if (!slice_key) {
                ogs_error("Invalid key in pcf.policy.slice");
                return OGS_ERROR;
            }
            if (!strcmp(slice_key, OGS_SESSION_STRING)) {
                rv = ogs_app_parse_session_conf(&slice_iter, slice_conf);
                if (rv != OGS_OK) {
                    ogs_error("parse_session_conf() failed");
                    return rv;
                }
            }
        }

    } while (ogs_yaml_iter_type(&slice_array) == YAML_SEQUENCE_NODE);

    rv = slice_conf_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

static int policy_conf_prepare(void)
{
    return OGS_OK;
}

static int policy_conf_validation(void)
{
    int rv;

    rv = ogs_app_check_policy_conf();
    if (rv != OGS_OK) {
        ogs_error("ogs_app_check_policy_conf() failed");
        return OGS_ERROR;
    }

    return OGS_OK;
}

static bool pcf_qos_profile_reference_exists(const char *reference)
{
    int i;

    ogs_assert(reference);

    for (i = 0; i < self.num_of_qos_profile; i++) {
        if (!strcmp(self.qos_profile[i].reference, reference))
            return true;
    }

    return false;
}

static int parse_policy_conf(ogs_yaml_iter_t *parent)
{
    int rv;
    ogs_yaml_iter_t policy_array, policy_iter;

    ogs_assert(parent);

    rv = policy_conf_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_recurse(parent, &policy_array);
    do {
        const char *mnc = NULL, *mcc = NULL;
        ogs_app_policy_conf_t *policy_conf = NULL;
        ogs_supi_range_t supi_range;

        memset(&supi_range, 0, sizeof(ogs_supi_range_t));

        OGS_YAML_ARRAY_NEXT(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in pcf.policy");
                return OGS_ERROR;
            }
            if (!strcmp(policy_key, "plmn_id")) {
                ogs_yaml_iter_t plmn_id_iter;

                ogs_yaml_iter_recurse(&policy_iter, &plmn_id_iter);
                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                    const char *id_key = ogs_yaml_iter_key(&plmn_id_iter);
                    if (!id_key) {
                        ogs_error("Invalid key in pcf.policy.plmn_id");
                        return OGS_ERROR;
                    }
                    if (!strcmp(id_key, "mcc")) {
                        mcc = ogs_yaml_iter_value(&plmn_id_iter);
                        if (!mcc) {
                            ogs_error("Cannot read pcf.policy.plmn_id.mcc");
                            return OGS_ERROR;
                        }
                    } else if (!strcmp(id_key, "mnc")) {
                        mnc = ogs_yaml_iter_value(&plmn_id_iter);
                        if (!mnc) {
                            ogs_error("Cannot read pcf.policy.plmn_id.mnc");
                            return OGS_ERROR;
                        }
                    }
                }
            } else if (!strcmp(policy_key, "supi_range")) {
                rv = ogs_app_parse_supi_range_conf(&policy_iter, &supi_range);
                if (rv != OGS_OK) {
                    ogs_error("ogs_app_parse_supi_range_conf() failed");
                    return rv;
                }
            }
        }

        if (supi_range.num || (mcc && mnc)) {
            ogs_plmn_id_t plmn_id;
            if (mcc && mnc)
                ogs_plmn_id_build(&plmn_id, atoi(mcc), atoi(mnc), strlen(mnc));
            policy_conf = ogs_app_policy_conf_add(
                    supi_range.num ? &supi_range : NULL,
                    (mcc && mnc) ? &plmn_id : NULL);
            if (!policy_conf) {
                ogs_error("ogs_app_policy_conf_add() failed "
                        "[supi_range.num:%d] [MCC:%s, MNC:%s]",
                        supi_range.num, mcc, mnc);
                return OGS_ERROR;
            }
        } else {
            ogs_error("No SUPI Range[%d] OR PLMN-ID [MCC:%s, MNC:%s]",
                    supi_range.num, mcc, mnc);
            return OGS_ERROR;
        }

        OGS_YAML_ARRAY_RECURSE(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in pcf.policy");
                return OGS_ERROR;
            }
            if (!strcmp(policy_key, OGS_SLICE_STRING)) {
                rv = parse_slice_conf(&policy_iter, policy_conf);
                if (rv != OGS_OK) {
                    ogs_error("parse_slice_conf() failed");
                    return rv;
                }
            }
        }

    } while (ogs_yaml_iter_type(&policy_array) == YAML_SEQUENCE_NODE);

    rv = policy_conf_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

static int parse_qos_profiles_conf(ogs_yaml_iter_t *parent)
{
    ogs_yaml_iter_t profile_array, profile_iter;

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &profile_array);
    do {
        const char *reference = NULL;
        const char *qos_index_string = NULL;
        char *end = NULL;
        long qos_index = 0;

        OGS_YAML_ARRAY_NEXT(&profile_array, &profile_iter);
        while (ogs_yaml_iter_next(&profile_iter)) {
            const char *profile_key = ogs_yaml_iter_key(&profile_iter);
            if (!profile_key) {
                ogs_error("Invalid key in pcf.qos_profiles");
                return OGS_ERROR;
            }

            if (!strcmp(profile_key, "reference")) {
                reference = ogs_yaml_iter_value(&profile_iter);
                if (!reference) {
                    ogs_error("Cannot read pcf.qos_profiles.reference");
                    return OGS_ERROR;
                }
            } else if (!strcmp(profile_key, "qos_index")) {
                qos_index_string = ogs_yaml_iter_value(&profile_iter);
                if (!qos_index_string) {
                    ogs_error("Cannot read pcf.qos_profiles.qos_index");
                    return OGS_ERROR;
                }
            } else {
                ogs_warn("unknown qos_profiles key `%s`", profile_key);
            }
        }

        if (!reference || !reference[0]) {
            ogs_warn("Ignore qos_profiles entry without reference");
            goto next;
        }

        if (!qos_index_string || !qos_index_string[0]) {
            ogs_warn("Ignore qos_profiles[%s] without qos_index", reference);
            goto next;
        }

        qos_index = strtol(qos_index_string, &end, 10);
        if (*end || qos_index <= 0 || qos_index > UINT8_MAX) {
            ogs_warn("Ignore qos_profiles[%s] invalid qos_index [%s]",
                    reference, qos_index_string);
            goto next;
        }

        if (pcf_qos_profile_reference_exists(reference)) {
            ogs_warn("Ignore duplicate qos_profiles reference [%s]", reference);
            goto next;
        }

        if (self.num_of_qos_profile >= OGS_PCF_MAX_NUM_OF_QOS_PROFILE) {
            ogs_warn("Ignore qos_profiles[%s] beyond max [%d]",
                    reference, OGS_PCF_MAX_NUM_OF_QOS_PROFILE);
            goto next;
        }

        self.qos_profile[self.num_of_qos_profile].reference =
            ogs_strdup(reference);
        ogs_assert(self.qos_profile[self.num_of_qos_profile].reference);
        self.qos_profile[self.num_of_qos_profile].qos_index =
            (uint8_t)qos_index;
        self.num_of_qos_profile++;

next:
        ;
    } while (ogs_yaml_iter_type(&profile_array) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

static int parse_reservation_priorities_conf(ogs_yaml_iter_t *parent)
{
    ogs_yaml_iter_t array, iter;

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &array);
    do {
        const char *res_prio_string = NULL;
        const char *priority_level_string = NULL;
        OpenAPI_reserv_priority_e res_prio = OpenAPI_reserv_priority_NULL;
        char *end = NULL;
        long priority_level = 0;

        OGS_YAML_ARRAY_NEXT(&array, &iter);
        while (ogs_yaml_iter_next(&iter)) {
            const char *key = ogs_yaml_iter_key(&iter);
            if (!key) {
                ogs_error("Invalid key in pcf.reservation_priorities");
                return OGS_ERROR;
            }

            if (!strcmp(key, "res_prio")) {
                res_prio_string = ogs_yaml_iter_value(&iter);
                if (!res_prio_string) {
                    ogs_error("Cannot read "
                            "pcf.reservation_priorities.res_prio");
                    return OGS_ERROR;
                }
            } else if (!strcmp(key, "priority_level")) {
                priority_level_string = ogs_yaml_iter_value(&iter);
                if (!priority_level_string) {
                    ogs_error("Cannot read "
                            "pcf.reservation_priorities.priority_level");
                    return OGS_ERROR;
                }
            } else {
                ogs_warn("unknown reservation_priorities key `%s`", key);
            }
        }

        if (!res_prio_string || !res_prio_string[0]) {
            ogs_warn("Ignore reservation_priorities entry without res_prio");
            goto next;
        }

        res_prio = OpenAPI_reserv_priority_FromString((char *)res_prio_string);
        if (res_prio == OpenAPI_reserv_priority_NULL) {
            ogs_warn("Ignore reservation_priorities invalid res_prio [%s]",
                    res_prio_string);
            goto next;
        }

        if (!priority_level_string || !priority_level_string[0]) {
            ogs_warn("Ignore reservation_priorities[%s] "
                    "without priority_level", res_prio_string);
            goto next;
        }

        priority_level = strtol(priority_level_string, &end, 10);
        if (*end || priority_level < 1 || priority_level > 15) {
            ogs_warn("Ignore reservation_priorities[%s] "
                    "invalid priority_level [%s]",
                    res_prio_string, priority_level_string);
            goto next;
        }

        if (self.arp_priority_level[res_prio]) {
            ogs_warn("Ignore duplicate reservation_priorities res_prio [%s]",
                    res_prio_string);
            goto next;
        }

        self.arp_priority_level[res_prio] = (uint8_t)priority_level;

next:
        ;
    } while (ogs_yaml_iter_type(&array) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

int pcf_context_parse_config(void)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;
    int idx = 0;

    document = ogs_app()->document;
    ogs_assert(document);

    rv = pcf_context_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if ((!strcmp(root_key, "pcf")) &&
            (idx++ == ogs_app()->config_section_id)) {
            ogs_yaml_iter_t pcf_iter;
            ogs_yaml_iter_recurse(&root_iter, &pcf_iter);
            while (ogs_yaml_iter_next(&pcf_iter)) {
                const char *pcf_key = ogs_yaml_iter_key(&pcf_iter);
                if (!pcf_key) {
                    ogs_error("Invalid key in pcf");
                    return OGS_ERROR;
                }
                if (!strcmp(pcf_key, "default")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "sbi")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "nrf")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "scp")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "service_name")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "discovery")) {
                    /* handle config in sbi library */
                } else if (!strcmp(pcf_key, "metrics")) {
                    /* handle config in metrics library */
                } else if (!strcmp(pcf_key, "qos_profiles")) {
                    rv = parse_qos_profiles_conf(&pcf_iter);
                    if (rv != OGS_OK) {
                        ogs_error("parse_qos_profiles_conf() failed");
                        return rv;
                    }
                } else if (!strcmp(pcf_key, "reservation_priorities")) {
                    rv = parse_reservation_priorities_conf(&pcf_iter);
                    if (rv != OGS_OK) {
                        ogs_error(
                            "parse_reservation_priorities_conf() failed");
                        return rv;
                    }
                } else if (!strcmp(pcf_key, OGS_POLICY_STRING)) {
                    rv = parse_policy_conf(&pcf_iter);
                    if (rv != OGS_OK) {
                        ogs_error("parse_policy_conf() failed");
                        return rv;
                    }
                } else
                    ogs_warn("unknown key `%s`", pcf_key);
            }
        }
    }

    rv = pcf_context_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

pcf_ue_am_t *pcf_ue_am_add(char *supi)
{
    pcf_event_t e;
    pcf_ue_am_t *pcf_ue_am = NULL;

    ogs_assert(supi);

    ogs_pool_id_calloc(&pcf_ue_am_pool, &pcf_ue_am);
    if (!pcf_ue_am) {
        ogs_error("No PCF AM UE context available");
        return NULL;
    }

    /* SBI Type */
    pcf_ue_am->sbi.type = OGS_SBI_OBJ_UE_TYPE;

    /* SBI Features */
    OGS_SBI_FEATURES_SET(pcf_ue_am->am_policy_control_features,
            OGS_SBI_NPCF_AM_POLICY_CONTROL_UE_AMBR_AUTHORIZATION);

    pcf_ue_am->association_id = ogs_msprintf("%d",
            (int)ogs_pool_index(&pcf_ue_am_pool, pcf_ue_am));
    ogs_assert(pcf_ue_am->association_id);

    pcf_ue_am->supi = ogs_strdup(supi);
    ogs_assert(pcf_ue_am->supi);
    ogs_hash_set(self.supi_am_hash, pcf_ue_am->supi, strlen(pcf_ue_am->supi), pcf_ue_am);

    memset(&e, 0, sizeof(e));
    e.pcf_ue_am_id = pcf_ue_am->id;
    ogs_fsm_init(&pcf_ue_am->sm, pcf_am_state_initial, pcf_am_state_final, &e);

    ogs_list_add(&self.pcf_ue_am_list, pcf_ue_am);

    return pcf_ue_am;
}

void pcf_ue_am_remove(pcf_ue_am_t *pcf_ue_am)
{
    pcf_event_t e;

    ogs_assert(pcf_ue_am);

    ogs_list_remove(&self.pcf_ue_am_list, pcf_ue_am);

    memset(&e, 0, sizeof(e));
    e.pcf_ue_am_id = pcf_ue_am->id;
    ogs_fsm_fini(&pcf_ue_am->sm, &e);

    /* Free SBI object memory */
    if (ogs_list_count(&pcf_ue_am->sbi.xact_list))
        ogs_error("UE transaction [%d]",
                ogs_list_count(&pcf_ue_am->sbi.xact_list));
    ogs_sbi_object_free(&pcf_ue_am->sbi);

    OpenAPI_policy_association_request_free(pcf_ue_am->policy_association_request);
    if (pcf_ue_am->subscribed_ue_ambr)
        OpenAPI_ambr_free(pcf_ue_am->subscribed_ue_ambr);

    ogs_assert(pcf_ue_am->association_id);
    ogs_free(pcf_ue_am->association_id);

    ogs_assert(pcf_ue_am->supi);
    ogs_hash_unset_if_owner(self.supi_am_hash,
            pcf_ue_am->supi, strlen(pcf_ue_am->supi), pcf_ue_am);
    ogs_free(pcf_ue_am->supi);

    if (pcf_ue_am->notification_uri)
        ogs_free(pcf_ue_am->notification_uri);
    if (pcf_ue_am->namf.client)
        ogs_sbi_client_remove(pcf_ue_am->namf.client);

    if (pcf_ue_am->gpsi)
        ogs_free(pcf_ue_am->gpsi);
    if (pcf_ue_am->pei)
        ogs_free(pcf_ue_am->pei);

    ogs_pool_id_free(&pcf_ue_am_pool, pcf_ue_am);
}

void pcf_ue_am_remove_all(void)
{
    pcf_ue_am_t *pcf_ue_am = NULL, *next = NULL;;

    ogs_list_for_each_safe(&self.pcf_ue_am_list, next, pcf_ue_am)
        pcf_ue_am_remove(pcf_ue_am);
}

pcf_ue_am_t *pcf_ue_am_find_by_supi(char *supi)
{
    ogs_assert(supi);
    return (pcf_ue_am_t *)ogs_hash_get(self.supi_am_hash, supi, strlen(supi));
}

pcf_ue_am_t *pcf_ue_am_find_by_association_id(char *association_id)
{
    ogs_assert(association_id);
    return ogs_pool_find(&pcf_ue_am_pool, atoll(association_id));
}

pcf_ue_sm_t *pcf_ue_sm_add(char *supi)
{
    pcf_ue_sm_t *pcf_ue_sm = NULL;

    ogs_assert(supi);

    ogs_pool_id_calloc(&pcf_ue_sm_pool, &pcf_ue_sm);
    if (!pcf_ue_sm) {
        ogs_error("No PCF SM UE context available");
        return NULL;
    }

    pcf_ue_sm->supi = ogs_strdup(supi);
    ogs_assert(pcf_ue_sm->supi);
    ogs_hash_set(self.supi_sm_hash, pcf_ue_sm->supi, strlen(pcf_ue_sm->supi), pcf_ue_sm);

    ogs_list_add(&self.pcf_ue_sm_list, pcf_ue_sm);

    return pcf_ue_sm;
}

void pcf_ue_sm_remove(pcf_ue_sm_t *pcf_ue_sm)
{
    ogs_assert(pcf_ue_sm);

    ogs_list_remove(&self.pcf_ue_sm_list, pcf_ue_sm);

    pcf_sess_remove_all(pcf_ue_sm);

    ogs_assert(pcf_ue_sm->supi);
    ogs_hash_unset_if_owner(self.supi_sm_hash,
            pcf_ue_sm->supi, strlen(pcf_ue_sm->supi), pcf_ue_sm);
    ogs_free(pcf_ue_sm->supi);

    if (pcf_ue_sm->gpsi)
        ogs_free(pcf_ue_sm->gpsi);

    ogs_pool_id_free(&pcf_ue_sm_pool, pcf_ue_sm);
}

void pcf_ue_sm_remove_all(void)
{
    pcf_ue_sm_t *pcf_ue_sm = NULL, *next = NULL;;

    ogs_list_for_each_safe(&self.pcf_ue_sm_list, next, pcf_ue_sm)
        pcf_ue_sm_remove(pcf_ue_sm);
}

pcf_ue_sm_t *pcf_ue_sm_find_by_supi(char *supi)
{
    ogs_assert(supi);
    return (pcf_ue_sm_t *)ogs_hash_get(self.supi_sm_hash, supi, strlen(supi));
}

pcf_ue_sm_t *pcf_ue_sm_find_by_association_id(char *association_id)
{
    ogs_assert(association_id);
    return ogs_pool_find(&pcf_ue_sm_pool, atoll(association_id));
}

pcf_sess_t *pcf_sess_add(pcf_ue_sm_t *pcf_ue_sm, uint8_t psi)
{
    pcf_event_t e;
    pcf_sess_t *sess = NULL;

    ogs_assert(pcf_ue_sm);
    ogs_assert(psi != OGS_NAS_PDU_SESSION_IDENTITY_UNASSIGNED);

    ogs_pool_id_calloc(&pcf_sess_pool, &sess);
    if (!sess) {
        ogs_error("No PCF session context available");
        return NULL;
    }

    ogs_list_init(&sess->app_list);

    /* SBI Type */
    sess->sbi.type = OGS_SBI_OBJ_SESS_TYPE;

    /* SBI Features */
    OGS_SBI_FEATURES_SET(sess->smpolicycontrol_features,
            OGS_SBI_NPCF_SMPOLICYCONTROL_DN_AUTHORIZATION);

    OGS_SBI_FEATURES_SET(sess->management_features,
            OGS_SBI_NBSF_MANAGEMENT_BINDING_UPDATE);

    OGS_SBI_FEATURES_SET(sess->policyauthorization_features,
            OGS_SBI_NPCF_POLICYAUTHORIZATION_SPONSORED_CONNECTIVITY);
    OGS_SBI_FEATURES_SET(sess->policyauthorization_features,
            OGS_SBI_NPCF_POLICYAUTHORIZATION_IMS_SBI);

    sess->sm_policy_id = ogs_msprintf("%d",
            (int)ogs_pool_index(&pcf_sess_pool, sess));
    ogs_assert(sess->sm_policy_id);

    sess->pcf_ue_sm_id = pcf_ue_sm->id;
    sess->psi = psi;

    sess->s_nssai.sst = 0;
    sess->s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    memset(&e, 0, sizeof(e));
    e.sess_id = sess->id;
    ogs_fsm_init(&sess->sm, pcf_sm_state_initial, pcf_sm_state_final, &e);

    ogs_list_add(&pcf_ue_sm->sess_list, sess);

    return sess;
}

void pcf_sess_remove(pcf_sess_t *sess)
{
    pcf_event_t e;
    pcf_ue_sm_t *pcf_ue_sm = NULL;

    ogs_assert(sess);
    pcf_ue_sm = pcf_ue_sm_find_by_id(sess->pcf_ue_sm_id);
    ogs_assert(pcf_ue_sm);

    ogs_list_remove(&pcf_ue_sm->sess_list, sess);

    memset(&e, 0, sizeof(e));
    e.sess_id = sess->id;
    ogs_fsm_fini(&sess->sm, &e);

    /* Free SBI object memory */
    if (ogs_list_count(&sess->sbi.xact_list))
        ogs_error("Session transaction [%d]",
                ogs_list_count(&sess->sbi.xact_list));
    ogs_sbi_object_free(&sess->sbi);

    pcf_app_remove_all(sess);

    ogs_assert(sess->sm_policy_id);
    ogs_free(sess->sm_policy_id);

    PCF_BINDING_CLEAR(sess);
    if (sess->binding.client)
        ogs_sbi_client_remove(sess->binding.client);

    if (sess->dnn)
        ogs_free(sess->dnn);
    if (sess->full_dnn)
        ogs_free(sess->full_dnn);

    if (sess->notification_uri)
        ogs_free(sess->notification_uri);
    if (sess->nsmf.client)
        ogs_sbi_client_remove(sess->nsmf.client);

    clear_ipv4addr(sess);
    clear_ipv6prefix(sess);

    OpenAPI_clear_and_free_string_list(sess->ipv4_frame_route_list);
    OpenAPI_clear_and_free_string_list(sess->ipv6_frame_route_list);

    if (sess->subscribed_sess_ambr)
        OpenAPI_ambr_free(sess->subscribed_sess_ambr);
    if (sess->subscribed_default_qos)
        OpenAPI_subscribed_default_qos_free(sess->subscribed_default_qos);

    ogs_pool_id_free(&pcf_sess_pool, sess);
}

void pcf_sess_remove_all(pcf_ue_sm_t *pcf_ue_sm)
{
    pcf_sess_t *sess = NULL, *next_sess = NULL;

    ogs_assert(pcf_ue_sm);

    ogs_list_for_each_safe(&pcf_ue_sm->sess_list, next_sess, sess)
        pcf_sess_remove(sess);
}

static void clear_ipv4addr(pcf_sess_t *sess)
{
    ogs_assert(sess);

    if (sess->ipv4addr_string) {
        ogs_hash_set(self.ipv4addr_hash,
                &sess->ipv4addr, sizeof(sess->ipv4addr), NULL);
        ogs_free(sess->ipv4addr_string);
        sess->ipv4addr_string = NULL;
    }
}

static void clear_ipv6prefix(pcf_sess_t *sess)
{
    ogs_assert(sess);

    if (sess->ipv6prefix_string) {
        ogs_hash_set(self.ipv6prefix_hash,
                &sess->ipv6prefix, (sess->ipv6prefix.len >> 3) + 1, NULL);
        ogs_free(sess->ipv6prefix_string);
        sess->ipv6prefix_string = NULL;
    }
}

bool pcf_sess_set_ipv4addr(pcf_sess_t *sess, char *ipv4addr_string)
{
    int rv;

    ogs_assert(sess);
    ogs_assert(ipv4addr_string);

    clear_ipv4addr(sess);

    rv = ogs_ipv4_from_string(&sess->ipv4addr, ipv4addr_string);
    if (rv != OGS_OK) {
        ogs_error("ogs_ipv4_from_string() failed");
        return false;
    }

    sess->ipv4addr_string = ogs_strdup(ipv4addr_string);
    if (!sess->ipv4addr_string) {
        ogs_error("ogs_strdup() failed");
        return false;
    }

    ogs_hash_set(self.ipv4addr_hash,
            &sess->ipv4addr, sizeof(sess->ipv4addr), sess);

    return true;
}

bool pcf_sess_set_ipv6prefix(pcf_sess_t *sess, char *ipv6prefix_string)
{
    int rv;

    ogs_assert(sess);
    ogs_assert(ipv6prefix_string);

    clear_ipv6prefix(sess);

    rv = ogs_ipv6prefix_from_string(
            sess->ipv6prefix.addr6, &sess->ipv6prefix.len, ipv6prefix_string);
    if (rv != OGS_OK) {
        ogs_error("ogs_ipv6prefix_from_string() failed");
        return false;
    }

    if (sess->ipv6prefix.len != OGS_IPV6_128_PREFIX_LEN) {
        ogs_error("Unsupported IPv6 prefix length [%d] in [%s]: "
                "expected /%d", sess->ipv6prefix.len, ipv6prefix_string,
                OGS_IPV6_128_PREFIX_LEN);
        return false;
    }

    sess->ipv6prefix_string = ogs_strdup(ipv6prefix_string);
    if (!sess->ipv6prefix_string) {
        ogs_error("ogs_strdup() failed");
        return false;
    }

    ogs_hash_set(self.ipv6prefix_hash,
            &sess->ipv6prefix, (sess->ipv6prefix.len >> 3) + 1, sess);

    return true;
}

pcf_sess_t *pcf_sess_find(uint32_t index)
{
    return ogs_pool_find(&pcf_sess_pool, index);
}

pcf_sess_t *pcf_sess_find_by_sm_policy_id(char *sm_policy_id)
{
    ogs_assert(sm_policy_id);
    return pcf_sess_find(atoll(sm_policy_id));
}

pcf_sess_t *pcf_sess_find_by_psi(pcf_ue_sm_t *pcf_ue_sm, uint8_t psi)
{
    pcf_sess_t *sess = NULL;

    ogs_assert(pcf_ue_sm);

    ogs_list_for_each(&pcf_ue_sm->sess_list, sess)
        if (psi == sess->psi) return sess;

    return NULL;
}

pcf_sess_t *pcf_sess_find_by_ipv4addr(char *ipv4addr_string)
{
    uint32_t ipv4addr;
    int rv;

    ogs_assert(ipv4addr_string);

    rv = ogs_ipv4_from_string(&ipv4addr, ipv4addr_string);
    if (rv != OGS_OK) {
        ogs_error("ogs_ipv4_from_string() failed");
        return NULL;
    }

    return ogs_hash_get(self.ipv4addr_hash, &ipv4addr, sizeof(ipv4addr));
}

int pcf_sessions_number_by_snssai_and_dnn(
        pcf_ue_sm_t *pcf_ue_sm, ogs_s_nssai_t *s_nssai, char *dnn)
{
    int number_of_sessions = 0;
    pcf_sess_t *sess = NULL;

    ogs_assert(s_nssai);
    ogs_assert(dnn);

    ogs_list_for_each(&pcf_ue_sm->sess_list, sess)
        if (sess->s_nssai.sst == s_nssai->sst &&
            sess->dnn && ogs_strcasecmp(sess->dnn, dnn) == 0)
            number_of_sessions++;

    return number_of_sessions;
}

pcf_sess_t *pcf_sess_find_by_ipv6addr(char *ipv6addr_string)
{
    int rv;
    ogs_sockaddr_t tmp;
    struct {
        uint8_t len;
        uint8_t addr6[OGS_IPV6_LEN];
    } ipv6prefix;

    ogs_assert(ipv6addr_string);

    rv = ogs_inet_pton(AF_INET6, ipv6addr_string, &tmp);
    if (rv != OGS_OK) {
        ogs_error("ogs_inet_pton() failed");
        return NULL;
    }

    memcpy(ipv6prefix.addr6, tmp.sin6.sin6_addr.s6_addr, OGS_IPV6_LEN);
    ipv6prefix.len = OGS_IPV6_128_PREFIX_LEN;

    return ogs_hash_get(self.ipv6prefix_hash,
            &ipv6prefix, (ipv6prefix.len >> 3) + 1);
}

pcf_sess_t *pcf_sess_find_by_ipv6prefix(char *ipv6prefix_string)
{
    int rv;
    struct {
        uint8_t len;
        uint8_t addr6[OGS_IPV6_LEN];
    } ipv6prefix;

    ogs_assert(ipv6prefix_string);

    rv = ogs_ipv6prefix_from_string(
            ipv6prefix.addr6, &ipv6prefix.len, ipv6prefix_string);
    if (rv != OGS_OK) {
        ogs_error("ogs_ipv6prefix_from_string() failed");
        return NULL;
    }

    if (ipv6prefix.len != OGS_IPV6_128_PREFIX_LEN) {
        ogs_error("Unsupported IPv6 prefix length [%d] in [%s]: "
                "expected /%d", ipv6prefix.len, ipv6prefix_string,
                OGS_IPV6_128_PREFIX_LEN);
        return NULL;
    }

    return ogs_hash_get(self.ipv6prefix_hash,
            &ipv6prefix, (ipv6prefix.len >> 3) + 1);
}

pcf_ue_am_t *pcf_ue_am_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&pcf_ue_am_pool, id);
}

pcf_ue_sm_t *pcf_ue_sm_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&pcf_ue_sm_pool, id);
}

pcf_sess_t *pcf_sess_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&pcf_sess_pool, id);
}

pcf_app_t *pcf_app_add(pcf_sess_t *sess)
{
    pcf_app_t *app = NULL;

    ogs_assert(sess);

    ogs_pool_alloc(&pcf_app_pool, &app);
    if (!app) {
        ogs_error("No PCF application session available");
        return NULL;
    }
    memset(app, 0, sizeof *app);

    app->app_session_id = ogs_msprintf("%d",
            (int)ogs_pool_index(&pcf_app_pool, app));
    ogs_assert(app->app_session_id);

    app->sess = sess;

    ogs_list_add(&sess->app_list, app);

    return app;
}

int pcf_app_remove(pcf_app_t *app)
{
    int i;

    ogs_assert(app);
    ogs_assert(app->sess);

    ogs_list_remove(&app->sess->app_list, app);

    for (i = 0; i < app->num_of_pcc_rule; i++) {
        OGS_PCC_RULE_FREE(&app->pcc_rule[i]);
    }

    if (app->notif_uri)
        ogs_free(app->notif_uri);
    if (app->naf.client)
        ogs_sbi_client_remove(app->naf.client);

    ogs_assert(app->app_session_id);
    ogs_free(app->app_session_id);

    ogs_pool_free(&pcf_app_pool, app);

    return OGS_OK;
}

void pcf_app_remove_all(pcf_sess_t *sess)
{
    pcf_app_t *app = NULL, *next_app = NULL;

    ogs_assert(sess);
    ogs_list_for_each_safe(&sess->app_list, next_app, app)
        pcf_app_remove(app);
}

pcf_app_t *pcf_app_find(uint32_t index)
{
    return ogs_pool_find(&pcf_app_pool, index);
}

pcf_app_t *pcf_app_find_by_app_session_id(char *app_session_id)
{
    ogs_assert(app_session_id);
    return pcf_app_find(atoll(app_session_id));
}

int pcf_instance_get_load(void)
{
    return (((ogs_pool_size(&pcf_ue_sm_pool) -
            ogs_pool_avail(&pcf_ue_sm_pool)) * 100) /
            ogs_pool_size(&pcf_ue_sm_pool));
}

static void session_data_from_smf(
        pcf_sess_t *sess, ogs_session_data_t *session_data)
{
    ogs_session_t *session = &session_data->session;
    OpenAPI_subscribed_default_qos_t *SubsDefQos =
        sess->subscribed_default_qos;

    memset(&session->qos, 0, sizeof(session->qos));
    memset(&session->ambr, 0, sizeof(session->ambr));

    if (SubsDefQos) {
        session->qos.index = SubsDefQos->_5qi;
        session->qos.arp.priority_level = SubsDefQos->priority_level;
        if (SubsDefQos->arp) {
            session->qos.arp.priority_level = SubsDefQos->arp->priority_level;
            session->qos.arp.pre_emption_capability =
                SubsDefQos->arp->preempt_cap ==
                    OpenAPI_preemption_capability_MAY_PREEMPT ?
                OGS_5GC_PRE_EMPTION_ENABLED : OGS_5GC_PRE_EMPTION_DISABLED;
            session->qos.arp.pre_emption_vulnerability =
                SubsDefQos->arp->preempt_vuln ==
                    OpenAPI_preemption_vulnerability_PREEMPTABLE ?
                OGS_5GC_PRE_EMPTION_ENABLED : OGS_5GC_PRE_EMPTION_DISABLED;
        }
    }

    if (sess->subscribed_sess_ambr) {
        session->ambr.uplink = ogs_sbi_bitrate_from_string(
                sess->subscribed_sess_ambr->uplink);
        session->ambr.downlink = ogs_sbi_bitrate_from_string(
                sess->subscribed_sess_ambr->downlink);
    }
}

int pcf_get_session_data(pcf_sess_t *sess,
                         ogs_session_data_t *session_data,
                         int flags)
{
    int rv = OGS_OK;
    ogs_app_policy_conf_t *policy_conf = NULL;
    pcf_ue_sm_t *pcf_ue_sm = NULL;
    const char *supi = NULL;
    const ogs_plmn_id_t *plmn_id = NULL;
    const ogs_s_nssai_t *s_nssai = NULL;
    const char *dnn = NULL;

    /* Validate input parameters */
    ogs_assert(sess);
    ogs_assert(session_data);

    pcf_ue_sm = pcf_ue_sm_find_by_id(sess->pcf_ue_sm_id);
    ogs_assert(pcf_ue_sm);

    supi = pcf_ue_sm->supi;
    plmn_id = sess->home.presence == true ? &sess->home.plmn_id : NULL;
    s_nssai = &sess->s_nssai;
    dnn = sess->dnn;
    ogs_assert(supi);
    ogs_assert(dnn);

    /* Initialize the session data structure */
    memset(session_data, 0, sizeof(*session_data));

    /* Attempt to locate a policy configuration */
    policy_conf = ogs_app_policy_conf_find(supi, plmn_id);
    if (policy_conf) {
        rv = ogs_app_config_session_data(
                supi, plmn_id, s_nssai, dnn, session_data);
        if (rv != OGS_OK) {
            if (!(flags & PCF_SESSION_DATA_FLAG_NO_ERROR_LOG))
                ogs_error("ogs_app_config_session_data() failed - "
                        "MCC[%d] MNC[%d] SST[%d] SD[0x%x] DNN[%s]",
                        ogs_plmn_id_mcc(plmn_id), ogs_plmn_id_mnc(plmn_id),
                        s_nssai->sst, s_nssai->sd.v, dnn);
        }
    } else {
        /* PCC rules from DB, default QoS and Session-AMBR from SMF */
        rv = ogs_dbi_session_data(supi, s_nssai, dnn, session_data);
        if (rv != OGS_OK) {
            if (!(flags & PCF_SESSION_DATA_FLAG_NO_ERROR_LOG))
                ogs_error("ogs_dbi_session_data() failed - "
                        "SUPI[%s] SST[%d] SD[0x%x] DNN[%s]",
                        supi, s_nssai->sst, s_nssai->sd.v, dnn);
        } else {
            session_data_from_smf(sess, session_data);
        }
    }

    return rv;
}
