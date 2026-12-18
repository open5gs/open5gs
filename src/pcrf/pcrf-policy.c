/*
 * Copyright (C) 2026 by Open5GS contributors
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

#include "pcrf-policy.h"

#define AC_SUBSCRIPTION_ID      443

static pcrf_policy_conf_t conf;

pcrf_policy_conf_t *pcrf_policy_conf(void)
{
    return &conf;
}

/*
 * Configuration
 */

/* scalar or sequence of scalars -> array of strings */
static int parse_str_list(ogs_yaml_iter_t *parent,
        const char **out, int *num, const char *what)
{
    ogs_yaml_iter_t iter;

    ogs_yaml_iter_recurse(parent, &iter);
    if (ogs_yaml_iter_type(&iter) == YAML_MAPPING_NODE) {
        ogs_error("policy_engine: `%s` must be a list", what);
        return OGS_ERROR;
    }
    do {
        const char *v = NULL;

        if (ogs_yaml_iter_type(&iter) == YAML_SEQUENCE_NODE) {
            if (!ogs_yaml_iter_next(&iter))
                break;
        }
        v = ogs_yaml_iter_value(&iter);
        if (v && strlen(v)) {
            if (*num >= PCRF_POLICY_MAX_ITEM) {
                ogs_error("policy_engine: too many `%s` entries (max %d)",
                        what, PCRF_POLICY_MAX_ITEM);
                return OGS_ERROR;
            }
            out[(*num)++] = v;
        }
    } while (ogs_yaml_iter_type(&iter) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

static int parse_element_mask(ogs_yaml_iter_t *parent, int *mask,
        const char *what)
{
    const char *list[PCRF_POLICY_MAX_ITEM];
    int i, num = 0;

    if (parse_str_list(parent, list, &num, what) != OGS_OK)
        return OGS_ERROR;

    *mask = 0;
    for (i = 0; i < num; i++) {
        if (!ogs_strcasecmp(list[i], "qci"))
            *mask |= PCRF_POLICY_QCI;
        else if (!ogs_strcasecmp(list[i], "arp"))
            *mask |= PCRF_POLICY_ARP;
        else if (!ogs_strcasecmp(list[i], "ambr"))
            *mask |= PCRF_POLICY_AMBR;
        else {
            ogs_error("policy_engine: `%s` accepts qci, arp, ambr (got `%s`)",
                    what, list[i]);
            return OGS_ERROR;
        }
    }
    return OGS_OK;
}

static int parse_pre_emption(const char *v, uint8_t *out)
{
    if (v && !ogs_strcasecmp(v, "enabled"))
        *out = OGS_5GC_PRE_EMPTION_ENABLED;
    else if (v && !ogs_strcasecmp(v, "disabled"))
        *out = OGS_5GC_PRE_EMPTION_DISABLED;
    else {
        ogs_error("policy_engine: pre-emption must be enabled|disabled");
        return OGS_ERROR;
    }
    return OGS_OK;
}

static int parse_qci(const char *v, uint8_t *out)
{
    int qci = v ? atoi(v) : 0;

    if (qci < 1 || qci > 254) {
        ogs_error("policy_engine: QCI must be 1..254 (got `%s`)", v ? v : "");
        return OGS_ERROR;
    }
    *out = qci;
    return OGS_OK;
}

/* keys qci / arp / ambr of a mapping into a pcrf_policy_qos_t */
static int parse_qos_key(ogs_yaml_iter_t *iter, const char *key,
        pcrf_policy_qos_t *qos, bool *handled)
{
    *handled = true;

    if (!strcmp(key, "qci")) {
        if (parse_qci(ogs_yaml_iter_value(iter), &qos->qci) != OGS_OK)
            return OGS_ERROR;
        qos->qci_present = true;
    } else if (!strcmp(key, "arp")) {
        ogs_yaml_iter_t arp_iter;

        qos->arp.priority_level = 8;
        qos->arp.pre_emption_capability = OGS_5GC_PRE_EMPTION_DISABLED;
        qos->arp.pre_emption_vulnerability = OGS_5GC_PRE_EMPTION_ENABLED;
        ogs_yaml_iter_recurse(iter, &arp_iter);
        while (ogs_yaml_iter_next(&arp_iter)) {
            const char *k = ogs_yaml_iter_key(&arp_iter);
            const char *v = ogs_yaml_iter_value(&arp_iter);
            ogs_assert(k);
            if (!strcmp(k, "priority_level")) {
                int p = v ? atoi(v) : 0;
                if (p < 1 || p > 15) {
                    ogs_error("policy_engine: ARP priority_level 1..15");
                    return OGS_ERROR;
                }
                qos->arp.priority_level = p;
                qos->arp_fields |= PCRF_POLICY_ARP_PRIORITY;
            } else if (!strcmp(k, "pre_emption_capability")) {
                if (parse_pre_emption(v,
                        &qos->arp.pre_emption_capability) != OGS_OK)
                    return OGS_ERROR;
                qos->arp_fields |= PCRF_POLICY_ARP_CAPABILITY;
            } else if (!strcmp(k, "pre_emption_vulnerability")) {
                if (parse_pre_emption(v,
                        &qos->arp.pre_emption_vulnerability) != OGS_OK)
                    return OGS_ERROR;
                qos->arp_fields |= PCRF_POLICY_ARP_VULNERABILITY;
            } else
                ogs_warn("policy_engine: unknown arp key `%s`", k);
        }
        qos->arp_present = qos->arp_fields != 0;
    } else if (!strcmp(key, "ambr")) {
        ogs_yaml_iter_t ambr_iter;

        ogs_yaml_iter_recurse(iter, &ambr_iter);
        while (ogs_yaml_iter_next(&ambr_iter)) {
            const char *k = ogs_yaml_iter_key(&ambr_iter);
            const char *v = ogs_yaml_iter_value(&ambr_iter);
            ogs_assert(k);
            if (!strcmp(k, "uplink") && v)
                qos->ambr.uplink = strtoull(v, NULL, 10);
            else if (!strcmp(k, "downlink") && v)
                qos->ambr.downlink = strtoull(v, NULL, 10);
            else
                ogs_warn("policy_engine: unknown ambr key `%s`", k);
        }
        qos->ambr_present = true;
    } else
        *handled = false;

    return OGS_OK;
}

static int parse_rule(ogs_yaml_iter_t *rule_iter, pcrf_policy_rule_t *rule)
{
    while (ogs_yaml_iter_next(rule_iter)) {
        const char *key = ogs_yaml_iter_key(rule_iter);
        bool handled = false;
        int rv = OGS_OK;

        ogs_assert(key);
        if (!strcmp(key, "name"))
            rule->name = ogs_yaml_iter_value(rule_iter);
        else if (!strcmp(key, "plmn"))
            rv = parse_str_list(rule_iter,
                    rule->plmn, &rule->num_of_plmn, key);
        else if (!strcmp(key, "imsi"))
            rv = parse_str_list(rule_iter,
                    rule->imsi, &rule->num_of_imsi, key);
        else if (!strcmp(key, "msisdn"))
            rv = parse_str_list(rule_iter,
                    rule->msisdn, &rule->num_of_msisdn, key);
        else if (!strcmp(key, "apn"))
            rv = parse_str_list(rule_iter,
                    rule->apn, &rule->num_of_apn, key);
        else if (!strcmp(key, "mirror"))
            rv = parse_element_mask(rule_iter, &rule->mirror, key);
        else if (!strcmp(key, "profile"))
            rv = parse_element_mask(rule_iter, &rule->profile, key);
        else {
            rv = parse_qos_key(rule_iter, key, &rule->override, &handled);
            if (rv == OGS_OK && !handled)
                ogs_warn("policy_engine: unknown rule key `%s`", key);
        }
        if (rv != OGS_OK)
            return rv;
    }
    return OGS_OK;
}

/* sequence of mappings, each handed to `fn` */
#define PARSE_MAPPING_LIST(__pARENT, __iTEM, __bODY) \
    do { \
        ogs_yaml_iter_t __array; \
        ogs_yaml_iter_recurse(__pARENT, &__array); \
        do { \
            ogs_yaml_iter_t __iTEM; \
            if (ogs_yaml_iter_type(&__array) == YAML_MAPPING_NODE) { \
                memcpy(&__iTEM, &__array, sizeof(ogs_yaml_iter_t)); \
            } else if (ogs_yaml_iter_type(&__array) == YAML_SEQUENCE_NODE) { \
                if (!ogs_yaml_iter_next(&__array)) \
                    break; \
                ogs_yaml_iter_recurse(&__array, &__iTEM); \
            } else \
                break; \
            __bODY \
        } while (ogs_yaml_iter_type(&__array) == YAML_SEQUENCE_NODE); \
    } while (0)

int pcrf_policy_parse_config(ogs_yaml_iter_t *parent)
{
    ogs_yaml_iter_t iter;
    int rv = OGS_OK, i;

    memset(&conf, 0, sizeof(conf));
    conf.enabled = true;

    /* template defaults */
    conf.template.qci_present = true;
    conf.template.qci = 9;
    conf.template.arp_present = true;
    conf.template.arp.priority_level = 8;
    conf.template.arp.pre_emption_capability = OGS_5GC_PRE_EMPTION_DISABLED;
    conf.template.arp.pre_emption_vulnerability = OGS_5GC_PRE_EMPTION_ENABLED;
    conf.template.ambr_present = true;
    conf.template.ambr.uplink = 1000000000ULL;
    conf.template.ambr.downlink = 1000000000ULL;

    ogs_yaml_iter_recurse(parent, &iter);
    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);
        ogs_assert(key);

        if (!strcmp(key, "enabled")) {
            conf.enabled = ogs_yaml_iter_bool(&iter);
        } else if (!strcmp(key, "trace")) {
            conf.trace = ogs_yaml_iter_bool(&iter);
        } else if (!strcmp(key, "no_profile")) {
            const char *v = ogs_yaml_iter_value(&iter);
            if (v && !strcmp(v, "policy"))
                conf.no_profile_policy = true;
            else if (v && !strcmp(v, "reject"))
                conf.no_profile_policy = false;
            else {
                ogs_error("policy_engine: no_profile must be reject|policy");
                return OGS_ERROR;
            }
        } else if (!strcmp(key, "plmn_source")) {
            const char *list[PCRF_POLICY_MAX_ITEM];
            int num = 0;
            if (parse_str_list(&iter, list, &num, key) != OGS_OK)
                return OGS_ERROR;
            for (i = 0; i < num; i++) {
                if (conf.num_of_plmn_source >= 2) break;
                if (!strcmp(list[i], "sgsn_mcc_mnc"))
                    conf.plmn_source[conf.num_of_plmn_source++] =
                        PCRF_POLICY_PLMN_SGSN_MCC_MNC;
                else if (!strcmp(list[i], "imsi"))
                    conf.plmn_source[conf.num_of_plmn_source++] =
                        PCRF_POLICY_PLMN_IMSI;
                else {
                    ogs_error("policy_engine: plmn_source accepts "
                            "sgsn_mcc_mnc, imsi");
                    return OGS_ERROR;
                }
            }
        } else if (!strcmp(key, "template")) {
            ogs_yaml_iter_t t_iter;
            ogs_yaml_iter_recurse(&iter, &t_iter);
            while (ogs_yaml_iter_next(&t_iter)) {
                const char *k = ogs_yaml_iter_key(&t_iter);
                bool handled = false;
                ogs_assert(k);
                if (parse_qos_key(&t_iter, k, &conf.template, &handled) !=
                        OGS_OK)
                    return OGS_ERROR;
                if (!handled)
                    ogs_warn("policy_engine: unknown template key `%s`", k);
            }
        } else if (!strcmp(key, "rules")) {
            PARSE_MAPPING_LIST(&iter, rule_iter, {
                if (conf.num_of_rule >= PCRF_POLICY_MAX_RULE) {
                    ogs_error("policy_engine: max %d rules",
                            PCRF_POLICY_MAX_RULE);
                    return OGS_ERROR;
                }
                rv = parse_rule(&rule_iter, &conf.rule[conf.num_of_rule]);
                if (rv != OGS_OK) return rv;
                conf.num_of_rule++;
            });
        } else
            ogs_warn("policy_engine: unknown key `%s`", key);
    }

    /*
     * No database: profiles come from the `policy` configuration only,
     * and a subscriber it does not cover has no profile.
     */
    if (conf.enabled && !ogs_app()->db_uri)
        ogs_warn("policy_engine: no db_uri, profiles are read from "
                "`policy` only");

    if (!conf.num_of_plmn_source) {
        conf.plmn_source[0] = PCRF_POLICY_PLMN_SGSN_MCC_MNC;
        conf.plmn_source[1] = PCRF_POLICY_PLMN_IMSI;
        conf.num_of_plmn_source = 2;
    }
    if (conf.enabled)
        ogs_info("policy_engine: no_profile[%s] rules[%d]",
                conf.no_profile_policy ? "policy" : "reject",
                conf.num_of_rule);

    return OGS_OK;
}

