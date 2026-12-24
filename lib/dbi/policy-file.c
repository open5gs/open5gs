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

#include "yaml-document-private.h"

/*
 * A policy is converted to a document, and its sessions are read by the code
 * that reads the sessions of a subscriber. The result is stored in
 * ogs_local_conf(), where the PCF and PCRF look for the policy of a UE. How
 * they find the slice and session of a policy is in lib/app/ogs-config.c. It
 * is not the same as for a subscriber.
 */

static const ogs_dbi_field_t session_fields[] = {
    { .key = OGS_NAME_STRING, .type = OGS_DBI_FIELD_STRING, .required = true },
    { .key = OGS_TYPE_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = OGS_PDU_SESSION_TYPE_IPV4V6, .required = true },
    { .key = OGS_AMBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields, .required = true },
    { .key = OGS_QOS_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_session_qos_fields, .required = true },
    { .key = OGS_PCC_RULE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_pcc_rule_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_PCC_RULE },
    { .key = NULL },
};

static const ogs_dbi_field_t slice_fields[] = {
    { .key = OGS_SST_STRING, .type = OGS_DBI_FIELD_INT32, .max = UINT8_MAX,
        .required = true },
    { .key = OGS_SD_STRING, .type = OGS_DBI_FIELD_HEX, .max = 6 },
    { .key = OGS_DEFAULT_INDICATOR_STRING, .type = OGS_DBI_FIELD_BOOL },
    { .key = OGS_SESSION_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t plmn_id_fields[] = {
    { .key = "mcc", .type = OGS_DBI_FIELD_BCD, .min = 3, .max = 3,
        .required = true },
    { .key = "mnc", .type = OGS_DBI_FIELD_BCD, .min = 2, .max = 3,
        .required = true },
    { .key = NULL },
};

/* policy_add() reads supi_range. It also checks that there is a supi_range or
 * a plmn_id. */
static const ogs_dbi_field_t policy_fields[] = {
    { .key = "supi_range", .type = OGS_DBI_FIELD_CUSTOM },
    { .key = "plmn_id", .type = OGS_DBI_FIELD_OBJECT,
        .child = plmn_id_fields },
    { .key = OGS_SLICE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = slice_fields, .max_num_of_item = OGS_MAX_NUM_OF_SLICE,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t pcrf_policy_fields[] = {
    { .key = "supi_range", .type = OGS_DBI_FIELD_CUSTOM, .required = true },
    { .key = OGS_SESSION_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static void session_log(const ogs_session_data_t *session_data)
{
    int i, j;

    ogs_assert(session_data);

    ogs_info("NAME[%s]", session_data->session.name);
    ogs_info("QCI[%d]", session_data->session.qos.index);
    ogs_info("ARP[%d:%d:%d]",
            session_data->session.qos.arp.priority_level,
            session_data->session.qos.arp.pre_emption_capability,
            session_data->session.qos.arp.pre_emption_vulnerability);
    ogs_info("AMBR[Downlink:%lld:Uplink:%lld]",
            (long long)session_data->session.ambr.downlink,
            (long long)session_data->session.ambr.uplink);

    for (i = 0; i < session_data->num_of_pcc_rule; i++) {
        const ogs_pcc_rule_t *pcc_rule = &session_data->pcc_rule[i];

        ogs_info("PCC_RULE[%d]", i+1);
        ogs_info("  ID[%s]", pcc_rule->id);
        ogs_info("  NAME[%s]", pcc_rule->name);
        ogs_info("  QCI[%d]", pcc_rule->qos.index);
        ogs_info("  ARP[%d:%d:%d]",
                pcc_rule->qos.arp.priority_level,
                pcc_rule->qos.arp.pre_emption_capability,
                pcc_rule->qos.arp.pre_emption_vulnerability);
        ogs_info("  MBR[Downlink:%lld:Uplink:%lld]",
                (long long)pcc_rule->qos.mbr.downlink,
                (long long)pcc_rule->qos.mbr.uplink);
        ogs_info("  GBR[Downlink:%lld:Uplink:%lld]",
                (long long)pcc_rule->qos.gbr.downlink,
                (long long)pcc_rule->qos.gbr.uplink);
        ogs_info("  NUM_OF_FLOW [%d]", pcc_rule->num_of_flow);

        for (j = 0; j < pcc_rule->num_of_flow; j++) {
            ogs_info("    DIRECTION[%d]", pcc_rule->flow[j].direction);
            ogs_info("    DESCRIPTION[%s]", pcc_rule->flow[j].description);
        }
    }
}

/* Add the sessions in the list that parent points to */
static int sessions_add(
        ogs_app_slice_conf_t *slice_conf, const bson_iter_t *parent)
{
    int rv;
    bson_iter_t list, session, name_iter;

    ogs_assert(slice_conf);
    ogs_assert(parent);

    /* The table of fields has checked the types and required keys */
    ogs_assert(bson_iter_recurse(parent, &list));
    while (bson_iter_next(&list)) {
        const char *name = NULL;
        ogs_app_session_conf_t *session_conf = NULL;

        ogs_assert(bson_iter_recurse(&list, &session));
        ogs_assert(bson_iter_find_descendant(
                    &session, OGS_NAME_STRING, &name_iter));
        name = bson_iter_utf8(&name_iter, NULL);

        session_conf = ogs_app_session_conf_add(slice_conf, name);
        if (!session_conf) {
            ogs_error("ogs_app_session_conf_add() failed [DNN:%s]", name);
            return OGS_ERROR;
        }

        rv = ogs_dbi_parse_session_data(
                &list, "policy", name, true, &session_conf->data);
        if (rv != OGS_OK) {
            ogs_error("ogs_dbi_parse_session_data() failed [DNN:%s]",
                    name);
            return rv;
        }

        session_log(&session_conf->data);
    }

    return OGS_OK;
}

/* Add the slice that parent points to */
static int slice_add(
        ogs_app_policy_conf_t *policy_conf, const bson_iter_t *parent)
{
    int rv;
    bson_iter_t iter, session_iter;
    ogs_s_nssai_t s_nssai;
    bool default_indicator = false;
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(policy_conf);
    ogs_assert(parent);

    memset(&s_nssai, 0, sizeof(s_nssai));
    s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    ogs_assert(bson_iter_recurse(parent, &iter));
    while (bson_iter_next(&iter)) {
        const char *key = bson_iter_key(&iter);

        if (!strcmp(key, OGS_SST_STRING))
            s_nssai.sst = bson_iter_int32(&iter);
        else if (!strcmp(key, OGS_SD_STRING))
            s_nssai.sd.v =
                ogs_s_nssai_sd_from_string(bson_iter_utf8(&iter, NULL)).v;
        else if (!strcmp(key, OGS_DEFAULT_INDICATOR_STRING))
            default_indicator = bson_iter_bool(&iter);
    }

    slice_conf = ogs_app_slice_conf_add(policy_conf, &s_nssai);
    if (!slice_conf) {
        ogs_error("ogs_app_slice_conf_add() failed [SST:%d,SD:0x%x]",
                s_nssai.sst, s_nssai.sd.v);
        return OGS_ERROR;
    }
    slice_conf->data.default_indicator = default_indicator;

    ogs_assert(bson_iter_recurse(parent, &iter));
    ogs_assert(bson_iter_find_descendant(
                &iter, OGS_SESSION_STRING, &session_iter));
    rv = sessions_add(slice_conf, &session_iter);
    if (rv != OGS_OK)
        ogs_error("sessions_add() failed [SST:%d,SD:0x%x]",
                s_nssai.sst, s_nssai.sd.v);

    return rv;
}

static int slices_add(
        ogs_app_policy_conf_t *policy_conf, const bson_t *document)
{
    int rv;
    bson_iter_t iter, list;

    ogs_assert(policy_conf);
    ogs_assert(document);

    ogs_assert(bson_iter_init_find(&iter, document, OGS_SLICE_STRING));
    ogs_assert(bson_iter_recurse(&iter, &list));
    while (bson_iter_next(&list)) {
        rv = slice_add(policy_conf, &list);
        if (rv != OGS_OK) {
            ogs_error("slice_add() failed");
            return rv;
        }
    }

    return OGS_OK;
}

/* pcrf.policy has its sessions directly under the policy. EPC has no S-NSSAI,
 * so put them in a default slice. */
static int pcrf_sessions_add(
        ogs_app_policy_conf_t *policy_conf, const bson_t *document)
{
    int rv;
    bson_iter_t iter;
    ogs_s_nssai_t s_nssai;
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(policy_conf);
    ogs_assert(document);

    s_nssai.sst = 1;
    s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    slice_conf = ogs_app_slice_conf_add(policy_conf, &s_nssai);
    if (!slice_conf) {
        ogs_error("ogs_app_slice_conf_add() failed");
        return OGS_ERROR;
    }
    slice_conf->data.default_indicator = true;

    ogs_assert(bson_iter_init_find(&iter, document, OGS_SESSION_STRING));
    rv = sessions_add(slice_conf, &iter);
    if (rv != OGS_OK)
        ogs_error("sessions_add() failed");

    return rv;
}

/* Leave supi_range->num as 0 if there is no supi_range */
static int supi_range_read(
        const ogs_yaml_iter_t *policy, ogs_supi_range_t *supi_range)
{
    int rv;
    ogs_yaml_iter_t iter;

    ogs_assert(policy);
    ogs_assert(supi_range);

    memset(supi_range, 0, sizeof(*supi_range));

    memcpy(&iter, policy, sizeof(iter));
    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);

        if (!key) {
            ogs_error("Invalid key in policy");
            return OGS_ERROR;
        }
        if (strcmp(key, "supi_range"))
            continue;

        rv = ogs_app_parse_supi_range_conf(&iter, supi_range);
        if (rv != OGS_OK) {
            ogs_error("ogs_app_parse_supi_range_conf() failed");
            return rv;
        }
        /* An empty list would make the policy apply to every SUPI */
        if (!supi_range->num) {
            ogs_error("At least 1 range is required in `supi_range`");
            return OGS_ERROR;
        }

        /* The caller rejects a second supi_range */
        break;
    }

    return OGS_OK;
}

/* Return false if there is no plmn_id */
static bool plmn_id_read(const bson_t *document, ogs_plmn_id_t *plmn_id)
{
    bson_iter_t iter, mcc, mnc;
    const char *mnc_string = NULL;

    ogs_assert(document);
    ogs_assert(plmn_id);

    if (!bson_iter_init_find(&iter, document, "plmn_id"))
        return false;

    ogs_assert(bson_iter_init(&iter, document));
    ogs_assert(bson_iter_find_descendant(&iter, "plmn_id.mcc", &mcc));
    ogs_assert(bson_iter_init(&iter, document));
    ogs_assert(bson_iter_find_descendant(&iter, "plmn_id.mnc", &mnc));

    mnc_string = bson_iter_utf8(&mnc, NULL);
    ogs_plmn_id_build(plmn_id, atoi(bson_iter_utf8(&mcc, NULL)),
            atoi(mnc_string), strlen(mnc_string));

    return true;
}

static int policy_add(ogs_yaml_iter_t *iter, bool pcrf_format)
{
    int rv;
    bson_t *document = NULL;
    ogs_supi_range_t supi_range;
    ogs_plmn_id_t plmn_id;
    bool plmn_id_presence;
    ogs_app_policy_conf_t *policy_conf = NULL;

    ogs_assert(iter);

    rv = supi_range_read(iter, &supi_range);
    if (rv != OGS_OK) {
        ogs_error("supi_range_read() failed");
        return rv;
    }

    document = bson_new();

    rv = ogs_dbi_append_yaml_mapping(document,
            pcrf_format ? pcrf_policy_fields : policy_fields, iter);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_append_yaml_mapping() failed");
        goto out;
    }

    plmn_id_presence = plmn_id_read(document, &plmn_id);
    if (!supi_range.num && !plmn_id_presence) {
        ogs_error("No supi_range or plmn_id in policy");
        rv = OGS_ERROR;
        goto out;
    }

    /* On failure, ogs_app_config_final() removes the policy */
    policy_conf = ogs_app_policy_conf_add(
            supi_range.num ? &supi_range : NULL,
            plmn_id_presence ? &plmn_id : NULL);
    if (!policy_conf) {
        ogs_error("ogs_app_policy_conf_add() failed");
        rv = OGS_ERROR;
        goto out;
    }

    if (pcrf_format)
        rv = pcrf_sessions_add(policy_conf, document);
    else
        rv = slices_add(policy_conf, document);
    if (rv != OGS_OK)
        ogs_error("Cannot add the sessions of the policy");

out:
    bson_destroy(document);

    return rv;
}

static int policies_add(ogs_yaml_iter_t *parent, bool pcrf_format)
{
    int rv;
    int index = 0;
    ogs_yaml_iter_t list, iter;

    ogs_assert(parent);

    /* pcf.yaml or pcrf.yaml has the key twice. ogs_dbi_parse_policy_file()
     * has checked that policy_file is not used in addition. */
    if (ogs_local_conf()->policy_presence) {
        ogs_error("Duplicate key `policy`");
        return OGS_ERROR;
    }
    ogs_local_conf()->policy_presence = true;

    ogs_yaml_iter_recurse(parent, &list);
    rv = ogs_yaml_iter_require_type(
            &list, OGS_POLICY_STRING, YAML_SEQUENCE_NODE);
    if (rv != OGS_OK) {
        ogs_error("Expected a list for `policy`");
        return rv;
    }

    while (ogs_yaml_iter_next(&list)) {
        ogs_yaml_iter_recurse(&list, &iter);
        rv = ogs_yaml_iter_require_type(
                &iter, OGS_POLICY_STRING, YAML_MAPPING_NODE);
        if (rv != OGS_OK) {
            ogs_error("Expected a mapping for `policy[%d]`", index);
            return rv;
        }

        rv = policy_add(&iter, pcrf_format);
        if (rv != OGS_OK) {
            ogs_error("Invalid `policy[%d]`", index);
            return rv;
        }

        index++;
    }

    rv = ogs_app_check_policy_conf();
    if (rv != OGS_OK)
        ogs_error("ogs_app_check_policy_conf() failed");

    return rv;
}

int ogs_dbi_parse_policy_conf(ogs_yaml_iter_t *parent)
{
    return policies_add(parent, false);
}

int ogs_dbi_parse_pcrf_policy_conf(ogs_yaml_iter_t *parent)
{
    return policies_add(parent, true);
}

int ogs_dbi_parse_policy_file(void)
{
    int rv;
    ogs_yaml_iter_t root_iter;

    if (!ogs_app()->policy_document)
        return OGS_OK;

    if (ogs_local_conf()->policy_presence) {
        ogs_error("Policies are configured in both '%s' and '%s'",
                ogs_app()->file, ogs_app()->policy_file);
        return OGS_ERROR;
    }

    /* ogs_app_initialize() has checked the top-level keys */
    ogs_yaml_iter_init(&root_iter, ogs_app()->policy_document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level key in '%s'", ogs_app()->policy_file);
            return OGS_ERROR;
        }
        if (!strcmp(root_key, OGS_POLICY_STRING)) {
            rv = ogs_dbi_parse_policy_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("Cannot parse policy in '%s'",
                        ogs_app()->policy_file);
                return rv;
            }
        } else if (!strcmp(root_key, "qos_profiles")) {
            if (ogs_local_conf()->num_of_qos_profile) {
                ogs_error("qos_profiles are configured in both '%s' and '%s'",
                        ogs_app()->file, ogs_app()->policy_file);
                return OGS_ERROR;
            }

            rv = ogs_app_parse_qos_profiles_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("Cannot parse qos_profiles in '%s'",
                        ogs_app()->policy_file);
                return rv;
            }
        }
    }

    return OGS_OK;
}
