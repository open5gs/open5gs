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

#include "ogs-app.h"

static ogs_app_global_conf_t global_conf;
static ogs_app_local_conf_t local_conf;

static OGS_POOL(policy_conf_pool, ogs_app_policy_conf_t);
static OGS_POOL(slice_conf_pool, ogs_app_slice_conf_t);
static OGS_POOL(session_conf_pool, ogs_app_session_conf_t);

static int initialized = 0;

static void qos_profile_remove_all(void);

int ogs_app_config_init(void)
{
    ogs_assert(initialized == 0);

    memset(&global_conf, 0, sizeof(ogs_app_global_conf_t));
    memset(&local_conf, 0, sizeof(ogs_app_local_conf_t));

    ogs_pool_init(&policy_conf_pool, OGS_MAX_NUM_OF_PLMN);
    ogs_pool_init(&slice_conf_pool, OGS_MAX_NUM_OF_SLICE);
    ogs_pool_init(&session_conf_pool,
            OGS_MAX_NUM_OF_SLICE*OGS_MAX_NUM_OF_SESS);

    initialized = 1;

    return OGS_OK;
}

void ogs_app_config_final(void)
{
    ogs_assert(initialized == 1);

    ogs_app_policy_conf_remove_all();
    qos_profile_remove_all();

    ogs_pool_final(&policy_conf_pool);
    ogs_pool_final(&slice_conf_pool);
    ogs_pool_final(&session_conf_pool);

    initialized = 0;
}

static void recalculate_pool_size(void)
{
    ogs_app()->pool.gtpu =
        global_conf.max.ue * OGS_MAX_NUM_OF_GTPU_BUFFER;

#define MAX_NUM_OF_TUNNEL       3   /* Num of Tunnel per Bearer */
    ogs_app()->pool.sess = global_conf.max.ue * OGS_MAX_NUM_OF_SESS;
    ogs_app()->pool.bearer = ogs_app()->pool.sess * OGS_MAX_NUM_OF_BEARER;
    ogs_app()->pool.tunnel = ogs_app()->pool.bearer * MAX_NUM_OF_TUNNEL;

#define POOL_NUM_PER_UE 16
    ogs_app()->pool.timer = global_conf.max.ue * POOL_NUM_PER_UE;
    ogs_app()->pool.event = global_conf.max.ue * POOL_NUM_PER_UE;
    ogs_app()->pool.socket = global_conf.max.ue * POOL_NUM_PER_UE;
    ogs_app()->pool.xact = global_conf.max.ue * POOL_NUM_PER_UE;
    ogs_app()->pool.stream = global_conf.max.ue * POOL_NUM_PER_UE;

    ogs_app()->pool.nf = global_conf.max.peer;

    /* Size both SBI message pools for incoming requests and transactions. */
    ogs_app()->pool.message = ogs_app()->pool.event + ogs_app()->pool.xact;

#define NF_SERVICE_PER_NF_INSTANCE 16
    ogs_app()->pool.nf_service =
        ogs_app()->pool.nf * NF_SERVICE_PER_NF_INSTANCE;
    ogs_app()->pool.subscription =
        ogs_app()->pool.nf * NF_SERVICE_PER_NF_INSTANCE;

    ogs_app()->pool.gtp_node = ogs_app()->pool.nf;
    if (global_conf.max.gtp_peer)
        ogs_app()->pool.gtp_node = global_conf.max.gtp_peer;

    /* Num of TAI-LAI Mapping Table */
    ogs_app()->pool.csmap = ogs_app()->pool.nf;

#define MAX_NUM_OF_IMPU         8
    ogs_app()->pool.impi = global_conf.max.ue;
    ogs_app()->pool.impu = ogs_app()->pool.impi * MAX_NUM_OF_IMPU;

#define MAX_NUM_EMERG           8
    ogs_app()->pool.emerg = MAX_NUM_EMERG;
}

ogs_app_global_conf_t *ogs_global_conf(void)
{
    return &global_conf;
}

ogs_app_local_conf_t *ogs_local_conf(void)
{
    return &local_conf;
}

int ogs_app_global_conf_prepare(void)
{
    global_conf.sockopt.no_delay = true;

#define MAX_NUM_OF_UE               1024    /* Num of UEs */
#define MAX_NUM_OF_PEER             64      /* Num of Peer */

    global_conf.max.ue = MAX_NUM_OF_UE;
    global_conf.max.peer = MAX_NUM_OF_PEER;

    ogs_pkbuf_default_init(&global_conf.pkbuf_config);

    recalculate_pool_size();

    return OGS_OK;
}