/*
 * CCR parsing
 */

static void copy_digits(char *dst, size_t dstlen,
        const uint8_t *src, size_t len)
{
    size_t i, j = 0;

    for (i = 0; i < len && j + 1 < dstlen; i++)
        if (src[i] >= '0' && src[i] <= '9')
            dst[j++] = src[i];
    dst[j] = 0;
}

/* a subscriber identity: 1..maxlen decimal digits and nothing else */
static bool copy_id(char *dst, size_t maxlen, const uint8_t *src, size_t len)
{
    size_t i;

    if (len < 1 || len > maxlen)
        return false;
    for (i = 0; i < len; i++) {
        if (src[i] < '0' || src[i] > '9')
            return false;
        dst[i] = src[i];
    }
    dst[len] = 0;

    return true;
}

static uint8_t epc_to_5gc_pre_emption(uint32_t epc)
{
    return epc == OGS_EPC_PRE_EMPTION_ENABLED ?
        OGS_5GC_PRE_EMPTION_ENABLED : OGS_5GC_PRE_EMPTION_DISABLED;
}

static bool child_u32(struct avp *parent, struct dict_object *model,
        uint32_t *out)
{
    struct avp *avp = NULL;
    struct avp_hdr *hdr = NULL;

    if (ogs_diam_msg_search_avp(parent, model, &avp) == 0 && avp &&
            fd_msg_avp_hdr(avp, &hdr) == 0 && hdr && hdr->avp_value) {
        *out = hdr->avp_value->u32;
        return true;
    }
    return false;
}

