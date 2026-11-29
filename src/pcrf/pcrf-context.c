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

#include "ogs-dbi.h"
#include "pcrf-context.h"
#include "pcrf-fd-path.h"

static pcrf_context_t self;
static ogs_diam_config_t g_diam_conf;

int __pcrf_log_domain;

static int context_initialized = 0;

pcrf_context_t *pcrf_self(void)
{
    return &self;
}

void pcrf_context_init(void)
{
    ogs_assert(context_initialized == 0);

    /* Initial FreeDiameter Config */
    memset(&g_diam_conf, 0, sizeof(ogs_diam_config_t));

    /* Initialize PCRF context */
    memset(&self, 0, sizeof(pcrf_context_t));
    self.diam_config = &g_diam_conf;

    ogs_log_install_domain(&__ogs_diam_domain, "diam", ogs_core()->log.level);
    ogs_log_install_domain(&__ogs_dbi_domain, "dbi", ogs_core()->log.level);
    ogs_log_install_domain(&__pcrf_log_domain, "pcrf", ogs_core()->log.level);

    ogs_thread_mutex_init(&self.db_lock);

    ogs_thread_mutex_init(&self.hash_lock);
    self.ip_hash = ogs_hash_make();
    ogs_assert(self.ip_hash);

    context_initialized = 1;
}

void pcrf_context_final(void)
{
    ogs_hash_index_t *hi = NULL;

    ogs_assert(context_initialized == 1);
    ogs_assert(self.ip_hash);

    /* Values are ours; ogs_hash_destroy() releases the keys. */
    for (hi = ogs_hash_first(self.ip_hash); hi; hi = ogs_hash_next(hi))
        ogs_free(ogs_hash_this_val(hi));
    ogs_hash_destroy(self.ip_hash);
    ogs_thread_mutex_destroy(&self.hash_lock);

    ogs_thread_mutex_destroy(&self.db_lock);

    context_initialized = 0;
}

static int pcrf_context_prepare(void)
{
    self.diam_config->cnf_port = DIAMETER_PORT;
    self.diam_config->cnf_port_tls = DIAMETER_SECURE_PORT;
    self.diam_config->stats.priv_stats_size = sizeof(pcrf_diam_stats_t);

    return OGS_OK;
}

static int pcrf_context_validation(void)
{
    if (self.diam_conf_path == NULL &&
        (self.diam_config->cnf_diamid == NULL ||
        self.diam_config->cnf_diamrlm == NULL ||
        self.diam_config->cnf_addr == NULL)) {
        ogs_error("No pcrf.freeDiameter in '%s'",
                ogs_app()->file);
        return OGS_ERROR;
    }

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

static int parse_policy_conf(ogs_yaml_iter_t *parent)
{
    int rv;
    ogs_yaml_iter_t policy_array, policy_iter;

    ogs_assert(parent);

    rv = policy_conf_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_recurse(parent, &policy_array);
    do {
        ogs_app_policy_conf_t *policy_conf = NULL;
        ogs_app_slice_conf_t *slice_conf = NULL;
        ogs_supi_range_t supi_range;
        ogs_s_nssai_t s_nssai;

        memset(&supi_range, 0, sizeof(ogs_supi_range_t));

        OGS_YAML_ARRAY_NEXT(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in pcrf.policy");
                return OGS_ERROR;
            }
            if (!strcmp(policy_key, "supi_range")) {
                rv = ogs_app_parse_supi_range_conf(&policy_iter, &supi_range);
                if (rv != OGS_OK) {
                    ogs_error("ogs_app_parse_supi_range_conf() failed");
                    return rv;
                }
            }
        }

        if (supi_range.num) {
            policy_conf = ogs_app_policy_conf_add(
                    supi_range.num ? &supi_range : NULL, NULL);
            if (!policy_conf) {
                ogs_error("ogs_app_policy_conf_add() failed "
                        "[supi_range.num:%d]", supi_range.num);
                return OGS_ERROR;
            }

            s_nssai.sst = 1;
            s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

            slice_conf = ogs_app_slice_conf_add(policy_conf, &s_nssai);
            if (!slice_conf) {
                ogs_error("ogs_app_slice_conf_add() failed");
                return OGS_ERROR;
            }
            slice_conf->data.default_indicator = true;
        } else {
            ogs_error("No SUPI Range");
            return OGS_ERROR;
        }

        OGS_YAML_ARRAY_RECURSE(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in pcrf.policy");
                return OGS_ERROR;
            }
            if (!strcmp(policy_key, OGS_SESSION_STRING)) {
                rv = ogs_app_parse_session_conf(&policy_iter, slice_conf);
                if (rv != OGS_OK) {
                    ogs_error("parse_session_conf() failed");
                    return rv;
                }
            }
        }

    } while (ogs_yaml_iter_type(&policy_array) == YAML_SEQUENCE_NODE);

    rv = policy_conf_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