static int global_conf_validation(void)
{
    if (global_conf.parameter.no_ipv4 == 1 &&
        global_conf.parameter.no_ipv6 == 1) {
        ogs_error("Both `no_ipv4` and `no_ipv6` set to `true` in `%s`",
                ogs_app()->file);
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_app_count_nf_conf_sections(const char *conf_section)
{
    if (!strcmp(conf_section, "amf"))
        global_conf.parameter.amf_count++;
    else if (!strcmp(conf_section, "smf"))
        global_conf.parameter.smf_count++;
    else if (!strcmp(conf_section, "upf"))
        global_conf.parameter.upf_count++;
    else if (!strcmp(conf_section, "ausf"))
        global_conf.parameter.ausf_count++;
    else if (!strcmp(conf_section, "udm"))
        global_conf.parameter.udm_count++;
    else if (!strcmp(conf_section, "pcf"))
        global_conf.parameter.pcf_count++;
    else if (!strcmp(conf_section, "nssf"))
        global_conf.parameter.nssf_count++;
    else if (!strcmp(conf_section, "bsf"))
        global_conf.parameter.bsf_count++;
    else if (!strcmp(conf_section, "udr"))
        global_conf.parameter.udr_count++;
    else if (!strcmp(conf_section, "eir"))
        global_conf.parameter.eir_count++;

    return OGS_OK;
}

int ogs_app_parse_global_conf(ogs_yaml_iter_t *parent)
{
    int rv;
    ogs_yaml_iter_t global_iter;

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &global_iter);
    while (ogs_yaml_iter_next(&global_iter)) {
        const char *global_key = ogs_yaml_iter_key(&global_iter);
        if (!global_key) {
            ogs_error("Invalid key in global");
            return OGS_ERROR;
        }
        if (!strcmp(global_key, "parameter")) {
            ogs_yaml_iter_t parameter_iter;
            ogs_yaml_iter_recurse(&global_iter, &parameter_iter);
            while (ogs_yaml_iter_next(&parameter_iter)) {
                const char *parameter_key = ogs_yaml_iter_key(&parameter_iter);
                int *parameter;
                int enabled;

                if (!parameter_key) {
                    ogs_error("Invalid key in global.parameter");
                    return OGS_ERROR;
                }
                if (!strcmp(parameter_key, "no_hss")) {
                    parameter = &global_conf.parameter.no_hss;
                } else if (!strcmp(parameter_key, "no_mme")) {
                    parameter = &global_conf.parameter.no_mme;
                } else if (!strcmp(parameter_key, "no_sgwu")) {
                    parameter = &global_conf.parameter.no_sgwu;
                } else if (!strcmp(parameter_key, "no_sgwc")) {
                    parameter = &global_conf.parameter.no_sgwc;
                } else if (!strcmp(parameter_key, "no_sgw")) {
                    parameter = &global_conf.parameter.no_sgw;
                } else if (!strcmp(parameter_key, "no_pgw")) {
                    parameter = &global_conf.parameter.no_pgw;
                } else if (!strcmp(parameter_key, "no_pcrf")) {
                    parameter = &global_conf.parameter.no_pcrf;
                } else if (!strcmp(parameter_key, "no_nrf")) {
                    parameter = &global_conf.parameter.no_nrf;
                } else if (!strcmp(parameter_key, "no_scp")) {
                    parameter = &global_conf.parameter.no_scp;
                } else if (!strcmp(parameter_key, "no_sepp")) {
                    parameter = &global_conf.parameter.no_sepp;
                } else if (!strcmp(parameter_key, "no_amf")) {
                    parameter = &global_conf.parameter.no_amf;
                } else if (!strcmp(parameter_key, "no_smf")) {
                    parameter = &global_conf.parameter.no_smf;
                } else if (!strcmp(parameter_key, "no_upf")) {
                    parameter = &global_conf.parameter.no_upf;
                } else if (!strcmp(parameter_key, "no_ausf")) {
                    parameter = &global_conf.parameter.no_ausf;
                } else if (!strcmp(parameter_key, "no_udm")) {
                    parameter = &global_conf.parameter.no_udm;
                } else if (!strcmp(parameter_key, "no_pcf")) {
                    parameter = &global_conf.parameter.no_pcf;
                } else if (!strcmp(parameter_key, "no_nssf")) {
                    parameter = &global_conf.parameter.no_nssf;
                } else if (!strcmp(parameter_key, "no_bsf")) {
                    parameter = &global_conf.parameter.no_bsf;
                } else if (!strcmp(parameter_key, "no_udr")) {
                    parameter = &global_conf.parameter.no_udr;
                } else if (!strcmp(parameter_key, "no_eir")) {
                    parameter = &global_conf.parameter.no_eir;
                } else if (!strcmp(parameter_key, "no_ipv4")) {
                    parameter = &global_conf.parameter.no_ipv4;
                } else if (!strcmp(parameter_key, "no_ipv6")) {
                    parameter = &global_conf.parameter.no_ipv6;
                } else if (!strcmp(parameter_key, "prefer_ipv4")) {
                    parameter = &global_conf.parameter.prefer_ipv4;
                } else if (!strcmp(parameter_key, "multicast")) {
                    parameter = &global_conf.parameter.multicast;
                } else if (!strcmp(parameter_key, "use_openair")) {
                    parameter = &global_conf.parameter.use_openair;
                } else if (!strcmp(parameter_key, "use_upg_vpp")) {
                    parameter = &global_conf.parameter.use_upg_vpp;
                } else if (!strcmp(parameter_key, "fake_csfb")) {
                    parameter = &global_conf.parameter.fake_csfb;
                } else if (!strcmp(parameter_key, "no_ims")) {
                    parameter = &global_conf.parameter.no_ims;
                } else if (!strcmp(parameter_key, "allow_unsecured_redirection")) {
                    parameter =
                        &global_conf.parameter.allow_unsecured_redirection;
                } else if (!strcmp(parameter_key,
                            "no_ipv4v6_local_addr_in_packet_filter")) {
                    parameter = &global_conf.parameter.
                        no_ipv4v6_local_addr_in_packet_filter;
                } else if (!strcmp(parameter_key,
                            "no_pfcp_rr_select")) {
                    parameter = &global_conf.parameter.no_pfcp_rr_select;
                } else if (!strcmp(parameter_key,
                            "no_time_zone_information")) {
                    parameter = &global_conf.parameter.no_time_zone_information;
                } else {
                    ogs_warn("unknown key `%s`", parameter_key);
                    continue;
                }

                enabled = ogs_yaml_iter_bool(&parameter_iter);
                if (enabled == OGS_ERROR) {
                    ogs_error("Cannot read global.parameter.%s", parameter_key);
                    return OGS_ERROR;
                }
                *parameter = enabled;
            }
        } else if (!strcmp(global_key, "sockopt")) {
            ogs_yaml_iter_t sockopt_iter;
            ogs_yaml_iter_recurse(&global_iter, &sockopt_iter);
            while (ogs_yaml_iter_next(&sockopt_iter)) {
                const char *sockopt_key =
                    ogs_yaml_iter_key(&sockopt_iter);
                if (!sockopt_key) {
                    ogs_error("Invalid key in global.sockopt");
                    return OGS_ERROR;
                }
                if (!strcmp(sockopt_key, "no_delay")) {
                    int enabled = ogs_yaml_iter_bool(&sockopt_iter);
                    if (enabled == OGS_ERROR) {
                        ogs_error("Cannot read global.sockopt.no_delay");
                        return OGS_ERROR;
                    }
                    global_conf.sockopt.no_delay = enabled;
                } else if (!strcmp(sockopt_key, "linger")) {
                    const char *v = ogs_yaml_iter_value(&sockopt_iter);
                    if (!v) {
                        ogs_error("Cannot read global.sockopt.linger");
                        return OGS_ERROR;
                    }
                    global_conf.sockopt.l_linger = atoi(v);
                    global_conf.sockopt.l_onoff = true;
                } else
                    ogs_warn("unknown key `%s`", sockopt_key);
            }
        } else if (!strcmp(global_key, "max")) {
            ogs_yaml_iter_t max_iter;
            ogs_yaml_iter_recurse(&global_iter, &max_iter);
            while (ogs_yaml_iter_next(&max_iter)) {
                const char *max_key = ogs_yaml_iter_key(&max_iter);
                if (!max_key) {
                    ogs_error("Invalid key in global.max");
                    return OGS_ERROR;
                }
                if (!strcmp(max_key, "ue")) {
                    const char *v = ogs_yaml_iter_value(&max_iter);
                    if (!v) {
                        ogs_error("Cannot read global.max.%s", max_key);
                        return OGS_ERROR;
                    }
                    global_conf.max.ue = atoi(v);
                } else if (!strcmp(max_key, "peer") ||
                            !strcmp(max_key, "enb")) {
                    const char *v = ogs_yaml_iter_value(&max_iter);
                    if (!v) {
                        ogs_error("Cannot read global.max.%s", max_key);
                        return OGS_ERROR;
                    }
                    global_conf.max.peer = atoi(v);
                } else if (!strcmp(max_key, "gtp_peer") ||
                            !strcmp(max_key, "enb")) {
                    const char *v = ogs_yaml_iter_value(&max_iter);
                    if (!v) {
                        ogs_error("Cannot read global.max.%s", max_key);
                        return OGS_ERROR;
                    }
                    global_conf.max.gtp_peer = atoi(v);
                } else
                    ogs_warn("unknown key `%s`", max_key);
            }

            recalculate_pool_size();

        } else if (!strcmp(global_key, "pool")) {
            ogs_yaml_iter_t pool_iter;
            ogs_yaml_iter_recurse(&global_iter, &pool_iter);
            while (ogs_yaml_iter_next(&pool_iter)) {
                const char *pool_key = ogs_yaml_iter_key(&pool_iter);
                if (!pool_key) {
                    ogs_error("Invalid key in global.pool");
                    return OGS_ERROR;
                }
                if (!strcmp(pool_key, "128")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_128_pool = atoi(v);
                } else if (!strcmp(pool_key, "256")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_256_pool = atoi(v);
                } else if (!strcmp(pool_key, "512")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_512_pool = atoi(v);
                } else if (!strcmp(pool_key, "1024")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_1024_pool = atoi(v);
                } else if (!strcmp(pool_key, "2048")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_2048_pool = atoi(v);
                } else if (!strcmp(pool_key, "8192")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_8192_pool = atoi(v);
                } else if (!strcmp(pool_key, "32768")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_32768_pool = atoi(v);
                } else if (!strcmp(pool_key, "big")) {
                    const char *v = ogs_yaml_iter_value(&pool_iter);
                    if (!v) {
                        ogs_error("Cannot read global.pool.%s", pool_key);
                        return OGS_ERROR;
                    }
                    global_conf.pkbuf_config.cluster_big_pool = atoi(v);
                } else
                    ogs_warn("unknown key `%s`", pool_key);
            }
        }
    }

    rv = global_conf_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

/*
 * Read a time.<name>.duration value, which is given in milliseconds,
 * into *duration.
 *
 * The value must be a whole decimal number within min_msec..max_msec.
 * atoll() was used before, which read "100ms" as 100, accepted "-1" as
 * a negative duration and turned "abc" into 0.
 *
 * Returns OGS_OK and stores the duration on success. On failure, logs
 * the reason and returns OGS_ERROR without changing *duration.
 */
int ogs_app_parse_duration_msec(ogs_time_t *duration,
        const char *local, const char *name, const char *v,
        uint64_t min_msec, uint64_t max_msec)
{
    uint64_t msec = 0;

    ogs_assert(duration);

    if (ogs_uint64_from_string_decimal(&msec, v) == false) {
        ogs_error("Invalid %s.time.%s.duration `%s` in '%s': "
                "expected a whole number of milliseconds",
                local, name, v ? v : "NULL", ogs_app()->file);
        return OGS_ERROR;
    }

    if (msec < min_msec || msec > max_msec) {
        ogs_error("Invalid %s.time.%s.duration `%s` in '%s': "
                "expected an integer from %llu to %llu milliseconds",
                local, name, v, ogs_app()->file,
                (unsigned long long)min_msec, (unsigned long long)max_msec);
        return OGS_ERROR;
    }

    *duration = ogs_time_from_msec(msec);
    return OGS_OK;
}

static void regenerate_all_timer_duration(void)
{
    ogs_assert(local_conf.time.message.duration);

    local_conf.time.message.sbi.client_wait_duration =
        local_conf.time.message.duration;
    local_conf.time.message.sbi.connection_deadline =
        local_conf.time.message.sbi.client_wait_duration + ogs_time_from_sec(1);
    local_conf.time.message.sbi.reconnect_interval =
        ogs_max(ogs_time_from_sec(3),
            local_conf.time.message.sbi.client_wait_duration +
            ogs_time_from_sec(1));
    local_conf.time.message.sbi.reconnect_interval_in_exception =
                ogs_time_from_sec(2);

#define PFCP_N1_RESPONSE_RETRY_COUNT  3
    local_conf.time.message.pfcp.n1_response_rcount =
        PFCP_N1_RESPONSE_RETRY_COUNT;
    local_conf.time.message.pfcp.t1_response_duration =
        (local_conf.time.message.duration /
         (local_conf.time.message.pfcp.n1_response_rcount + 1));
    ogs_assert(local_conf.time.message.pfcp.t1_response_duration);

#define PFCP_N1_HOLDING_RETRY_COUNT 1
    local_conf.time.message.pfcp.n1_holding_rcount =
        PFCP_N1_HOLDING_RETRY_COUNT;
    local_conf.time.message.pfcp.t1_holding_duration =
        local_conf.time.message.pfcp.n1_response_rcount *
        local_conf.time.message.pfcp.t1_response_duration;
    ogs_assert(local_conf.time.message.pfcp.t1_holding_duration);

    local_conf.time.message.pfcp.association_interval =
        ogs_max(ogs_time_from_sec(3),
            local_conf.time.message.sbi.client_wait_duration +
            ogs_time_from_sec(1));

    local_conf.time.message.pfcp.no_heartbeat_duration =
        ogs_max(ogs_time_from_sec(10),
            local_conf.time.message.sbi.client_wait_duration +
            ogs_time_from_sec(1));

#define GTP_N3_RESPONSE_RETRY_COUNT  3
    local_conf.time.message.gtp.n3_response_rcount =
        GTP_N3_RESPONSE_RETRY_COUNT;
    local_conf.time.message.gtp.t3_response_duration =
        (local_conf.time.message.duration /
         (local_conf.time.message.gtp.n3_response_rcount + 1));
    ogs_assert(local_conf.time.message.gtp.t3_response_duration);

#define GTP_N3_HOLDING_RETRY_COUNT 1
    local_conf.time.message.gtp.n3_holding_rcount = GTP_N3_HOLDING_RETRY_COUNT;
    local_conf.time.message.gtp.t3_holding_duration =
        local_conf.time.message.gtp.n3_response_rcount *
        local_conf.time.message.gtp.t3_response_duration;
    ogs_assert(local_conf.time.message.gtp.t3_holding_duration);

#if 0
    ogs_trace("%lld, %lld, %lld, %d, %lld, %d %lld, %d, %lld, %d, %lld",
        (long long)local_conf.time.message.duration,
        (long long)local_conf.time.message.sbi.client_wait_duration,
        (long long)local_conf.time.message.sbi.connection_deadline,
        local_conf.time.message.pfcp.n1_response_rcount,
        (long long)local_conf.time.message.pfcp.t1_response_duration,
        local_conf.time.message.pfcp.n1_holding_rcount,
        (long long)local_conf.time.message.pfcp.t1_holding_duration,
        local_conf.time.message.gtp.n3_response_rcount,
        (long long)local_conf.time.message.gtp.t3_response_duration,
        local_conf.time.message.gtp.n3_holding_rcount,
        (long long)local_conf.time.message.gtp.t3_holding_duration);
    ogs_trace("%lld, %lld, %lld",
        (long long)local_conf.time.message.sbi.reconnect_interval,
        (long long)local_conf.time.message.pfcp.association_interval,
        (long long)local_conf.time.message.pfcp.no_heartbeat_duration);
#endif
}

static int local_conf_prepare(void)
{
    /* <Heartbeat Checking Interval>
     *  Heartbeat Interval(e.g: 10 seconds) + No Heartbeat Margin(1 second) */
    local_conf.time.nf_instance.no_heartbeat_margin = 1;

    /* 30 seconds */
    local_conf.time.nf_instance.validity_duration = 30;

    /* 86400 seconds = 1 day */
    local_conf.time.subscription.validity_duration = 86400;

    /*
     * Message Wait Duration : 10 seconds (Default)
     *
     * The paging retry timer is 2 seconds and the retry count is 3.
     *
     * It is recomended to set at least 9 seconds to reflect
     * the paging failure result to GTPv2-C or HTTP2(SBI).
     */
    local_conf.time.message.duration = ogs_time_from_sec(10);

    /*
     * Handover Wait Duration : 300 ms (Default)
     *
     * Time to wait for AMF/MME to send UEContextReleaseCommand
     * to the source gNB/eNB after receiving HandoverNotify
     */
    local_conf.time.handover.duration = ogs_time_from_msec(300);

    /* Size of internal metrics pool (amount of ogs_metrics_spec_t) */
    ogs_app()->metrics.max_specs = 512;

    regenerate_all_timer_duration();

    return OGS_OK;
}

static int local_conf_validation(void)
{
    if (local_conf.time.nf_instance.validity_duration == 0) {
        ogs_error("NF Instance validity-time should not 0");
        ogs_error("time:");
        ogs_error("  nf_instance:");
        ogs_error("    validity: 0");

        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_app_parse_local_conf(const char *local)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;
    int idx = 0;

    document = ogs_app()->document;
    ogs_assert(document);

    rv = local_conf_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if (!strcmp(root_key, local) &&
            (idx++ == ogs_app()->config_section_id)) {
            ogs_yaml_iter_t local_iter;
            ogs_yaml_iter_recurse(&root_iter, &local_iter);
            while (ogs_yaml_iter_next(&local_iter)) {
                const char *local_key = ogs_yaml_iter_key(&local_iter);
                if (!local_key) {
                    ogs_error("Invalid key in %s", local);
                    return OGS_ERROR;
                }
                if (!strcmp(local_key, "serving")) {
                    ogs_yaml_iter_t serving_array, serving_iter;
                    ogs_yaml_iter_recurse(&local_iter, &serving_array);
                    do {
                        const char *mnc = NULL, *mcc = NULL;
                        ogs_assert(local_conf.num_of_serving_plmn_id <
                                OGS_MAX_NUM_OF_PLMN);

                        OGS_YAML_ARRAY_NEXT(&serving_array, &serving_iter);
                        while (ogs_yaml_iter_next(&serving_iter)) {
                            const char *serving_key =
                                ogs_yaml_iter_key(&serving_iter);
                            if (!serving_key) {
                                ogs_error("Invalid key in %s.serving", local);
                                return OGS_ERROR;
                            }
                            if (!strcmp(serving_key, "plmn_id")) {
                                ogs_yaml_iter_t plmn_id_iter;

                                ogs_yaml_iter_recurse(&serving_iter,
                                        &plmn_id_iter);
                                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                                    const char *id_key =
                                        ogs_yaml_iter_key(&plmn_id_iter);
                                    if (!id_key) {
                                        ogs_error(
                                            "Invalid key in %s.serving.plmn_id",
                                                local);
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(id_key, "mcc")) {
                                        mcc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mcc) {
                                            ogs_error(
                                                "Cannot read %s.serving.plmn_id.mcc",
                                                    local);
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(id_key, "mnc")) {
                                        mnc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mnc) {
                                            ogs_error(
                                                "Cannot read %s.serving.plmn_id.mnc",
                                                    local);
                                            return OGS_ERROR;
                                        }
                                    }
                                }

                                if (mcc && mnc) {
                                    ogs_plmn_id_build(
                                            &local_conf.serving_plmn_id[
                                                local_conf.
                                                num_of_serving_plmn_id],
                                            atoi(mcc), atoi(mnc), strlen(mnc));
                                    local_conf.num_of_serving_plmn_id++;
                                } else {
                                    ogs_error("Invalid [MCC:%s, MNC:%s]",
                                            mcc, mnc);
                                }
                            } else
                                ogs_warn("unknown key `%s`", serving_key);
                        }
                    } while (ogs_yaml_iter_type(&serving_array) ==
                            YAML_SEQUENCE_NODE);
                } else if (!strcmp(local_key, "time")) {
                    ogs_yaml_iter_t time_iter;
                    ogs_yaml_iter_recurse(&local_iter, &time_iter);
                    while (ogs_yaml_iter_next(&time_iter)) {
                        const char *time_key = ogs_yaml_iter_key(&time_iter);
                        if (!time_key) {
                            ogs_error("Invalid key in %s.time", local);
                            return OGS_ERROR;
                        }
                        if (!strcmp(time_key, "nf_instance")) {
                            ogs_yaml_iter_t sbi_iter;
                            ogs_yaml_iter_recurse(&time_iter, &sbi_iter);

                            while (ogs_yaml_iter_next(&sbi_iter)) {
                                const char *sbi_key =
                                    ogs_yaml_iter_key(&sbi_iter);
                                if (!sbi_key) {
                                    ogs_error(
                                        "Invalid key in %s.time.nf_instance",
                                            local);
                                    return OGS_ERROR;
                                }

                                if (!strcmp(sbi_key, "heartbeat")) {
                                    const char *v = ogs_yaml_iter_value(
                                            &sbi_iter);
                                    if (!v) {
                                        ogs_error(
                                            "Cannot read %s.time.nf_instance.heartbeat",
                                                local);
                                        return OGS_ERROR;
                                    }
                                    local_conf.time.nf_instance.
                                        heartbeat_interval = atoi(v);
                                } else if (!strcmp(sbi_key, "validity")) {
                                    const char *v =
                                        ogs_yaml_iter_value(&sbi_iter);
                                    if (!v) {
                                        ogs_error(
                                            "Cannot read %s.time.nf_instance.validity",
                                                local);
                                        return OGS_ERROR;
                                    }
                                    local_conf.time.nf_instance.
                                        validity_duration = atoi(v);
                                } else
                                    ogs_warn("unknown key `%s`", sbi_key);
                            }
                        } else if (!strcmp(time_key, "subscription")) {
                            ogs_yaml_iter_t sbi_iter;
                            ogs_yaml_iter_recurse(&time_iter, &sbi_iter);

                            while (ogs_yaml_iter_next(&sbi_iter)) {
                                const char *sbi_key =
                                    ogs_yaml_iter_key(&sbi_iter);
                                if (!sbi_key) {
                                    ogs_error(
                                        "Invalid key in %s.time.subscription",
                                            local);
                                    return OGS_ERROR;
                                }

                                if (!strcmp(sbi_key, "validity")) {
                                    const char *v =
                                        ogs_yaml_iter_value(&sbi_iter);
                                    if (!v) {
                                        ogs_error(
                                            "Cannot read %s.time.subscription.validity",
                                                local);
                                        return OGS_ERROR;
                                    }
                                    local_conf.time.subscription.
                                        validity_duration = atoi(v);
                                } else
                                    ogs_warn("unknown key `%s`", sbi_key);
                            }
                        } else if (!strcmp(time_key, "message")) {
                            ogs_yaml_iter_t msg_iter;
                            ogs_yaml_iter_recurse(&time_iter, &msg_iter);

                            while (ogs_yaml_iter_next(&msg_iter)) {
                                const char *msg_key =
                                    ogs_yaml_iter_key(&msg_iter);
                                if (!msg_key) {
                                    ogs_error("Invalid key in %s.time.message",
                                            local);
                                    return OGS_ERROR;
                                }

                                if (!strcmp(msg_key, "duration")) {
                                    const char *v =
                                        ogs_yaml_iter_value(&msg_iter);

                                    /*
                                     * Zero is rejected because every
                                     * message timer is derived from this
                                     * value and must not be zero.
                                     *
                                     * The value is sent as a signed int of
                                     * milliseconds in the SBI
                                     * Max-Rsp-Time header, and timers
                                     * derived from it add one second
                                     * before epoll_wait() takes them as
                                     * int milliseconds. Leave room for
                                     * that second below INT32_MAX.
                                     */
                                    if (ogs_app_parse_duration_msec(
                                            &local_conf.time.message.duration,
                                            local, "message", v,
                                            1, INT32_MAX - 1000) != OGS_OK) {
                                        ogs_error("Cannot configure "
                                                "%s.time.message", local);
                                        return OGS_ERROR;
                                    }
                                    regenerate_all_timer_duration();
                                } else
                                    ogs_warn("unknown key `%s`", msg_key);
                            }
                        } else if (!strcmp(time_key, "handover")) {
                            ogs_yaml_iter_t msg_iter;
                            ogs_yaml_iter_recurse(&time_iter, &msg_iter);

                            while (ogs_yaml_iter_next(&msg_iter)) {
                                const char *msg_key =
                                    ogs_yaml_iter_key(&msg_iter);
                                if (!msg_key) {
                                    ogs_error("Invalid key in %s.time.handover",
                                            local);
                                    return OGS_ERROR;
                                }

                                if (!strcmp(msg_key, "duration")) {
                                    const char *v =
                                        ogs_yaml_iter_value(&msg_iter);

                                    /*
                                     * Zero is allowed: the UE Context
                                     * Release Command after a handover is
                                     * then sent without delay. The timer
                                     * is passed to epoll_wait() as int
                                     * milliseconds.
                                     */
                                    if (ogs_app_parse_duration_msec(
                                            &local_conf.time.handover.duration,
                                            local, "handover", v,
                                            0, INT32_MAX) != OGS_OK) {
                                        ogs_error("Cannot configure "
                                                "%s.time.handover", local);
                                        return OGS_ERROR;
                                    }
                                } else
                                    ogs_warn("unknown key `%s`", msg_key);
                            }
                        } else if (!strcmp(time_key, "t3502")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3512")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3513")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3522")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3550")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3555")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3560")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3570")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "t3402")) {
                            /* handle config in mme */
                        } else if (!strcmp(time_key, "t3396")) {
                            /* handle config in mme */
                        } else if (!strcmp(time_key, "t3412")) {
                            /* handle config in mme */
                        } else if (!strcmp(time_key, "t3423")) {
                            /* handle config in mme */
                        } else
                            ogs_warn("unknown key `%s`", time_key);
                    }
                }
            }
        }
    }

    rv = local_conf_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