/*
 * Collects every Subscription-Id (IMSI and E.164), the serving PLMN and the
 * requested QoS. Values from an earlier CCR stay when a CCR-U omits them.
 *
 * An AVP that does not resolve against the dictionary has no value and
 * counts as absent. An IMSI or E.164 Subscription-Id-Data that is not
 * 1..15 decimal digits is an error (DIAMETER_INVALID_AVP_VALUE).
 */
int pcrf_policy_parse_ccr(struct msg *qry,
        char **imsi_bcd, char **msisdn_bcd, pcrf_policy_req_t *req)
{
    struct avp *avp = NULL, *avpch1 = NULL;
    struct avp_hdr *hdr = NULL;
    uint32_t v;
    int ret;

    ogs_assert(qry);
    ogs_assert(imsi_bcd);
    ogs_assert(msisdn_bcd);
    ogs_assert(req);

    ret = fd_msg_browse(qry, MSG_BRW_FIRST_CHILD, &avp, NULL);
    while (ret == 0 && avp) {
        if (fd_msg_avp_hdr(avp, &hdr) != 0)
            return OGS_ERROR;

        if (hdr->avp_code == AC_SUBSCRIPTION_ID &&
                !(hdr->avp_flags & AVP_FLAG_VENDOR) &&
                ogs_diam_avp_is_resolved(avp)) {
            struct avp_hdr *dhdr = NULL;
            uint32_t type = UINT32_MAX;
            char buf[OGS_MAX_IMSI_BCD_LEN + OGS_MAX_MSISDN_BCD_LEN + 1];
            char **id = NULL;
            size_t maxlen = 0;

            child_u32(avp, ogs_diam_subscription_id_type, &type);
            if (type == OGS_DIAM_SUBSCRIPTION_ID_TYPE_END_USER_IMSI) {
                id = imsi_bcd;
                maxlen = OGS_MAX_IMSI_BCD_LEN;
            } else if (type == OGS_DIAM_SUBSCRIPTION_ID_TYPE_END_USER_E164) {
                id = msisdn_bcd;
                maxlen = OGS_MAX_MSISDN_BCD_LEN;
            }

            avpch1 = NULL;
            if (id && ogs_diam_msg_search_avp(avp,
                        ogs_diam_subscription_id_data, &avpch1) == 0 &&
                    avpch1 && fd_msg_avp_hdr(avpch1, &dhdr) == 0 &&
                    dhdr && dhdr->avp_value) {
                if (!copy_id(buf, maxlen, dhdr->avp_value->os.data,
                            dhdr->avp_value->os.len)) {
                    ogs_error("policy_engine: Subscription-Id-Data of "
                            "type %u is not 1..%d digits",
                            type, (int)maxlen);
                    return OGS_ERROR;
                }
                if (*id) ogs_free(*id);
                *id = ogs_strdup(buf);
                ogs_assert(*id);
            }
        }
        ret = fd_msg_browse(avp, MSG_BRW_NEXT, &avp, NULL);
    }

    /* 3GPP-SGSN-MCC-MNC */
    avp = NULL;
    if (ogs_diam_msg_search_avp(qry,
                ogs_diam_gx_3gpp_sgsn_mcc_mnc, &avp) == 0 &&
            avp && fd_msg_avp_hdr(avp, &hdr) == 0 && hdr && hdr->avp_value)
        copy_digits(req->plmn, sizeof(req->plmn),
                hdr->avp_value->os.data, hdr->avp_value->os.len);

    /* Default-EPS-Bearer-QoS */
    avp = NULL;
    if (ogs_diam_msg_search_avp(qry,
                ogs_diam_gx_default_eps_bearer_qos, &avp) == 0 && avp) {
        if (child_u32(avp, ogs_diam_gx_qos_class_identifier, &v) &&
                v >= 1 && v <= 254) {
            req->qos.qci_present = true;
            req->qos.qci = v;
        }
        avpch1 = NULL;
        if (ogs_diam_msg_search_avp(avp,
                    ogs_diam_gx_allocation_retention_priority,
                    &avpch1) == 0 && avpch1) {
            /* a new ARP replaces the stored one; missing fields (and a
             * Priority-Level outside 1..15) stay unset so that they keep
             * the base (profile/template) value */
            req->qos.arp_fields = 0;
            if (child_u32(avpch1, ogs_diam_gx_priority_level, &v) &&
                    v >= 1 && v <= 15) {
                req->qos.arp.priority_level = v;
                req->qos.arp_fields |= PCRF_POLICY_ARP_PRIORITY;
            }
            if (child_u32(avpch1, ogs_diam_gx_pre_emption_capability, &v)) {
                req->qos.arp.pre_emption_capability =
                    epc_to_5gc_pre_emption(v);
                req->qos.arp_fields |= PCRF_POLICY_ARP_CAPABILITY;
            }
            if (child_u32(avpch1, ogs_diam_gx_pre_emption_vulnerability, &v)) {
                req->qos.arp.pre_emption_vulnerability =
                    epc_to_5gc_pre_emption(v);
                req->qos.arp_fields |= PCRF_POLICY_ARP_VULNERABILITY;
            }
            req->qos.arp_present = req->qos.arp_fields != 0;
        }
    }

    /* QoS-Information / APN-AMBR */
    avp = NULL;
    if (ogs_diam_msg_search_avp(qry,
                ogs_diam_gx_qos_information, &avp) == 0 && avp) {
        if (child_u32(avp, ogs_diam_gx_apn_aggregate_max_bitrate_ul, &v)) {
            req->qos.ambr_present = true;
            req->qos.ambr.uplink = v;
        }
        if (child_u32(avp, ogs_diam_gx_apn_aggregate_max_bitrate_dl, &v)) {
            req->qos.ambr_present = true;
            req->qos.ambr.downlink = v;
        }
    }

    return OGS_OK;
}