int pcrf_context_parse_config(void)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;

    document = ogs_app()->document;
    ogs_assert(document);

    rv = pcrf_context_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if (!strcmp(root_key, "pcrf")) {
            ogs_yaml_iter_t pcrf_iter;
            ogs_yaml_iter_recurse(&root_iter, &pcrf_iter);
            while (ogs_yaml_iter_next(&pcrf_iter)) {
                const char *pcrf_key = ogs_yaml_iter_key(&pcrf_iter);
                if (!pcrf_key) {
                    ogs_error("Invalid key in pcrf");
                    return OGS_ERROR;
                }
                if (!strcmp(pcrf_key, "freeDiameter")) {
                    ogs_yaml_iter_t fd_iter;
                    ogs_yaml_iter_recurse(&pcrf_iter, &fd_iter);
                    if (ogs_yaml_iter_type(&fd_iter) == YAML_SCALAR_NODE) {
                        self.diam_conf_path = ogs_yaml_iter_value(&fd_iter);
                    } else {
                        if (ogs_yaml_iter_require_type(&fd_iter,
                                    pcrf_key, YAML_MAPPING_NODE) != OGS_OK) {
                            ogs_error("Cannot read pcrf.freeDiameter");
                            return OGS_ERROR;
                        }

                        while (ogs_yaml_iter_next(&fd_iter)) {
                            const char *fd_key = ogs_yaml_iter_key(&fd_iter);
                            if (!fd_key) {
                                ogs_error("Invalid key in pcrf.freeDiameter");
                                return OGS_ERROR;
                            }
                            if (!strcmp(fd_key, "identity")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.identity");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_diamid = v;
                            } else if (!strcmp(fd_key, "realm")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.realm");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_diamrlm = v;
                            } else if (!strcmp(fd_key, "port")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.port");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_port = atoi(v);
                            } else if (!strcmp(fd_key, "sec_port")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.sec_port");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_port_tls = atoi(v);
                            } else if (!strcmp(fd_key, "listen_on")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.listen_on");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_addr = v;
                            } else if (!strcmp(fd_key, "no_fwd")) {
                                int enabled = ogs_yaml_iter_bool(&fd_iter);
                                if (enabled == OGS_ERROR) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.no_fwd");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_flags.no_fwd = enabled;
                            } else if (!strcmp(fd_key, "load_extension")) {
                                ogs_yaml_iter_t ext_array, ext_iter;
                                ogs_yaml_iter_recurse(&fd_iter, &ext_array);
                                do {
                                    const char *module = NULL;
                                    const char *conf = NULL;

                                    if (ogs_yaml_iter_type(&ext_array) ==
                                        YAML_MAPPING_NODE) {
                                        memcpy(&ext_iter, &ext_array,
                                                sizeof(ogs_yaml_iter_t));
                                    } else if (ogs_yaml_iter_type(&ext_array) ==
                                        YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&ext_array))
                                            break;
                                        ogs_yaml_iter_recurse(
                                                &ext_array, &ext_iter);
                                    } else if (ogs_yaml_iter_type(&ext_array) ==
                                        YAML_SCALAR_NODE) {
                                        break;
                                    } else
                                        ogs_assert_if_reached();

                                    while (ogs_yaml_iter_next(&ext_iter)) {
                                        const char *ext_key =
                                            ogs_yaml_iter_key(&ext_iter);
                                        if (!ext_key) {
                                            ogs_error("Invalid key in "
                                                    "pcrf.freeDiameter.load_extension");
                                            return OGS_ERROR;
                                        }
                                        if (!strcmp(ext_key, "module"))
                                        {
                                            module = ogs_yaml_iter_value(
                                                    &ext_iter);
                                            if (!module) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.load_extension."
                                                        "module");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(ext_key, "conf")) {
                                            conf = ogs_yaml_iter_value(
                                                    &ext_iter);
                                            if (!conf) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.load_extension."
                                                        "conf");
                                                return OGS_ERROR;
                                            }
                                        } else
                                            ogs_warn("unknown key `%s`",
                                                    ext_key);
                                    }

                                    if (module) {
                                        self.diam_config->
                                            ext[self.diam_config->num_of_ext].
                                                module = module;
                                        self.diam_config->
                                            ext[self.diam_config->num_of_ext].
                                                conf = conf;
                                        self.diam_config->num_of_ext++;
                                    }
                                } while(ogs_yaml_iter_type(&ext_array) ==
                                        YAML_SEQUENCE_NODE);
                            } else if (!strcmp(fd_key, "connect")) {
                                ogs_yaml_iter_t conn_array, conn_iter;
                                ogs_yaml_iter_recurse(&fd_iter, &conn_array);
                                do {
                                    const char *identity = NULL;
                                    const char *addr = NULL;
                                    uint16_t port = 0;
                                    int tc_timer = 0;

                                    if (ogs_yaml_iter_type(&conn_array) ==
                                        YAML_MAPPING_NODE) {
                                        memcpy(&conn_iter, &conn_array,
                                                sizeof(ogs_yaml_iter_t));
                                    } else if (ogs_yaml_iter_type(&conn_array)
                                            == YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&conn_array))
                                            break;
                                        ogs_yaml_iter_recurse(
                                                &conn_array, &conn_iter);
                                    } else if (ogs_yaml_iter_type(&conn_array)
                                            == YAML_SCALAR_NODE) {
                                        break;
                                    } else
                                        ogs_assert_if_reached();

                                    while (ogs_yaml_iter_next(&conn_iter)) {
                                        const char *conn_key =
                                            ogs_yaml_iter_key(&conn_iter);
                                        if (!conn_key) {
                                            ogs_error("Invalid key in "
                                                    "pcrf.freeDiameter.connect");
                                            return OGS_ERROR;
                                        }
                                        if (!strcmp(conn_key, "identity")) {
                                            identity = ogs_yaml_iter_value(
                                                    &conn_iter);
                                            if (!identity) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.connect.identity");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(conn_key,
                                                    "address")) {
                                            addr = ogs_yaml_iter_value(
                                                    &conn_iter);
                                            if (!addr) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.connect.address");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(conn_key, "port")) {
                                            const char *v =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!v) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.connect.port");
                                                return OGS_ERROR;
                                            }
                                            port = atoi(v);
                                        } else if (!strcmp(conn_key, "tc_timer")) {
                                            const char *v =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!v) {
                                                ogs_error("Cannot read "
                                                        "pcrf.freeDiameter.connect.tc_timer");
                                                return OGS_ERROR;
                                            }
                                            tc_timer = atoi(v);
                                        } else
                                            ogs_warn("unknown key `%s`",
                                                    conn_key);
                                    }

                                    if (identity && addr) {
                                        self.diam_config->
                                            conn[self.diam_config->num_of_conn].
                                                identity = identity;
                                        self.diam_config->
                                            conn[self.diam_config->num_of_conn].
                                                addr = addr;
                                        self.diam_config->
                                            conn[self.diam_config->num_of_conn].
                                                port = port;
                                        self.diam_config->
                                            conn[self.diam_config->num_of_conn].
                                                tc_timer = tc_timer;
                                        self.diam_config->num_of_conn++;
                                    }
                                } while (ogs_yaml_iter_type(&conn_array) ==
                                        YAML_SEQUENCE_NODE);
                            } else if (!strcmp(fd_key, "tc_timer")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "pcrf.freeDiameter.tc_timer");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_timer_tc = atoi(v);
                            } else
                                ogs_warn("unknown key `%s`", fd_key);
                        }
                    }
                } else if (!strcmp(pcrf_key, "diameter_stats_interval")) {
                    const char *v = ogs_yaml_iter_value(&pcrf_iter);
                    if (!v) {
                        ogs_error("Cannot read pcrf.diameter_stats_interval");
                        return OGS_ERROR;
                    }
                    self.diam_config->stats.interval_sec = atoi(v);
                } else if (!strcmp(pcrf_key, "metrics")) {
                    /* handle config in metrics library */
                } else if (!strcmp(pcrf_key, OGS_POLICY_STRING)) {
                    rv = parse_policy_conf(&pcrf_iter);
                    if (rv != OGS_OK) {
                        ogs_error("parse_policy_conf() failed");
                        return rv;
                    }
                } else
                    ogs_warn("unknown key `%s`", pcrf_key);
            }
        }
    }

    rv = pcrf_context_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

