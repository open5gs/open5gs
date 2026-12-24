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

static int initialized = 0;

int ogs_app_config_init(void)
{
    ogs_assert(initialized == 0);

    memset(&global_conf, 0, sizeof(ogs_app_global_conf_t));
    memset(&local_conf, 0, sizeof(ogs_app_local_conf_t));

    initialized = 1;

    return OGS_OK;
}

void ogs_app_config_final(void)
{
    ogs_assert(initialized == 1);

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