/*
 * Decision
 */

static bool match_list(const char * const *list, int num,
        const char *value, bool prefix)
{
    int i;

    if (!num) return true;          /* criterion absent: any */
    if (!value) return false;

    for (i = 0; i < num; i++) {
        if (!strcmp(list[i], "*"))
            return true;
        if (prefix) {
            if (!strncmp(value, list[i], strlen(list[i])))
                return true;
        } else if (!ogs_strcasecmp(value, list[i]))
            return true;
    }
    return false;
}

typedef struct policy_ctx_s {
    const char *imsi;
    const char *msisdn;
    const char *apn;
    const char *plmn;       /* serving PLMN, exact match */
    const char *plmn_imsi;  /* IMSI used as PLMN source, prefix match */
} policy_ctx_t;

static bool match_plmn(const pcrf_policy_rule_t *rule, const policy_ctx_t *ctx)
{
    if (!rule->num_of_plmn) return true;
    if (ctx->plmn)
        return match_list(rule->plmn, rule->num_of_plmn, ctx->plmn, false);
    if (ctx->plmn_imsi)
        return match_list(rule->plmn, rule->num_of_plmn, ctx->plmn_imsi, true);
    return match_list(rule->plmn, rule->num_of_plmn, NULL, false);
}

static const pcrf_policy_rule_t *find_rule(const policy_ctx_t *ctx)
{
    int i;

    for (i = 0; i < conf.num_of_rule; i++) {
        const pcrf_policy_rule_t *rule = &conf.rule[i];
        if (match_plmn(rule, ctx) &&
            match_list(rule->imsi, rule->num_of_imsi, ctx->imsi, true) &&
            match_list(rule->msisdn, rule->num_of_msisdn,
                ctx->msisdn, true) &&
            match_list(rule->apn, rule->num_of_apn, ctx->apn, false))
            return rule;
    }
    return NULL;
}