int pcrf_db_qos_data(
        char *imsi_bcd, char *apn, ogs_session_data_t *session_data)
{
    int rv, i;
    char *supi = NULL;

    ogs_app_policy_conf_t *policy_conf = NULL;
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(imsi_bcd);
    ogs_assert(apn);
    ogs_assert(session_data);

    ogs_thread_mutex_lock(&self.db_lock);

    memset(session_data, 0, sizeof(*session_data));

    supi = ogs_msprintf("%s-%s", OGS_ID_SUPI_TYPE_IMSI, imsi_bcd);
    ogs_assert(supi);

    policy_conf = ogs_app_policy_conf_find(supi, NULL);
    if (policy_conf)
        slice_conf = ogs_list_first(&policy_conf->slice_list);

    if (slice_conf) {
        rv = ogs_app_config_session_data(supi, NULL, NULL, apn, session_data);
        if (rv != OGS_OK)
            ogs_error("ogs_app_config_session_data() failed for APN(%s)", apn);
    } else {
        rv = ogs_dbi_session_data(supi, NULL, apn, session_data);
        if (rv != OGS_OK)
            ogs_warn("ogs_dbi_session_data() failed for IMSI(%s)+APN(%s)",
                    imsi_bcd, apn);
    }

    /*
     * Framed routes are only available from MongoDB. policy.yaml
     * (ogs_app_config_session_data() above) is matched by supi_range and
     * cannot hold per-subscriber routes, so nothing is logged here in the
     * DB-less case. See OGS_STORE_SESSION_DATA in lib/proto/types.h.
     */
    if (rv == OGS_OK) {
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            if (!session_data->session.ipv4_framed_routes ||
                !session_data->session.ipv4_framed_routes[i])
                break;
            ogs_info("DB IPv4 framed route IMSI[%s] APN[%s]: %s",
                    imsi_bcd, apn,
                    session_data->session.ipv4_framed_routes[i]);
        }
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            if (!session_data->session.ipv6_framed_routes ||
                !session_data->session.ipv6_framed_routes[i])
                break;
            ogs_info("DB IPv6 framed route IMSI[%s] APN[%s]: %s",
                    imsi_bcd, apn,
                    session_data->session.ipv6_framed_routes[i]);
        }
    }

    /* For EPC, we need to inialize Flow-Status in Pcc-Rule */
    for (i = 0; i < session_data->num_of_pcc_rule; i++) {
        ogs_pcc_rule_t *pcc_rule = &session_data->pcc_rule[i];
        pcc_rule->flow_status = OGS_DIAM_RX_FLOW_STATUS_ENABLED;
    }

    ogs_free(supi);
    ogs_thread_mutex_unlock(&self.db_lock);

    return rv;
}