int ogs_app_parse_eir_action(
        ogs_yaml_iter_t *iter, const char *key, ogs_eir_action_e *action)
{
    const char *value;

    ogs_assert(iter);
    ogs_assert(key);
    ogs_assert(action);

    value = ogs_yaml_iter_value(iter);
    if (!value) {
        ogs_error("Cannot read eir.%s", key);
        return OGS_ERROR;
    }

    if (!strcmp(value, "allow"))
        *action = OGS_EIR_ACTION_ALLOW;
    else if (!strcmp(value, "reject"))
        *action = OGS_EIR_ACTION_REJECT;
    else {
        ogs_error("invalid %s `%s` (expected `allow` or `reject`)", key, value);
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_app_parse_timer_seconds(
        const char *local, ogs_yaml_iter_t *parent, ogs_time_t *seconds)
{
    ogs_yaml_iter_t iter;
    const char *name;
    ogs_time_t parsed_seconds = 0;
    bool have_value = false;

    ogs_assert(local);
    ogs_assert(parent);
    ogs_assert(seconds);

    name = ogs_yaml_iter_key(parent);
    if (!name) {
        ogs_error("Invalid timer key in %s.time", local);
        return OGS_ERROR;
    }

    /* Reject duplicate timer keys in the same time mapping. */
    memcpy(&iter, parent, sizeof(ogs_yaml_iter_t));
    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);
        if (!key) {
            ogs_error("Invalid timer key in %s.time", local);
            return OGS_ERROR;
        }

        if (!strcmp(key, name)) {
            ogs_error("Duplicate %s.time.%s in '%s'",
                    local, name, ogs_app()->file);
            return OGS_ERROR;
        }
    }

    ogs_yaml_iter_recurse(parent, &iter);
    if (ogs_yaml_iter_type(&iter) != YAML_MAPPING_NODE) {
        ogs_error("Invalid %s.time.%s in '%s': "
                "expected a mapping with value", local, name, ogs_app()->file);
        return OGS_ERROR;
    }

    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);
        if (!key) {
            ogs_error("Invalid key in %s.time.%s", local, name);
            return OGS_ERROR;
        }

        if (!strcmp(key, "value")) {
            const char *v;
            char *endptr = NULL;
            long long parsed;

            if (have_value) {
                ogs_error("Duplicate %s.time.%s.value in '%s'",
                        local, name, ogs_app()->file);
                return OGS_ERROR;
            }
            if (!ogs_yaml_iter_has_value(&iter)) {
                ogs_error("Invalid %s.time.%s.value in '%s': expected a scalar",
                        local, name, ogs_app()->file);
                return OGS_ERROR;
            }
            v = ogs_yaml_iter_value(&iter);
            if (!v || *v == '\0') {
                ogs_error("No %s.time.%s.value in '%s'",
                        local, name, ogs_app()->file);
                return OGS_ERROR;
            }

            errno = 0;
            parsed = strtoll(v, &endptr, 10);
            if (errno == ERANGE) {
                ogs_error("Invalid %s.time.%s.value `%s` in '%s': "
                        "integer is out of range",
                        local, name, v, ogs_app()->file);
                return OGS_ERROR;
            }
            if (errno != 0 || endptr == v || *endptr != '\0' || parsed < 0) {
                ogs_error("Invalid %s.time.%s.value `%s` in '%s': "
                        "expected a non-negative integer in seconds",
                        local, name, v, ogs_app()->file);
                return OGS_ERROR;
            }
            parsed_seconds = parsed;
            have_value = true;
        } else {
            ogs_warn("Unknown %s.time.%s key `%s` in '%s'",
                    local, name, key, ogs_app()->file);
        }
    }

    if (!have_value) {
        ogs_error("No %s.time.%s.value in '%s'",
                local, name, ogs_app()->file);
        return OGS_ERROR;
    }

    *seconds = parsed_seconds;
    return OGS_OK;
}