/*
 * Returns true when a profile was fetched, from the `policy` configuration
 * or from the subscriber database, as the PCRF does without the engine.
 * A profile is a session entry for the requested APN; a subscriber
 * document without it is no profile.
 *
 * *db_error is set when the database could not be read (the query failed
 * or the document is unreadable): whether the subscriber has a profile is
 * unknown then, so the template must not be used.
 *
 * Without a database (no db_uri) only the `policy` configuration is
 * consulted; that is "no profile", not an error.
 */
static bool fetch_profile(const policy_ctx_t *ctx,
        ogs_session_data_t *session_data, const char **from, bool *db_error)
{
    ogs_app_policy_conf_t *policy_conf = NULL;
    bool from_config;
    char *supi = NULL;
    int rv;

    supi = ogs_msprintf("%s-%s", OGS_ID_SUPI_TYPE_IMSI, ctx->imsi);
    ogs_assert(supi);
    policy_conf = ogs_app_policy_conf_find(supi, NULL);
    ogs_free(supi);

    /* the same choice as in pcrf_db_qos_data() */
    from_config = policy_conf && ogs_list_first(&policy_conf->slice_list);
    if (!from_config && !ogs_app()->db_uri)
        return false;

    rv = pcrf_db_qos_data((char *)ctx->imsi, (char *)ctx->apn, session_data);
    if (rv == OGS_OK) {
        *from = from_config ? "config" : "subscribers";
        return true;
    }
    OGS_SESSION_DATA_FREE(session_data);
    memset(session_data, 0, sizeof(*session_data));

    if (!from_config && rv != OGS_NOTFOUND)
        *db_error = true;

    return false;
}