/*
 * IP address to Gx Session-Id mapping
 *
 * ogs_hash_t copies the IP key. The value is our own copy of the
 * Session-Id, freed when it is replaced or removed, so it does not depend
 * on the Diameter session state. Lookups return a copy that the caller
 * frees.
 */
static void sess_set(const void *key, int klen, const uint8_t *sid)
{
    char *old_sid = NULL, *new_sid = NULL;

    ogs_assert(key);
    ogs_assert(self.ip_hash);

    if (sid) {
        new_sid = ogs_strdup((char *)sid);
        ogs_assert(new_sid);
    }

    ogs_thread_mutex_lock(&self.hash_lock);

    /* A NULL new_sid removes the entry. */
    old_sid = ogs_hash_get(self.ip_hash, key, klen);
    ogs_hash_set(self.ip_hash, key, klen, new_sid);

    ogs_thread_mutex_unlock(&self.hash_lock);

    if (old_sid)
        ogs_free(old_sid);
}

/* Remove the entry only if it still belongs to the Session-Id */
static void sess_unset(const void *key, int klen, const uint8_t *sid)
{
    char *old_sid = NULL;

    ogs_assert(key);
    ogs_assert(sid);
    ogs_assert(self.ip_hash);

    ogs_thread_mutex_lock(&self.hash_lock);

    old_sid = ogs_hash_get(self.ip_hash, key, klen);
    if (old_sid && strcmp(old_sid, (const char *)sid) == 0)
        ogs_hash_set(self.ip_hash, key, klen, NULL);
    else
        old_sid = NULL;

    ogs_thread_mutex_unlock(&self.hash_lock);

    if (old_sid)
        ogs_free(old_sid);
}

static uint8_t *sess_find(const void *key, int klen)
{
    char *sid = NULL;

    ogs_assert(key);
    ogs_assert(self.ip_hash);

    ogs_thread_mutex_lock(&self.hash_lock);

    sid = ogs_hash_get(self.ip_hash, key, klen);
    if (sid) {
        sid = ogs_strdup(sid);
        ogs_assert(sid);
    }

    ogs_thread_mutex_unlock(&self.hash_lock);

    return (uint8_t *)sid;
}

void pcrf_sess_set_ipv4(const void *key, uint8_t *sid)
{
    sess_set(key, OGS_IPV4_LEN, sid);
}

void pcrf_sess_set_ipv6(const void *key, uint8_t *sid)
{
    sess_set(key, OGS_IPV6_DEFAULT_PREFIX_LEN >> 3, sid);
}

void pcrf_sess_unset_ipv4(const void *key, uint8_t *sid)
{
    sess_unset(key, OGS_IPV4_LEN, sid);
}

void pcrf_sess_unset_ipv6(const void *key, uint8_t *sid)
{
    sess_unset(key, OGS_IPV6_DEFAULT_PREFIX_LEN >> 3, sid);
}

uint8_t *pcrf_sess_find_by_ipv4(const void *key)
{
    return sess_find(key, OGS_IPV4_LEN);
}

uint8_t *pcrf_sess_find_by_ipv6(const void *key)
{
    return sess_find(key, OGS_IPV6_DEFAULT_PREFIX_LEN >> 3);
}