int ogs_app_parse_timer_duration(
        const char *local, ogs_yaml_iter_t *parent, ogs_time_t *duration)
{
    int rv;
    ogs_time_t seconds;

    /* poll/epoll use signed 32-bit millisecond timeouts. */
    const ogs_time_t max_duration = ogs_time_from_msec(INT32_MAX);

    ogs_assert(duration);

    rv = ogs_app_parse_timer_seconds(local, parent, &seconds);
    if (rv != OGS_OK)
        return rv;

    if (seconds <= 0 || seconds > ogs_time_sec(max_duration)) {
        ogs_error("Invalid %s.time.%s.value `%lld` in '%s': "
                "expected an integer from 1 to %lld seconds",
                local, ogs_yaml_iter_key(parent), (long long)seconds,
                ogs_app()->file, (long long)ogs_time_sec(max_duration));
        return OGS_ERROR;
    }

    *duration = ogs_time_from_sec(seconds);
    return OGS_OK;
}

int ogs_app_parse_sockopt_config(
        ogs_yaml_iter_t *parent, ogs_sockopt_t *option)
{
    ogs_yaml_iter_t sockopt_iter;

    ogs_assert(parent);
    ogs_assert(option);

    ogs_sockopt_init(option);

    ogs_yaml_iter_recurse(parent, &sockopt_iter);
    while (ogs_yaml_iter_next(&sockopt_iter)) {
        const char *sockopt_key = ogs_yaml_iter_key(&sockopt_iter);
        if (!sockopt_key) {
            ogs_error("Invalid socket option key");
            return OGS_ERROR;
        }

        if (!strcmp(sockopt_key, "sctp")) {
            ogs_yaml_iter_t sctp_iter;
            ogs_yaml_iter_recurse(&sockopt_iter, &sctp_iter);

            while (ogs_yaml_iter_next(&sctp_iter)) {
                const char *sctp_key = ogs_yaml_iter_key(&sctp_iter);
                if (!sctp_key) {
                    ogs_error("Invalid key in option.sctp");
                    return OGS_ERROR;
                }
                if (!strcmp(sctp_key, "spp_hbinterval")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.spp_hbinterval = atoi(v);
                } else if (!strcmp(sctp_key, "spp_sackdelay")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.spp_sackdelay = atoi(v);
                } else if (!strcmp(sctp_key, "srto_initial")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.srto_initial = atoi(v);
                } else if (!strcmp(sctp_key, "srto_min")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.srto_min = atoi(v);
                } else if (!strcmp(sctp_key, "srto_max")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.srto_max = atoi(v);
                } else if (!strcmp(sctp_key, "sinit_num_ostreams")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.sinit_num_ostreams = atoi(v);
                } else if (!strcmp(sctp_key, "sinit_max_instreams")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.sinit_max_instreams = atoi(v);
                } else if (!strcmp(sctp_key, "sinit_max_attempts")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.sinit_max_attempts = atoi(v);
                } else if (!strcmp(sctp_key, "sinit_max_init_timeo")) {
                    const char *v = ogs_yaml_iter_value(&sctp_iter);
                    if (!v) {
                        ogs_error("Cannot read option.sctp.%s", sctp_key);
                        return OGS_ERROR;
                    }
                    option->sctp.sinit_max_init_timeo = atoi(v);
                } else {
                    ogs_error("unknown key `%s`", sctp_key);
                    return OGS_ERROR;
                }
            }
        } else if (!strcmp(sockopt_key, "sctp_nodelay")) {
            int enabled = ogs_yaml_iter_bool(&sockopt_iter);
            if (enabled == OGS_ERROR) {
                ogs_error("Cannot read option.sctp_nodelay");
                return OGS_ERROR;
            }
            option->sctp_nodelay = enabled;
        } else if (!strcmp(sockopt_key, "tcp_nodelay")) {
            int enabled = ogs_yaml_iter_bool(&sockopt_iter);
            if (enabled == OGS_ERROR) {
                ogs_error("Cannot read option.tcp_nodelay");
                return OGS_ERROR;
            }
            option->tcp_nodelay = enabled;

        } else if (!strcmp(sockopt_key, "so_linger")) {
            ogs_yaml_iter_t so_linger_iter;
            ogs_yaml_iter_recurse(&sockopt_iter, &so_linger_iter);

            while (ogs_yaml_iter_next(&so_linger_iter)) {
                const char *so_linger_key = ogs_yaml_iter_key(&so_linger_iter);
                if (!so_linger_key) {
                    ogs_error("Invalid key in option.so_linger");
                    return OGS_ERROR;
                }
                if (!strcmp(so_linger_key, "l_onoff")) {
                    int enabled = ogs_yaml_iter_bool(&so_linger_iter);
                    if (enabled == OGS_ERROR) {
                        ogs_error("Cannot read option.so_linger.l_onoff");
                        return OGS_ERROR;
                    }
                    option->so_linger.l_onoff = enabled;
                } else if (!strcmp(so_linger_key, "l_linger")) {
                    const char *v = ogs_yaml_iter_value(&so_linger_iter);
                    if (!v) {
                        ogs_error("Cannot read option.so_linger.l_linger");
                        return OGS_ERROR;
                    }
                    option->so_linger.l_linger = atoi(v);
                } else {
                    ogs_error("unknown key `%s`", so_linger_key);
                    return OGS_ERROR;
                }
            }

        } else if (!strcmp(sockopt_key, "so_bindtodevice")) {
            option->so_bindtodevice = ogs_yaml_iter_value(&sockopt_iter);
            if (!option->so_bindtodevice) {
                ogs_error("Cannot read option.so_bindtodevice");
                return OGS_ERROR;
            }

        } else {
            ogs_error("unknown key `%s`", sockopt_key);
            return OGS_ERROR;
        }
    }

    return OGS_OK;
}

/*----------------------------------------------------------------------
 * Function: ogs_app_parse_supi_range_conf
 *
 *   Parse the supi_range configuration from a YAML iterator.
 *
 *   The expected YAML format is:
 *
 *     supi_range:
 *       - 999700000000001-999700000099999
 *       - 310789000000005-310789000000888
 *
 *   Both start and end must be provided.
 *
 * Returns:
 *   OGS_OK on success, OGS_ERROR on failure.
 *----------------------------------------------------------------------*/