/* apply only the ARP fields flagged in `fields` */
static void set_arp(ogs_qos_t *qos, const pcrf_policy_arp_t *arp, int fields)
{
    if (fields & PCRF_POLICY_ARP_PRIORITY)
        qos->arp.priority_level = arp->priority_level;
    if (fields & PCRF_POLICY_ARP_CAPABILITY)
        qos->arp.pre_emption_capability = arp->pre_emption_capability;
    if (fields & PCRF_POLICY_ARP_VULNERABILITY)
        qos->arp.pre_emption_vulnerability = arp->pre_emption_vulnerability;
}

static void set_ambr(ogs_bitrate_t *dst, const ogs_bitrate_t *src)
{
    if (src->uplink) dst->uplink = src->uplink;
    if (src->downlink) dst->downlink = src->downlink;
}

int pcrf_policy_session_data(const char *imsi_bcd, const char *msisdn_bcd,
        const char *apn, const pcrf_policy_req_t *req,
        ogs_session_data_t *session_data)
{
    policy_ctx_t ctx;
    const pcrf_policy_rule_t *rule = NULL;
    ogs_session_t *s = NULL;
    ogs_qos_t profile_qos;
    ogs_bitrate_t profile_ambr;
    const char *from = NULL;
    bool profile, db_error = false;
    int i;

    ogs_assert(imsi_bcd);
    ogs_assert(apn);
    ogs_assert(req);
    ogs_assert(session_data);

    memset(&ctx, 0, sizeof(ctx));
    ctx.imsi = imsi_bcd;
    ctx.msisdn = msisdn_bcd;
    ctx.apn = apn;
    for (i = 0; i < conf.num_of_plmn_source && !ctx.plmn && !ctx.plmn_imsi;
            i++) {
        if (conf.plmn_source[i] == PCRF_POLICY_PLMN_SGSN_MCC_MNC &&
                req->plmn[0])
            ctx.plmn = req->plmn;
        else if (conf.plmn_source[i] == PCRF_POLICY_PLMN_IMSI)
            ctx.plmn_imsi = imsi_bcd;
    }

    memset(session_data, 0, sizeof(*session_data));
    profile = fetch_profile(&ctx, session_data, &from, &db_error);
    if (db_error) {
        /* as the stock PCRF: no answer from the DB, no session */
        ogs_error("policy_engine: database error, rejecting IMSI[%s] "
                "MSISDN[%s] APN[%s]", imsi_bcd,
                msisdn_bcd ? msisdn_bcd : "-", apn);
        return OGS_ERROR;
    }
    if (!profile) {
        if (!conf.no_profile_policy) {
            ogs_error("policy_engine: no profile for IMSI[%s] MSISDN[%s] "
                    "APN[%s]", imsi_bcd, msisdn_bcd ? msisdn_bcd : "-", apn);
            return OGS_ERROR;
        }
        s = &session_data->session;
        s->name = ogs_strdup(apn);
        ogs_assert(s->name);
        s->qos.index = conf.template.qci;
        set_arp(&s->qos, &conf.template.arp, PCRF_POLICY_ARP_ALL);
        s->ambr = conf.template.ambr;
        from = "template";
    }
    s = &session_data->session;
    memcpy(&profile_qos, &s->qos, sizeof(profile_qos));
    memcpy(&profile_ambr, &s->ambr, sizeof(profile_ambr));

    rule = find_rule(&ctx);
    if (rule) {
        /* 1. mirror what the PCEF asked for */
        if ((rule->mirror & PCRF_POLICY_QCI) && req->qos.qci_present)
            s->qos.index = req->qos.qci;
        if ((rule->mirror & PCRF_POLICY_ARP) && req->qos.arp_present)
            set_arp(&s->qos, &req->qos.arp, req->qos.arp_fields);
        if ((rule->mirror & PCRF_POLICY_AMBR) && req->qos.ambr_present)
            set_ambr(&s->ambr, &req->qos.ambr);

        /* 2. fixed override */
        if (rule->override.qci_present)
            s->qos.index = rule->override.qci;
        if (rule->override.arp_present)
            set_arp(&s->qos, &rule->override.arp,
                    rule->override.arp_fields);
        if (rule->override.ambr_present)
            set_ambr(&s->ambr, &rule->override.ambr);

        /* 3. a fetched profile takes precedence */
        if (profile) {
            if (rule->profile & PCRF_POLICY_QCI)
                s->qos.index = profile_qos.index;
            if (rule->profile & PCRF_POLICY_ARP)
                s->qos.arp = profile_qos.arp;
            if (rule->profile & PCRF_POLICY_AMBR)
                s->ambr = profile_ambr;
        }
    }

    if (conf.trace)
        ogs_info("policy_engine: IMSI[%s] MSISDN[%s] APN[%s] PLMN[%s%s] "
                "requested[%d] base[%s] rule[%s] -> QCI[%d] ARP[%d]",
                imsi_bcd, msisdn_bcd ? msisdn_bcd : "-", apn,
                ctx.plmn ? ctx.plmn : (ctx.plmn_imsi ? "imsi:" : "-"),
                ctx.plmn ? "" : (ctx.plmn_imsi ? ctx.plmn_imsi : ""),
                req->qos.qci_present ? req->qos.qci : -1, from,
                rule ? (rule->name ? rule->name : "unnamed") : "none",
                s->qos.index, s->qos.arp.priority_level);
    else
        ogs_debug("policy_engine: IMSI[%s] base[%s] rule[%s] -> QCI[%d]",
                imsi_bcd, from,
                rule ? (rule->name ? rule->name : "unnamed") : "none",
                s->qos.index);

    return OGS_OK;
}