int ogs_app_parse_supi_range_conf(
        ogs_yaml_iter_t *parent, ogs_supi_range_t *supi_range)
{
    ogs_yaml_iter_t range_iter;

    ogs_assert(parent);
    ogs_assert(supi_range);

    memset(supi_range, 0, sizeof(ogs_supi_range_t));

    if (ogs_yaml_iter_recurse_values(parent, &range_iter) != OGS_OK) {
        ogs_error("Cannot read supi_range");
        return OGS_ERROR;
    }

    do {
        char *v = NULL;
        char *start_str = NULL, *end_str = NULL;

        if (ogs_yaml_iter_type(&range_iter) == YAML_SEQUENCE_NODE) {
            if (!ogs_yaml_iter_next(&range_iter))
                break;
        }

        v = (char *)ogs_yaml_iter_value(&range_iter);

        if (v) {
            if (supi_range->num >= OGS_MAX_NUM_OF_SUPI_RANGE) {
                ogs_error("Too many entries in supi_range, up to %d",
                        OGS_MAX_NUM_OF_SUPI_RANGE);
                return OGS_ERROR;
            }

            /* Split the string on '-' */
            start_str = strsep(&v, "-");
            if (start_str == NULL || strlen(start_str) == 0) {
                ogs_error("Invalid supi_range starter bound: %s", v);
                return OGS_ERROR;
            }

            end_str = v;
            if (end_str == NULL || strlen(end_str) == 0) {
                ogs_error("Invalid supi_range upper bound: %s", v);
                return OGS_ERROR;
            }

            if (ogs_uint64_from_string_decimal(
                        &supi_range->start[supi_range->num],
                        start_str) == false) {
                ogs_error("Invalid supi_range starter bound: %s", start_str);
                return OGS_ERROR;
            }
            if (ogs_uint64_from_string_decimal(
                        &supi_range->end[supi_range->num],
                        end_str) == false) {
                ogs_error("Invalid supi_range upper bound: %s", end_str);
                return OGS_ERROR;
            }

            supi_range->num++;
        }

    } while (ogs_yaml_iter_type(&range_iter) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

static int parse_br_conf(ogs_yaml_iter_t *parent, ogs_bitrate_t *br)
{
    ogs_yaml_iter_t br_iter;

    ogs_assert(parent);
    ogs_assert(br);

    ogs_yaml_iter_recurse(parent, &br_iter);

    while (ogs_yaml_iter_next(&br_iter)) {
        const char *br_key = ogs_yaml_iter_key(&br_iter);
        if (!br_key) {
            ogs_error("Invalid bit rate key");
            return OGS_ERROR;
        }
        if (!strcmp(br_key, OGS_DOWNLINK_STRING)) {
            uint8_t unit = 0;
            int n;

            ogs_yaml_iter_t downlink_iter;
            ogs_yaml_iter_recurse(&br_iter, &downlink_iter);

            while (ogs_yaml_iter_next(&downlink_iter)) {
                const char *downlink_key =
                    ogs_yaml_iter_key(&downlink_iter);
                if (!downlink_key) {
                    ogs_error("Invalid downlink bit rate key");
                    return OGS_ERROR;
                }
                if (!strcmp(downlink_key, OGS_VALUE_STRING)) {
                    const char *v = ogs_yaml_iter_value(&downlink_iter);
                    if (!v) {
                        ogs_error("Cannot read downlink.value");
                        return OGS_ERROR;
                    }
                    br->downlink = atoi(v);
                } else if (!strcmp(downlink_key, OGS_UNIT_STRING)) {
                    const char *v = ogs_yaml_iter_value(&downlink_iter);
                    if (!v) {
                        ogs_error("Cannot read downlink.unit");
                        return OGS_ERROR;
                    }
                    unit = atoi(v);
                    if (unit > 4) {
                        ogs_error("Unknown Unit [%d]", unit);
                        return OGS_ERROR;
                    }
                } else
                    ogs_warn("unknown key `%s`", downlink_key);
            }

            for (n = 0; n < unit; n++)
                br->downlink *= 1000;
        } else if (!strcmp(br_key, OGS_UPLINK_STRING)) {
            uint8_t unit = 0;
            int n;

            ogs_yaml_iter_t uplink_iter;
            ogs_yaml_iter_recurse(&br_iter, &uplink_iter);

            while (ogs_yaml_iter_next(&uplink_iter)) {
                const char *uplink_key =
                    ogs_yaml_iter_key(&uplink_iter);
                if (!uplink_key) {
                    ogs_error("Invalid uplink bit rate key");
                    return OGS_ERROR;
                }
                if (!strcmp(uplink_key, OGS_VALUE_STRING)) {
                    const char *v = ogs_yaml_iter_value(&uplink_iter);
                    if (!v) {
                        ogs_error("Cannot read uplink.value");
                        return OGS_ERROR;
                    }
                    br->uplink = atoi(v);
                } else if (!strcmp(uplink_key, OGS_UNIT_STRING)) {
                    const char *v = ogs_yaml_iter_value(&uplink_iter);
                    if (!v) {
                        ogs_error("Cannot read uplink.unit");
                        return OGS_ERROR;
                    }
                    unit = atoi(v);
                    if (unit > 4) {
                        ogs_error("Unknown Unit [%d]", unit);
                        return OGS_ERROR;
                    }
                } else
                    ogs_warn("unknown key `%s`", uplink_key);
            }

            for (n = 0; n < unit; n++)
                br->uplink *= 1000;
        } else
            ogs_warn("unknown key `%s`", br_key);
    }

    return OGS_OK;
}

static int parse_qos_conf(ogs_yaml_iter_t *parent, ogs_qos_t *qos)
{
    int rv;
    ogs_yaml_iter_t qos_iter;

    ogs_assert(parent);
    ogs_assert(qos);

    ogs_yaml_iter_recurse(parent, &qos_iter);
    while (ogs_yaml_iter_next(&qos_iter)) {
        const char *qos_key = ogs_yaml_iter_key(&qos_iter);
        if (!qos_key) {
            ogs_error("Invalid key in qos");
            return OGS_ERROR;
        }
        if (!strcmp(qos_key, OGS_INDEX_STRING)) {
            const char *v = ogs_yaml_iter_value(&qos_iter);
            uint8_t index;

            if (!v) {
                ogs_error("Cannot read qos.%s", qos_key);
                return OGS_ERROR;
            }
            index = atoi(v);
            if (index == 1 || index == 2 || index == 3 || index == 4 ||
                index == 65 || index == 66 || index == 67 || index == 75 ||
                index == 71 || index == 72 || index == 73 || index == 74 ||
                index == 76 || index == 5 || index == 6 || index == 7 ||
                index == 8 || index == 9 || index == 69 || index == 70 ||
                index == 79 || index == 80 || index == 82 || index == 83 ||
                index == 84 || index == 85 || index == 86)
                qos->index = index;
            else {
                ogs_error("Unknown QCI [%d]", index);
                return OGS_ERROR;
            }
        } else if (!strcmp(qos_key, OGS_ARP_STRING)) {
            ogs_yaml_iter_t arp_iter;
            ogs_yaml_iter_recurse(&qos_iter, &arp_iter);
            while (ogs_yaml_iter_next(&arp_iter)) {
                const char *arp_key = ogs_yaml_iter_key(&arp_iter);
                if (!arp_key) {
                    ogs_error("Invalid key in qos.arp");
                    return OGS_ERROR;
                }
                if (!strcmp(arp_key, OGS_PRIORITY_LEVEL_STRING)) {
                    const char *v = ogs_yaml_iter_value(&arp_iter);
                    uint8_t priority_level;

                    if (!v) {
                        ogs_error("Cannot read qos.arp.%s", arp_key);
                        return OGS_ERROR;
                    }
                    priority_level = atoi(v);
                    if (priority_level >= 1 && priority_level <= 15)
                        qos->arp.priority_level = priority_level;
                    else {
                        ogs_error("Unknown Priority Level [%d]",
                                priority_level);
                        return OGS_ERROR;
                    }
                } else if (!strcmp(arp_key,
                            OGS_PRE_EMPTION_CAPABILITY_STRING)) {
                    const char *v = ogs_yaml_iter_value(&arp_iter);
                    uint8_t pre_emption_capability;

                    if (!v) {
                        ogs_error("Cannot read qos.arp.%s", arp_key);
                        return OGS_ERROR;
                    }
                    pre_emption_capability = atoi(v);
                    if (pre_emption_capability ==
                            OGS_5GC_PRE_EMPTION_DISABLED ||
                        pre_emption_capability ==
                        OGS_5GC_PRE_EMPTION_ENABLED)
                        qos->arp.pre_emption_capability =
                            pre_emption_capability;
                    else {
                        ogs_error("Unknown Preemption Capability [%d]",
                                pre_emption_capability);
                        return OGS_ERROR;
                    }
                } else if (!strcmp(arp_key,
                            OGS_PRE_EMPTION_VULNERABILITY_STRING)) {
                    const char *v = ogs_yaml_iter_value(&arp_iter);
                    uint8_t pre_emption_vulnerability;

                    if (!v) {
                        ogs_error("Cannot read qos.arp.%s", arp_key);
                        return OGS_ERROR;
                    }
                    pre_emption_vulnerability = atoi(v);
                    if (pre_emption_vulnerability ==
                            OGS_5GC_PRE_EMPTION_DISABLED ||
                        pre_emption_vulnerability ==
                        OGS_5GC_PRE_EMPTION_ENABLED)
                        qos->arp.pre_emption_vulnerability =
                            pre_emption_vulnerability;
                    else {
                        ogs_error("Unknown Preemption Vulnerablility [%d]",
                                pre_emption_vulnerability);
                        return OGS_ERROR;
                    }
                } else
                    ogs_warn("unknown key `%s`", arp_key);
            }
        } else if (!strcmp(qos_key, OGS_MBR_STRING)) {
            rv = parse_br_conf(&qos_iter, &qos->mbr);
            if (rv != OGS_OK) {
                ogs_error("parse_br_conf() failed");
                return rv;
            }
        } else if (!strcmp(qos_key, OGS_GBR_STRING)) {
            rv = parse_br_conf(&qos_iter, &qos->gbr);
            if (rv != OGS_OK) {
                ogs_error("parse_br_conf() failed");
                return rv;
            }
        }
    }

    return OGS_OK;
}

static int session_conf_prepare(ogs_app_slice_conf_t *slice_conf)
{
    ogs_assert(slice_conf);
    return OGS_OK;
}

static int session_conf_validation(ogs_app_slice_conf_t *slice_conf)
{
    int rv, j, k;
    ogs_app_session_conf_t *session_conf = NULL;
    ogs_assert(slice_conf);

    ogs_list_for_each(&slice_conf->sess_list, session_conf) {
        ogs_session_data_t *session_data = &session_conf->data;

        ogs_info("NAME[%s]", session_data->session.name);
        ogs_info("QCI[%d]", session_data->session.qos.index);
        ogs_info("ARP[%d:%d:%d]",
                session_data->session.qos.arp.priority_level,
                session_data->session.qos.arp.pre_emption_capability,
                session_data->session.qos.arp.pre_emption_vulnerability);
        ogs_info("AMBR[Downlink:%lld:Uplink:%lld]",
                (long long)session_data->session.ambr.downlink,
                (long long)session_data->session.ambr.uplink);
        for (j = 0; j < session_data->num_of_pcc_rule; j++) {
            ogs_info("PCC_RULE[%d]", j+1);
            ogs_info("  ID[%s]", session_data->pcc_rule[j].id);
            ogs_info("  NAME[%s]", session_data->pcc_rule[j].name);
            ogs_info("  QCI[%d]", session_data->pcc_rule[j].qos.index);
            ogs_info("  ARP[%d:%d:%d]",
                    session_data->pcc_rule[j].qos.arp.priority_level,
                    session_data->pcc_rule[j].qos.arp.
                    pre_emption_capability,
                    session_data->pcc_rule[j].qos.arp.
                    pre_emption_vulnerability);
            ogs_info("  MBR[Downlink:%lld:Uplink:%lld]",
                    (long long)session_data->pcc_rule[j].qos.mbr.downlink,
                    (long long)session_data->pcc_rule[j].qos.mbr.uplink);
            ogs_info("  GBR[Downlink:%lld:Uplink:%lld]",
                    (long long)session_data->pcc_rule[j].qos.gbr.downlink,
                    (long long)session_data->pcc_rule[j].qos.gbr.uplink);
            ogs_info("  NUM_OF_FLOW [%d]",
                session_data->pcc_rule[j].num_of_flow);

            for (k = 0; k < session_data->pcc_rule[j].num_of_flow; k++) {
                ogs_info("    DIRECTION[%d]",
                        session_data->pcc_rule[j].flow[k].direction);
                ogs_info("    DESCRIPTION[%s]",
                        session_data->pcc_rule[j].flow[k].description);
            }
        }

        rv = ogs_check_br_conf(&session_data->session.ambr);
        if (rv != OGS_OK) {
            ogs_error("check_br_conf(AMBR) failed");
            return rv;
        }
        rv = ogs_check_qos_conf(&session_data->session.qos);
        if (rv != OGS_OK) {
            ogs_error("check_qos_conf(SESS) failed");
            return rv;
        }
    }

    return OGS_OK;
}

int ogs_app_parse_session_conf(
        ogs_yaml_iter_t *parent, ogs_app_slice_conf_t *slice_conf)
{
    int rv;
    ogs_yaml_iter_t session_array, session_iter;

    ogs_assert(parent);
    ogs_assert(slice_conf);

    rv = session_conf_prepare(slice_conf);
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_recurse(parent, &session_array);
    do {
        const char *name = NULL;
        ogs_app_session_conf_t *session_conf = NULL;
        ogs_session_data_t *session_data = NULL;

        OGS_YAML_ARRAY_NEXT(&session_array, &session_iter);
        while (ogs_yaml_iter_next(&session_iter)) {
            const char *session_key = ogs_yaml_iter_key(&session_iter);
            if (!session_key) {
                ogs_error("Invalid key in session");
                return OGS_ERROR;
            }
            if (!strcmp(session_key, OGS_NAME_STRING)) {
                name = (char *)ogs_yaml_iter_value(&session_iter);
                if (!name) {
                    ogs_error("Cannot read session.name");
                    return OGS_ERROR;
                }
            }
        }

        if (name) {
            session_conf = ogs_app_session_conf_add(slice_conf, (char *)name);
            if (!session_conf) {
                ogs_error("ogs_app_session_conf_add() failed [DNN:%s]", name);
                return OGS_ERROR;
            }
        } else {
            ogs_error("No APN/DNN");
            return OGS_ERROR;
        }

        session_data = &session_conf->data;
        OGS_YAML_ARRAY_RECURSE(&session_array, &session_iter);
        while (ogs_yaml_iter_next(&session_iter)) {
            const char *session_key = ogs_yaml_iter_key(&session_iter);
            if (!session_key) {
                ogs_error("Invalid key in session");
                return OGS_ERROR;
            }
            if (!strcmp(session_key, OGS_TYPE_STRING)) {
                const char *v = ogs_yaml_iter_value(&session_iter);
                uint8_t session_type;

                if (!v) {
                    ogs_error("Cannot read session.type");
                    return OGS_ERROR;
                }
                session_type = atoi(v);
                if (session_type == OGS_PDU_SESSION_TYPE_IPV4 ||
                    session_type == OGS_PDU_SESSION_TYPE_IPV6 ||
                    session_type == OGS_PDU_SESSION_TYPE_IPV4V6 ||
                    session_type == OGS_PDU_SESSION_TYPE_UNSTRUCTURED ||
                    session_type == OGS_PDU_SESSION_TYPE_ETHERNET)
                    session_data->session.session_type = session_type;
                else {
                    ogs_error("Unknown Session Type [%d]", session_type);
                    return OGS_ERROR;
                }
            } else if (!strcmp(session_key, OGS_AMBR_STRING)) {
                rv = parse_br_conf(&session_iter, &session_data->session.ambr);
                if (rv != OGS_OK) {
                    ogs_error("Cannot parse session.ambr");
                    return rv;
                }
            } else if (!strcmp(session_key, OGS_QOS_STRING)) {
                rv = parse_qos_conf(&session_iter, &session_data->session.qos);
                if (rv != OGS_OK) {
                    ogs_error("parse_qos_conf() failed");
                    return rv;
                }
            } else if (!strcmp(session_key, OGS_PCC_RULE_STRING)) {
                int pcc_rule_index = 0;
                ogs_yaml_iter_t pcc_rule_array, pcc_rule_iter;
                ogs_yaml_iter_recurse(&session_iter, &pcc_rule_array);
                do {
                    ogs_pcc_rule_t *pcc_rule = NULL;

                    OGS_YAML_ARRAY_NEXT(&pcc_rule_array, &pcc_rule_iter);

                    /* Checked after OGS_YAML_ARRAY_NEXT(), which leaves
                     * the loop at the end of the list */
                    if (session_data->num_of_pcc_rule >=
                            OGS_MAX_NUM_OF_PCC_RULE) {
                        ogs_error("Too many PCC rules [DNN:%s], "
                                "up to %d", name, OGS_MAX_NUM_OF_PCC_RULE);
                        return OGS_ERROR;
                    }
                    pcc_rule = &session_data->
                        pcc_rule[session_data->num_of_pcc_rule];
                    while (ogs_yaml_iter_next(&pcc_rule_iter)) {
                        const char *pcc_rule_key =
                            ogs_yaml_iter_key(&pcc_rule_iter);
                        if (!pcc_rule_key) {
                            ogs_error("Invalid key in session.pcc_rule");
                            return OGS_ERROR;
                        }
                        if (!strcmp(pcc_rule_key, OGS_QOS_STRING)) {
                            rv = parse_qos_conf(&pcc_rule_iter, &pcc_rule->qos);
                            if (rv != OGS_OK) {
                                ogs_error("parse_qos_conf() failed");
                                return rv;
                            }
                        } else if (!strcmp(pcc_rule_key, OGS_FLOW_STRING)) {
                            ogs_yaml_iter_t flow_array, flow_iter;
                            ogs_yaml_iter_recurse( &pcc_rule_iter, &flow_array);
                            do {
                                ogs_flow_t *flow = NULL;

                                OGS_YAML_ARRAY_NEXT(&flow_array, &flow_iter);

                                if (pcc_rule->num_of_flow >=
                                        OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE) {
                                    ogs_error("Too many flows in a PCC rule "
                                            "[DNN:%s], up to %d", name,
                                            OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE);
                                    OGS_PCC_RULE_FREE(pcc_rule);
                                    return OGS_ERROR;
                                }
                                flow = &pcc_rule->flow[pcc_rule->num_of_flow];
                                while (ogs_yaml_iter_next(&flow_iter)) {
                                    const char *flow_key =
                                        ogs_yaml_iter_key(&flow_iter);
                                    if (!flow_key) {
                                        ogs_error(
                                            "Invalid key in session.pcc_rule.flow");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(flow_key,
                                                OGS_DIRECTION_STRING)) {
                                        const char *v =
                                            ogs_yaml_iter_value(&flow_iter);
                                        if (!v) {
                                            ogs_error(
                                                "Cannot read session.pcc_rule.flow.%s",
                                                    flow_key);
                                            return OGS_ERROR;
                                        }
                                        uint8_t direction = atoi(v);
                                        if (direction ==
                                                OGS_FLOW_DOWNLINK_ONLY ||
                                            direction ==
                                            OGS_FLOW_UPLINK_ONLY)
                                            flow->direction = direction;
                                        else {
                                            ogs_error(
                                                "Unknown Direction [%d]",
                                                direction);
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(flow_key,
                                        OGS_DESCRIPTION_STRING)) {
                                        const char *v =
                                            (char *)ogs_yaml_iter_value(
                                                    &flow_iter);
                                        if (!v) {
                                            ogs_error(
                                                "Cannot read session.pcc_rule.flow.%s",
                                                    flow_key);
                                            return OGS_ERROR;
                                        }
                                        flow->description = ogs_strdup(v);
                                        ogs_assert(flow->description);
                                    }
                                }

                                if (flow->direction && flow->description)
                                    pcc_rule->num_of_flow++;
                                else {
                                    /* Clear the slot so the next flow
                                     * does not inherit this one's keys */
                                    if (flow->description)
                                        ogs_free(flow->description);
                                    memset(flow, 0, sizeof(*flow));
                                }

                            } while (ogs_yaml_iter_type(&flow_array) ==
                                    YAML_SEQUENCE_NODE);

                        } else
                            ogs_warn("unknown key `%s`", pcc_rule_key);
                    }

                    if (pcc_rule->qos.index &&
                        pcc_rule->qos.arp.priority_level &&
                        pcc_rule->qos.arp.pre_emption_capability &&
                        pcc_rule->qos.arp.pre_emption_vulnerability) {

                        /* EPC: Charing-Rule-Name */
                        ogs_assert(!pcc_rule->name);
                        pcc_rule->name = ogs_msprintf("%s-g%d",
                                session_data->session.name, pcc_rule_index+1);
                        ogs_assert(pcc_rule->name);

                        /* 5GC: PCC-Rule-Id */
                        ogs_assert(!pcc_rule->id);
                        pcc_rule->id = ogs_msprintf("%s-n%d",
                                session_data->session.name, pcc_rule_index+1);
                        ogs_assert(pcc_rule->id);

                        pcc_rule->precedence = pcc_rule_index+1;
                        pcc_rule_index++;

                        session_data->num_of_pcc_rule++;
                    } else {
                        ogs_warn("Mandatory is MISSING - "
                                "QCI[%d], ARP[%d:%d:%d]",
                            pcc_rule->qos.index,
                            pcc_rule->qos.arp.priority_level,
                            pcc_rule->qos.arp.
                            pre_emption_capability,
                            pcc_rule->qos.arp.
                            pre_emption_vulnerability);
                        /* The next rule reuses this slot: drop the flows
                         * and QoS parsed for the skipped rule */
                        OGS_PCC_RULE_FREE(pcc_rule);
                    }

                } while (ogs_yaml_iter_type(&pcc_rule_array) ==
                        YAML_SEQUENCE_NODE);
            }
        }

    } while (ogs_yaml_iter_type(&session_array) == YAML_SEQUENCE_NODE);

    rv = session_conf_validation(slice_conf);
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

static int parse_slice_conf(
        ogs_yaml_iter_t *parent, ogs_app_policy_conf_t *policy_conf)
{
    int rv;
    ogs_yaml_iter_t slice_array, slice_iter;

    ogs_assert(parent);
    ogs_assert(policy_conf);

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
                ogs_error("Invalid key in policy.slice");
                return OGS_ERROR;
            }
            if (!strcmp(slice_key, OGS_SST_STRING)) {
                const char *v = ogs_yaml_iter_value(&slice_iter);
                if (!v) {
                    ogs_error("Cannot read policy.slice.sst");
                    return OGS_ERROR;
                }
                sst_presence = true;
                s_nssai.sst = atoi(v);
            } else if (!strcmp(slice_key, OGS_SD_STRING)) {
                const char *v = ogs_yaml_iter_value(&slice_iter);
                if (!v) {
                    ogs_error("Cannot read policy.slice.sd");
                    return OGS_ERROR;
                }
                s_nssai.sd.v = ogs_s_nssai_sd_from_string(v).v;
            } else if (!strcmp(slice_key, OGS_DEFAULT_INDICATOR_STRING)) {
                int enabled = ogs_yaml_iter_bool(&slice_iter);
                if (enabled == OGS_ERROR) {
                    ogs_error("Cannot read policy.slice.default_indicator");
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
                ogs_error("Invalid key in policy.slice");
                return OGS_ERROR;
            }
            if (!strcmp(slice_key, OGS_SESSION_STRING)) {
                rv = ogs_app_parse_session_conf(&slice_iter, slice_conf);
                if (rv != OGS_OK) {
                    ogs_error("ogs_app_parse_session_conf() failed");
                    return rv;
                }
            }
        }

    } while (ogs_yaml_iter_type(&slice_array) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

int ogs_app_parse_policy_conf(ogs_yaml_iter_t *parent)
{
    int rv;
    ogs_yaml_iter_t policy_array, policy_iter;

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &policy_array);
    do {
        const char *mnc = NULL, *mcc = NULL;
        bool plmn_id_presence = false;
        ogs_app_policy_conf_t *policy_conf = NULL;
        ogs_supi_range_t supi_range;

        memset(&supi_range, 0, sizeof(ogs_supi_range_t));

        OGS_YAML_ARRAY_NEXT(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in policy");
                return OGS_ERROR;
            }
            if (!strcmp(policy_key, "plmn_id")) {
                ogs_yaml_iter_t plmn_id_iter;

                plmn_id_presence = true;

                ogs_yaml_iter_recurse(&policy_iter, &plmn_id_iter);
                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                    const char *id_key = ogs_yaml_iter_key(&plmn_id_iter);
                    if (!id_key) {
                        ogs_error("Invalid key in policy.plmn_id");
                        return OGS_ERROR;
                    }
                    if (!strcmp(id_key, "mcc")) {
                        mcc = ogs_yaml_iter_value(&plmn_id_iter);
                        if (!mcc) {
                            ogs_error("Cannot read policy.plmn_id.mcc");
                            return OGS_ERROR;
                        }
                    } else if (!strcmp(id_key, "mnc")) {
                        mnc = ogs_yaml_iter_value(&plmn_id_iter);
                        if (!mnc) {
                            ogs_error("Cannot read policy.plmn_id.mnc");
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

        /* Without this check, a policy that also has a supi_range would lose
         * its PLMN condition and apply to every PLMN. A key without a value
         * is read as an empty string. */
        if (plmn_id_presence && (!mcc || !mcc[0] || !mnc || !mnc[0])) {
            ogs_error("policy.plmn_id needs both mcc and mnc");
            return OGS_ERROR;
        }

        if (supi_range.num || plmn_id_presence) {
            ogs_plmn_id_t plmn_id;
            if (plmn_id_presence)
                ogs_plmn_id_build(&plmn_id, atoi(mcc), atoi(mnc), strlen(mnc));
            policy_conf = ogs_app_policy_conf_add(
                    supi_range.num ? &supi_range : NULL,
                    plmn_id_presence ? &plmn_id : NULL);
            if (!policy_conf) {
                ogs_error("ogs_app_policy_conf_add() failed "
                        "[supi_range.num:%d] [MCC:%s, MNC:%s]",
                        supi_range.num, mcc ? mcc : "none", mnc ? mnc : "none");
                return OGS_ERROR;
            }
        } else {
            ogs_error("No supi_range or plmn_id in policy");
            return OGS_ERROR;
        }

        OGS_YAML_ARRAY_RECURSE(&policy_array, &policy_iter);
        while (ogs_yaml_iter_next(&policy_iter)) {
            const char *policy_key = ogs_yaml_iter_key(&policy_iter);
            if (!policy_key) {
                ogs_error("Invalid key in policy");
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

    rv = ogs_app_check_policy_conf();
    if (rv != OGS_OK) {
        ogs_error("ogs_app_check_policy_conf() failed");
        return rv;
    }

    return OGS_OK;
}

static void qos_profile_remove_all(void)
{
    int i;

    for (i = 0; i < local_conf.num_of_qos_profile; i++) {
        if (local_conf.qos_profile[i].reference)
            ogs_free(local_conf.qos_profile[i].reference);
    }

    memset(local_conf.qos_profile, 0, sizeof(local_conf.qos_profile));
    local_conf.num_of_qos_profile = 0;
}

static ogs_app_media_type_e media_type_from_string(const char *string)
{
    ogs_assert(string);

    if (!strcmp(string, "audio"))
        return OGS_APP_MEDIA_TYPE_AUDIO;
    if (!strcmp(string, "video"))
        return OGS_APP_MEDIA_TYPE_VIDEO;
    if (!strcmp(string, "control"))
        return OGS_APP_MEDIA_TYPE_CONTROL;
    if (!strcmp(string, "application"))
        return OGS_APP_MEDIA_TYPE_APPLICATION;

    return OGS_APP_MEDIA_TYPE_NONE;
}

const ogs_app_qos_profile_t *ogs_app_qos_profile_find_by_reference(
        const char *reference)
{
    int i;

    ogs_assert(reference);

    for (i = 0; i < local_conf.num_of_qos_profile; i++) {
        if (local_conf.qos_profile[i].reference &&
            !strcmp(local_conf.qos_profile[i].reference, reference))
            return &local_conf.qos_profile[i];
    }

    return NULL;
}

static const ogs_app_qos_profile_t *qos_profile_find_by_media_type(
        ogs_app_media_type_e media_type)
{
    int i;

    ogs_assert(media_type != OGS_APP_MEDIA_TYPE_NONE);

    for (i = 0; i < local_conf.num_of_qos_profile; i++) {
        if (local_conf.qos_profile[i].media_type == media_type)
            return &local_conf.qos_profile[i];
    }

    return NULL;
}

int ogs_app_qos_candidates_from_media_type(
        ogs_app_media_type_e media_type, uint8_t *qos_index)
{
    const ogs_app_qos_profile_t *qos_profile = NULL;

    ogs_assert(qos_index);

    qos_profile = qos_profile_find_by_media_type(media_type);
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
    case OGS_APP_MEDIA_TYPE_AUDIO:
        qos_index[0] = OGS_QOS_INDEX_1;
        return 1;
    case OGS_APP_MEDIA_TYPE_VIDEO:
        qos_index[0] = OGS_QOS_INDEX_2;
        return 1;
    case OGS_APP_MEDIA_TYPE_CONTROL:
        qos_index[0] = OGS_QOS_INDEX_5;
        return 1;
    case OGS_APP_MEDIA_TYPE_APPLICATION:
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

int ogs_app_parse_qos_profiles_conf(ogs_yaml_iter_t *parent)
{
    ogs_yaml_iter_t profile_array, profile_iter;

    ogs_assert(parent);

    ogs_yaml_iter_recurse(parent, &profile_array);
    do {
        const char *reference = NULL;
        const char *media_type_string = NULL;
        const char *qos_index_string = NULL;
        const char *name = NULL; /* Identifies the entry in the logs */
        ogs_app_media_type_e media_type = OGS_APP_MEDIA_TYPE_NONE;
        ogs_app_qos_profile_t *qos_profile = NULL;
        char *end = NULL;
        long qos_index = 0;

        OGS_YAML_ARRAY_NEXT(&profile_array, &profile_iter);
        while (ogs_yaml_iter_next(&profile_iter)) {
            const char *profile_key = ogs_yaml_iter_key(&profile_iter);
            if (!profile_key) {
                ogs_error("Invalid key in qos_profiles");
                return OGS_ERROR;
            }

            if (!strcmp(profile_key, "reference")) {
                reference = ogs_yaml_iter_value(&profile_iter);
                if (!reference) {
                    ogs_error("Cannot read qos_profiles.reference");
                    return OGS_ERROR;
                }
            } else if (!strcmp(profile_key, "media_type")) {
                media_type_string = ogs_yaml_iter_value(&profile_iter);
                if (!media_type_string) {
                    ogs_error("Cannot read qos_profiles.media_type");
                    return OGS_ERROR;
                }
            } else if (!strcmp(profile_key, "qos_index")) {
                qos_index_string = ogs_yaml_iter_value(&profile_iter);
                if (!qos_index_string) {
                    ogs_error("Cannot read qos_profiles.qos_index");
                    return OGS_ERROR;
                }
            } else {
                ogs_warn("unknown qos_profiles key `%s`", profile_key);
            }
        }

        /* A key without a value is read as an empty string */
        if (reference && !reference[0])
            reference = NULL;

        if (!reference && !media_type_string) {
            ogs_warn("Ignore qos_profiles entry "
                    "without reference or media_type");
            goto next;
        }
        name = reference ? reference : media_type_string;

        if (media_type_string) {
            media_type = media_type_from_string(media_type_string);
            if (media_type == OGS_APP_MEDIA_TYPE_NONE) {
                ogs_warn("Ignore qos_profiles[%s] invalid media_type [%s]",
                        name, media_type_string);
                goto next;
            }
        }

        if (!qos_index_string || !qos_index_string[0]) {
            ogs_warn("Ignore qos_profiles[%s] without qos_index", name);
            goto next;
        }

        qos_index = strtol(qos_index_string, &end, 10);
        if (*end || qos_index <= 0 || qos_index > UINT8_MAX) {
            ogs_warn("Ignore qos_profiles[%s] invalid qos_index [%s]",
                    name, qos_index_string);
            goto next;
        }

        if (reference && ogs_app_qos_profile_find_by_reference(reference)) {
            ogs_warn("Ignore duplicate qos_profiles reference [%s]", reference);
            goto next;
        }

        if (media_type != OGS_APP_MEDIA_TYPE_NONE &&
            qos_profile_find_by_media_type(media_type)) {
            ogs_warn("Ignore qos_profiles[%s] duplicate media_type [%s]",
                    name, media_type_string);
            goto next;
        }

        if (local_conf.num_of_qos_profile >= OGS_APP_MAX_NUM_OF_QOS_PROFILE) {
            ogs_warn("Ignore qos_profiles[%s] beyond max [%d]",
                    name, OGS_APP_MAX_NUM_OF_QOS_PROFILE);
            goto next;
        }

        qos_profile = &local_conf.qos_profile[local_conf.num_of_qos_profile];
        if (reference) {
            qos_profile->reference = ogs_strdup(reference);
            if (!qos_profile->reference) {
                ogs_error("No memory for qos_profiles[%s]", reference);
                return OGS_ERROR;
            }
        }
        qos_profile->media_type = media_type;
        qos_profile->qos_index = (uint8_t)qos_index;
        local_conf.num_of_qos_profile++;

next:
        ;
    } while (ogs_yaml_iter_type(&profile_array) == YAML_SEQUENCE_NODE);

    return OGS_OK;
}

int ogs_app_parse_policy_file(void)
{
    int rv;
    ogs_yaml_iter_t root_iter;

    if (!ogs_app()->policy_document)
        return OGS_OK;

    if (ogs_list_count(&local_conf.policy_list)) {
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
            rv = ogs_app_parse_policy_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("Cannot parse policy in '%s'",
                        ogs_app()->policy_file);
                return rv;
            }
        } else if (!strcmp(root_key, "qos_profiles")) {
            if (local_conf.num_of_qos_profile) {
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

ogs_app_policy_conf_t *ogs_app_policy_conf_add(
        ogs_supi_range_t *supi_range, ogs_plmn_id_t *plmn_id)
{
    ogs_app_policy_conf_t *policy_conf = NULL;

    ogs_assert(supi_range || plmn_id);

    ogs_pool_alloc(&policy_conf_pool, &policy_conf);
    if (!policy_conf) {
        ogs_error("Maximum number of policy_conf[%d] reached",
                OGS_MAX_NUM_OF_PLMN);
        return NULL;
    }
    memset(policy_conf, 0, sizeof *policy_conf);

    if (supi_range) {
        int i;

        memcpy(&policy_conf->supi_range, supi_range, sizeof(ogs_supi_range_t));

        ogs_info("SUPI[%d]", policy_conf->supi_range.num);
        for (i = 0; i < policy_conf->supi_range.num; i++)
            ogs_info("    START[%lld]-END[%lld]",
                    (long long)policy_conf->supi_range.start[i],
                    (long long)policy_conf->supi_range.end[i]);

    }
    if (plmn_id) {
        policy_conf->plmn_id_valid = true;
        memcpy(&policy_conf->plmn_id, plmn_id, sizeof(ogs_plmn_id_t));
        ogs_info("PLMN_ID[MCC:%03d.MNC:%03d]",
                ogs_plmn_id_mcc(&policy_conf->plmn_id),
                ogs_plmn_id_mnc(&policy_conf->plmn_id));
    }

    ogs_list_init(&policy_conf->slice_list);

    ogs_list_add(&local_conf.policy_list, policy_conf);

    ogs_info("POLICY config added [%d]",
            ogs_list_count(&local_conf.policy_list));
    return policy_conf;
}

ogs_app_policy_conf_t *ogs_app_policy_conf_find(
        const char *supi, const ogs_plmn_id_t *plmn_id)
{
    ogs_app_policy_conf_t *policy_conf;
    int i;

    char *supi_type = NULL;
    char *supi_id = NULL;
    uint64_t supi_decimal = 0;
    bool supi_decimal_valid;

    ogs_assert(supi);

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

    ogs_list_for_each(&local_conf.policy_list, policy_conf) {
        /* If supi_range is set, check if supi_decimal falls within
         * any of the defined ranges.
         */
        if (policy_conf->supi_range.num > 0) {
            int in_range = 0;

            if (supi_decimal_valid == false)
                continue;

            for (i = 0; i < policy_conf->supi_range.num; i++) {
                if ((supi_decimal >= policy_conf->supi_range.start[i]) &&
                    (supi_decimal <= policy_conf->supi_range.end[i])) {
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
        if (policy_conf->plmn_id_valid &&
            (!plmn_id || memcmp(&policy_conf->plmn_id, plmn_id,
                    sizeof(ogs_plmn_id_t)) != 0)) {
            continue;
        }

        /* Both conditions met; return this policy configuration */
        return policy_conf;
    }

    return NULL;
}
void ogs_app_policy_conf_remove(ogs_app_policy_conf_t *policy_conf)
{
    ogs_assert(policy_conf);

    ogs_list_remove(&local_conf.policy_list, policy_conf);

    ogs_app_slice_conf_remove_all(policy_conf);

    ogs_pool_free(&policy_conf_pool, policy_conf);

    ogs_info("POLICY config removed [%d]",
            ogs_list_count(&local_conf.policy_list));
}
void ogs_app_policy_conf_remove_all(void)
{
    ogs_app_policy_conf_t *policy_conf = NULL, *next_conf = NULL;;

    ogs_list_for_each_safe(&local_conf.policy_list, next_conf, policy_conf)
        ogs_app_policy_conf_remove(policy_conf);
}

ogs_app_slice_conf_t *ogs_app_slice_conf_add(
        ogs_app_policy_conf_t *policy_conf, const ogs_s_nssai_t *s_nssai)
{
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(policy_conf);
    ogs_assert(s_nssai);

    ogs_pool_alloc(&slice_conf_pool, &slice_conf);
    if (!slice_conf) {
        ogs_error("Maximum number of slice_conf[%d] reached",
                OGS_MAX_NUM_OF_SLICE);
        return NULL;
    }
    memset(slice_conf, 0, sizeof *slice_conf);

    slice_conf->data.s_nssai.sst = s_nssai->sst;
    slice_conf->data.s_nssai.sd.v = s_nssai->sd.v;

    ogs_list_init(&slice_conf->sess_list);

    ogs_list_add(&policy_conf->slice_list, slice_conf);

    slice_conf->policy_conf = policy_conf;

    ogs_info("SLICE config added [%d]",
            ogs_list_count(&policy_conf->slice_list));
    return slice_conf;
}

ogs_app_slice_conf_t *ogs_app_slice_conf_find_by_s_nssai(
        ogs_app_policy_conf_t *policy_conf, const ogs_s_nssai_t *s_nssai)
{
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(policy_conf);
    ogs_assert(s_nssai);

    ogs_list_for_each(&policy_conf->slice_list, slice_conf) {
        if (slice_conf->data.s_nssai.sst == s_nssai->sst &&
                slice_conf->data.s_nssai.sd.v == s_nssai->sd.v)
            break;
    }

    return slice_conf;
}
/* The first slice with default_indicator, if there is more than one */
static ogs_app_slice_conf_t *slice_conf_find_default(
        ogs_app_policy_conf_t *policy_conf)
{
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(policy_conf);

    ogs_list_for_each(&policy_conf->slice_list, slice_conf) {
        if (slice_conf->data.default_indicator == true)
            break;
    }

    return slice_conf;
}
void ogs_app_slice_conf_remove(ogs_app_slice_conf_t *slice_conf)
{
    ogs_app_policy_conf_t *policy_conf = NULL;

    ogs_assert(slice_conf);
    policy_conf = slice_conf->policy_conf;
    ogs_assert(policy_conf);

    ogs_list_remove(&policy_conf->slice_list, slice_conf);

    ogs_app_session_conf_remove_all(slice_conf);

    ogs_pool_free(&slice_conf_pool, slice_conf);

    ogs_info("SLICE config removed [%d]",
            ogs_list_count(&policy_conf->slice_list));
}
void ogs_app_slice_conf_remove_all(ogs_app_policy_conf_t *policy_conf)
{
    ogs_app_slice_conf_t *slice_conf = NULL, *next_conf = NULL;;

    ogs_assert(policy_conf);

    ogs_list_for_each_safe(&policy_conf->slice_list, next_conf, slice_conf)
        ogs_app_slice_conf_remove(slice_conf);
}

int ogs_app_check_policy_conf(void)
{
    ogs_app_policy_conf_t *policy_conf = NULL;

    ogs_list_for_each(&ogs_local_conf()->policy_list, policy_conf) {
        ogs_app_slice_conf_t *slice_conf = NULL;
        bool default_indicator = false;

        ogs_list_for_each(&policy_conf->slice_list, slice_conf) {
            if (slice_conf->data.default_indicator == true)
                default_indicator = true;

            if (ogs_list_count(&slice_conf->sess_list) == 0) {
                ogs_error("At least 1 Session is required");
                return OGS_ERROR;
            }
        }

        if (default_indicator == false) {
            ogs_error("At least 1 Default S-NSSAI is required");
            return OGS_ERROR;
        }
    }

    return OGS_OK;
}

ogs_app_session_conf_t *ogs_app_session_conf_add(
        ogs_app_slice_conf_t *slice_conf, const char *name)
{
    ogs_app_session_conf_t *session_conf = NULL;

    ogs_assert(slice_conf);
    ogs_assert(name);

    ogs_pool_alloc(&session_conf_pool, &session_conf);
    if (!session_conf) {
        ogs_error("Maximum number of session_conf[%d] reached",
                OGS_MAX_NUM_OF_SLICE*OGS_MAX_NUM_OF_SESS);
        return NULL;
    }
    memset(session_conf, 0, sizeof *session_conf);

    session_conf->data.session.name = ogs_strdup(name);
    if (!session_conf->data.session.name) {
        ogs_error("No memory for DNN[%s]", name);
        ogs_pool_free(&session_conf_pool, session_conf);
        return NULL;
    }

    ogs_list_add(&slice_conf->sess_list, session_conf);

    session_conf->slice_conf = slice_conf;

    ogs_info("SESSION config added [%d]",
            ogs_list_count(&slice_conf->sess_list));

    return session_conf;
}
ogs_app_session_conf_t *ogs_app_session_conf_find_by_dnn(
        ogs_app_slice_conf_t *slice_conf, const char *name)
{
    ogs_app_session_conf_t *session_conf = NULL;

    ogs_assert(slice_conf);
    ogs_assert(name);

    ogs_list_for_each(&slice_conf->sess_list, session_conf) {
        ogs_assert(session_conf->data.session.name);
        if (strcmp(session_conf->data.session.name, name) == 0)
            break;
    }

    return session_conf;
}
void ogs_app_session_conf_remove(ogs_app_session_conf_t *session_conf)
{
    ogs_app_slice_conf_t *slice_conf = NULL;

    ogs_assert(session_conf);
    slice_conf = session_conf->slice_conf;
    ogs_assert(slice_conf);

    ogs_list_remove(&slice_conf->sess_list, session_conf);

    OGS_SESSION_DATA_FREE(&session_conf->data);

    ogs_pool_free(&session_conf_pool, session_conf);

    ogs_info("SESSION config removed [%d]",
            ogs_list_count(&slice_conf->sess_list));
}
void ogs_app_session_conf_remove_all(ogs_app_slice_conf_t *slice_conf)
{
    ogs_app_session_conf_t *session_conf = NULL, *next_conf = NULL;;

    ogs_assert(slice_conf);

    ogs_list_for_each_safe(&slice_conf->sess_list, next_conf, session_conf)
        ogs_app_session_conf_remove(session_conf);
}

int ogs_app_config_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data)
{
    ogs_app_policy_conf_t *policy_conf = NULL;
    ogs_app_slice_conf_t *slice_conf = NULL;
    ogs_app_session_conf_t *session_conf = NULL;

    ogs_assert(supi);
    ogs_assert(dnn);
    ogs_assert(session_data);

    policy_conf = ogs_app_policy_conf_find(supi, plmn_id);
    if (!policy_conf) {
        if (plmn_id)
            ogs_error("No POLICY [SUPI:%s] [MCC:%03d,MNC:%03d]",
                    supi, ogs_plmn_id_mcc(plmn_id), ogs_plmn_id_mnc(plmn_id));
        else
            ogs_error("No POLICY [SUPI:%s]", supi);

        return OGS_ERROR;
    }

    if (s_nssai) {
        slice_conf = ogs_app_slice_conf_find_by_s_nssai(policy_conf, s_nssai);
        if (!slice_conf) {
            ogs_error("No SLICE [SST:%d, SD:0x%x]",
                    s_nssai->sst, s_nssai->sd.v);
            return OGS_ERROR;
        }
    } else {
        /* EPC has no S-NSSAI. pcrf.policy makes one default slice, but
         * policy_file can have other slices before the default one. */
        slice_conf = slice_conf_find_default(policy_conf);
        if (!slice_conf) {
            ogs_error("No default SLICE for EPC");
            return OGS_ERROR;
        }
    }
    session_conf = ogs_app_session_conf_find_by_dnn(slice_conf, dnn);
    if (!session_conf) {
        ogs_error("No SESSION [%s]", dnn);
        return OGS_ERROR;
    }

    OGS_STORE_SESSION_DATA(session_data, &session_conf->data);

    return OGS_OK;
}
