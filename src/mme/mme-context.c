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

#include "ogs-sctp.h"

#include "mme-context.h"
#include "mme-event.h"
#include "mme-timer.h"
#include "nas-path.h"
#include "s1ap-path.h"
#include "s1ap-handler.h"
#include "mme-sm.h"
#include "mme-gtp-path.h"
#include "mme-dns.h"
#include "sbcap-path.h"

static mme_context_t self;
static ogs_diam_config_t g_diam_conf;

int __mme_log_domain;
int __emm_log_domain;
int __esm_log_domain;

static OGS_POOL(mme_sgsn_route_pool, mme_sgsn_route_t);
static OGS_POOL(mme_sgsn_pool, mme_sgsn_t);
static OGS_POOL(mme_sgw_pool, mme_sgw_t);
static OGS_POOL(mme_pgw_pool, mme_pgw_t);
static OGS_POOL(mme_vlr_pool, mme_vlr_t);
static OGS_POOL(mme_sbc_pool, mme_sbcap_t);
static OGS_POOL(mme_csmap_pool, mme_csmap_t);
static OGS_POOL(mme_hssmap_pool, mme_hssmap_t);

static OGS_POOL(mme_enb_pool, mme_enb_t);
static OGS_POOL(mme_ue_pool, mme_ue_t);
static OGS_POOL(mme_s11_teid_pool, ogs_pool_id_t);
static OGS_POOL(mme_gn_teid_pool, ogs_pool_id_t);
static OGS_POOL(enb_ue_pool, enb_ue_t);
static OGS_POOL(sgw_ue_pool, sgw_ue_t);
static OGS_POOL(mme_sess_pool, mme_sess_t);
static OGS_POOL(mme_bearer_pool, mme_bearer_t);
static OGS_POOL(mme_emerg_pool, mme_emerg_t);

static OGS_POOL(m_tmsi_pool, mme_m_tmsi_t);

static int context_initialized = 0;

static int num_of_enb_ue = 0;
static int num_of_mme_sess = 0;

static void stats_add_enb_ue(void);
static void stats_remove_enb_ue(void);
static void stats_add_mme_session(void);
static void stats_remove_mme_session(void);

static bool compare_ue_info(mme_sgw_t *node, enb_ue_t *enb_ue);
static mme_sgw_t *selected_sgw_node(mme_sgw_t *current, enb_ue_t *enb_ue);
static mme_sgw_t *changed_sgw_node(mme_sgw_t *current, enb_ue_t *enb_ue);

void mme_context_init(void)
{
    ogs_assert(context_initialized == 0);

    /* Initial FreeDiameter Config */
    memset(&g_diam_conf, 0, sizeof(ogs_diam_config_t));

    /* Initialize MME context */
    memset(&self, 0, sizeof(mme_context_t));
    self.diam_config = &g_diam_conf;

    ogs_log_install_domain(&__ogs_sctp_domain, "sctp", ogs_core()->log.level);
    ogs_log_install_domain(&__ogs_s1ap_domain, "s1ap", ogs_core()->log.level);
    ogs_log_install_domain(&__ogs_sbcap_domain, "sbcap", ogs_core()->log.level);
    ogs_log_install_domain(&__ogs_nas_domain, "nas", ogs_core()->log.level);
    ogs_log_install_domain(&__ogs_diam_domain, "diam", ogs_core()->log.level);
    ogs_log_install_domain(&__mme_log_domain, "mme", ogs_core()->log.level);
    ogs_log_install_domain(&__emm_log_domain, "emm", ogs_core()->log.level);
    ogs_log_install_domain(&__esm_log_domain, "esm", ogs_core()->log.level);

    ogs_list_init(&self.s1ap_list);
    ogs_list_init(&self.s1ap_list6);

    ogs_list_init(&self.sgsn_list);
    ogs_list_init(&self.sgw_list);
    ogs_list_init(&self.pgw_list);
    ogs_list_init(&self.enb_list);
    ogs_list_init(&self.vlr_list);
    ogs_list_init(&self.sbcap_list);
    ogs_list_init(&self.csmap_list);
    ogs_list_init(&self.hssmap_list);
    ogs_list_init(&self.emerg_list);

    ogs_pool_init(&mme_sgsn_route_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_sgsn_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_sgw_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_pgw_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_vlr_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_sbc_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_csmap_pool, ogs_app()->pool.csmap);
    ogs_pool_init(&mme_hssmap_pool, ogs_app()->pool.nf);
    ogs_pool_init(&mme_emerg_pool, ogs_app()->pool.emerg);

    /* Allocate TWICE the pool to check if maximum number of eNBs is reached */
    ogs_pool_init(&mme_enb_pool, ogs_global_conf()->max.peer*2);

    ogs_pool_init(&mme_ue_pool, ogs_global_conf()->max.ue);
    ogs_pool_init(&mme_s11_teid_pool, ogs_global_conf()->max.ue);
    ogs_pool_random_id_generate(&mme_s11_teid_pool);
    ogs_pool_init(&mme_gn_teid_pool, ogs_global_conf()->max.ue);
    ogs_pool_random_id_generate(&mme_gn_teid_pool);

    ogs_pool_init(&enb_ue_pool, ogs_global_conf()->max.ue);
    ogs_pool_init(&sgw_ue_pool, ogs_global_conf()->max.ue);
    ogs_pool_init(&mme_sess_pool, ogs_app()->pool.sess);
    ogs_pool_init(&mme_bearer_pool, ogs_app()->pool.bearer);
    /* Increase size of TMSI pool (#1827) */
    ogs_pool_init(&m_tmsi_pool, ogs_global_conf()->max.ue*2);
    ogs_pool_random_id_generate(&m_tmsi_pool);
#if 0 /* For debugging : Verify whether there are duplicates of M_TMSI. */
    ogs_pool_assert_if_has_duplicate(&m_tmsi_pool);
#endif

    self.enb_addr_hash = ogs_hash_make();
    ogs_assert(self.enb_addr_hash);
    self.enb_id_hash = ogs_hash_make();
    ogs_assert(self.enb_id_hash);
    self.imsi_ue_hash = ogs_hash_make();
    ogs_assert(self.imsi_ue_hash);
    self.guti_ue_hash = ogs_hash_make();
    ogs_assert(self.guti_ue_hash);
    self.mme_s11_teid_hash = ogs_hash_make();
    ogs_assert(self.mme_s11_teid_hash);
    self.mme_gn_teid_hash = ogs_hash_make();
    ogs_assert(self.mme_gn_teid_hash);

    self.sbcap_addr_hash = ogs_hash_make();
    ogs_assert(self.sbcap_addr_hash);
    self.sbcap_id_hash = ogs_hash_make();
    ogs_assert(self.sbcap_id_hash);

    ogs_list_init(&self.mme_ue_list);

    context_initialized = 1;
}

void mme_context_final(void)
{
    ogs_assert(context_initialized == 1);

    mme_enb_remove_all();
    mme_ue_remove_all();

    mme_sgw_remove_all();
    mme_pgw_remove_all();
    mme_csmap_remove_all();
    mme_vlr_remove_all();
    mme_sbc_remove_all();
    mme_sgsn_remove_all();
    mme_hssmap_remove_all();
    mme_emerg_remove_all();

    ogs_assert(self.enb_addr_hash);
    ogs_hash_destroy(self.enb_addr_hash);
    ogs_assert(self.enb_id_hash);
    ogs_hash_destroy(self.enb_id_hash);

    ogs_assert(self.imsi_ue_hash);
    ogs_hash_destroy(self.imsi_ue_hash);
    ogs_assert(self.guti_ue_hash);
    ogs_hash_destroy(self.guti_ue_hash);
    ogs_assert(self.mme_s11_teid_hash);
    ogs_hash_destroy(self.mme_s11_teid_hash);
    ogs_assert(self.mme_gn_teid_hash);
    ogs_hash_destroy(self.mme_gn_teid_hash);
    ogs_assert(self.sbcap_addr_hash);
    ogs_hash_destroy(self.sbcap_addr_hash);
    ogs_assert(self.sbcap_id_hash);
    ogs_hash_destroy(self.sbcap_id_hash);

    ogs_pool_final(&m_tmsi_pool);
    ogs_pool_final(&mme_emerg_pool);
    ogs_pool_final(&mme_bearer_pool);
    ogs_pool_final(&mme_sess_pool);
    ogs_pool_final(&mme_ue_pool);
    ogs_pool_final(&mme_s11_teid_pool);
    ogs_pool_final(&mme_gn_teid_pool);
    ogs_pool_final(&enb_ue_pool);
    ogs_pool_final(&sgw_ue_pool);

    ogs_pool_final(&mme_enb_pool);

    ogs_pool_final(&mme_sgsn_pool);
    ogs_pool_final(&mme_sgsn_route_pool);
    ogs_pool_final(&mme_sgw_pool);
    ogs_pool_final(&mme_pgw_pool);
    ogs_pool_final(&mme_csmap_pool);
    ogs_pool_final(&mme_vlr_pool);
    ogs_pool_final(&mme_sbc_pool);
    ogs_pool_final(&mme_hssmap_pool);

    context_initialized = 0;
}

mme_context_t *mme_self(void)
{
    return &self;
}

static int mme_context_prepare(void)
{
    self.relative_capacity = 0xff;

    self.s1ap_port = OGS_S1AP_SCTP_PORT;
    self.sgsap_port = OGS_SGSAP_SCTP_PORT;
    self.sbcap_port = OGS_SBCAP_SCTP_PORT;
    self.diam_config->cnf_port = DIAMETER_PORT;
    self.diam_config->cnf_port_tls = DIAMETER_SECURE_PORT;

    /* Set the default T3396 to 12 minutes */
    self.time.t3396.value = 720;
    /* Set the default T3412 to 9 minutes for backward compatibility. */
    self.time.t3412.value = 540;

    /* DNS-based SGW/PGW selection defaults (inactive until `mme.dns`
     * is present in the configuration file) */
    self.dns.enabled = false;
    self.dns.timeout = 2;
    self.dns.retries = 2;
    self.dns.protocol = 0;      /* MME_DNS_PROTO_AUTO */
    self.dns.cache_ttl = 60;
    self.dns.guard_timeout = 3000;

    self.eir.unknown_action     = OGS_EIR_ACTION_ALLOW;
    self.eir.failure_action     = OGS_EIR_ACTION_ALLOW;
    self.eir.missing_pei_action = OGS_EIR_ACTION_ALLOW;
    self.eir.timeout            = 3;

    return OGS_OK;
}

static int mme_context_validation(void)
{
    ogs_nas_gprs_timer_t gprs_timer;

    if (self.diam_conf_path == NULL &&
        (self.diam_config->cnf_diamid == NULL ||
        self.diam_config->cnf_diamrlm == NULL ||
        self.diam_config->cnf_addr == NULL)) {
        ogs_error("No mme.freeDiameter in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (ogs_list_first(&self.s1ap_list) == NULL &&
        ogs_list_first(&self.s1ap_list6) == NULL) {
        ogs_error("No mme.s1ap.address in '%s'", ogs_app()->file);
        return OGS_RETRY;
    }

    if (ogs_list_first(&ogs_gtp_self()->gtpc_list) == NULL &&
        ogs_list_first(&ogs_gtp_self()->gtpc_list6) == NULL) {
        ogs_error("No mme.gtpc.address in '%s'", ogs_app()->file);
        return OGS_RETRY;
    }

    if (ogs_list_first(&self.sgw_list) == NULL) {
        ogs_error("No sgw.gtpc.address in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (ogs_list_first(&self.pgw_list) == NULL) {
        ogs_error("No pgw.gtpc.address in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.num_of_served_gummei == 0) {
        ogs_error("No mme.gummei in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.served_gummei[0].num_of_plmn_id == 0) {
        ogs_error("No mme.gummei.plmn_id in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.served_gummei[0].num_of_mme_gid == 0) {
        ogs_error("No mme.gummei.mme_gid in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.served_gummei[0].num_of_mme_code == 0) {
        ogs_error("No mme.gummei.mme_code in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.num_of_served_tai == 0) {
        ogs_error("No mme.tai in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.served_tai[0].list0.tai[0].num == 0 &&
        self.served_tai[0].list1.tai[0].num == 0 &&
        self.served_tai[0].list2.num == 0) {
        ogs_error("No mme.tai.plmn_id|tac in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.num_of_integrity_order == 0) {
        ogs_error("No mme.security.integrity_order in '%s'",
                ogs_app()->file);
        return OGS_ERROR;
    }
    if (self.num_of_ciphering_order == 0) {
        ogs_error("No mme.security.ciphering_order in '%s'",
                ogs_app()->file);
        return OGS_ERROR;
    }
    /* Zero omits optional NAS timer IEs; T3412 must be non-zero. */
    if (self.time.t3402.value && /* Optional */
        ogs_nas_gprs_timer_from_sec(&gprs_timer, self.time.t3402.value) !=
        OGS_OK) {
        ogs_error("Invalid mme.time.t3402.value `%lld` in '%s': "
                "cannot encode as a NAS timer",
                (long long)self.time.t3402.value, ogs_app()->file);
        return OGS_ERROR;
    }
    if (self.time.t3396.value && /* Optional */
        ogs_nas_gprs_timer_3_from_sec(&gprs_timer, self.time.t3396.value) !=
        OGS_OK) {
        ogs_error("Invalid mme.time.t3396.value `%lld` in '%s': "
                "cannot encode as a NAS timer",
                (long long)self.time.t3396.value, ogs_app()->file);
        return OGS_ERROR;
    }
    if (!self.time.t3412.value) { /* Mandatory */
        ogs_error("No mme.time.t3412.value in '%s'",
                ogs_app()->file);
        return OGS_ERROR;
    }
    if (ogs_nas_gprs_timer_from_sec(&gprs_timer, self.time.t3412.value) !=
        OGS_OK) {
        ogs_error("Invalid mme.time.t3412.value `%lld` in '%s': "
                "cannot encode as a NAS timer",
                (long long)self.time.t3412.value, ogs_app()->file);
        return OGS_ERROR;
    }
    if (self.time.t3423.value && /* Optional */
        ogs_nas_gprs_timer_from_sec(&gprs_timer, self.time.t3423.value) !=
        OGS_OK) {
        ogs_error("Invalid mme.time.t3423.value `%lld` in '%s': "
                "cannot encode as a NAS timer",
                (long long)self.time.t3423.value, ogs_app()->file);
        return OGS_ERROR;
    }

    if (self.eir.enabled && self.eir.realm == NULL) {
        ogs_error("No mme.eir.realm in '%s'", ogs_app()->file);
        return OGS_ERROR;
    }
    if (self.eir.enabled && self.eir.timeout == 0)
        ogs_warn("mme.eir.timeout is 0: an unresponsive EIR will never "
                 "trigger failure_action");

    return OGS_OK;
}

static int parse_plmn_id(ogs_yaml_iter_t *parent_iter, ogs_plmn_id_t *plmn_id)
{
     const char *mcc = NULL;
    const char *mnc = NULL;
    ogs_yaml_iter_t plmn_id_iter;
    ogs_yaml_iter_recurse(parent_iter,
            &plmn_id_iter);

    while (ogs_yaml_iter_next(&plmn_id_iter)) {
        const char *plmn_id_key = ogs_yaml_iter_key(&plmn_id_iter);
        if (!plmn_id_key) {
            ogs_error("Invalid key in "
                    "mme.gtpc.client.sgsn.routes.rai.lai.plmn_id");
            return OGS_ERROR;
        }

        if (!strcmp(plmn_id_key, "mcc")) {
            mcc = ogs_yaml_iter_value(&plmn_id_iter);
            if (!mcc) {
                ogs_error("Cannot read "
                        "mme.gtpc.client.sgsn.routes.rai.lai.plmn_id.mcc");
                return OGS_ERROR;
            }
        } else if (!strcmp(plmn_id_key, "mnc")) {
            mnc = ogs_yaml_iter_value(&plmn_id_iter);
            if (!mnc) {
                ogs_error("Cannot read "
                        "mme.gtpc.client.sgsn.routes.rai.lai.plmn_id.mnc");
                return OGS_ERROR;
            }
        } else
            ogs_warn("unknown key `%s`", plmn_id_key);
    }

    if (!mcc || !mnc) {
        ogs_error("SGSN route PLMN ID requires mcc and mnc");
        return OGS_ERROR;
    }

    ogs_plmn_id_build(plmn_id, atoi(mcc), atoi(mnc), strlen(mnc));
    return OGS_OK;
}

static int parse_lai(ogs_yaml_iter_t *parent_iter, ogs_nas_lai_t *lai)
{
    bool plmn_id_parsed = false;
    const char *lac = NULL;
    ogs_plmn_id_t plmn_id;
    ogs_yaml_iter_t lai_iter;
    ogs_yaml_iter_recurse(parent_iter, &lai_iter);
    int rc;

    while (ogs_yaml_iter_next(&lai_iter)) {
        const char *lai_key = ogs_yaml_iter_key(&lai_iter);
        if (!lai_key) {
            ogs_error("Invalid key in mme.gtpc.client.sgsn.routes.rai.lai");
            return OGS_ERROR;
        }

        if (!strcmp(lai_key, "plmn_id")) {
            rc = parse_plmn_id(&lai_iter, &plmn_id);
            if (rc != OGS_OK) {
                ogs_error("Cannot read "
                        "mme.gtpc.client.sgsn.routes.rai.lai.plmn_id");
                return rc;
            }
            plmn_id_parsed = true;
        } else if (!strcmp(lai_key, "lac")) {
            lac = ogs_yaml_iter_value(
                    &lai_iter);
            if (!lac) {
                ogs_error("Cannot read "
                        "mme.gtpc.client.sgsn.routes.rai.lai.lac");
                return OGS_ERROR;
            }
        } else
            ogs_warn("unknown key `%s`",
                    lai_key);
    }

    if (!plmn_id_parsed || !lac) {
        ogs_error("SGSN route LAI requires plmn_id and lac");
        return OGS_ERROR;
    }

    ogs_nas_from_plmn_id( &lai->nas_plmn_id, &plmn_id);
    lai->lac = atoi(lac);
    return OGS_OK;
}

static int parse_rai(ogs_yaml_iter_t *parent_iter, ogs_nas_rai_t *rai)
{
    bool lai_parsed = false, rac_parsed = false;
    int rc;
    ogs_yaml_iter_t rai_iter;
    ogs_yaml_iter_recurse(parent_iter, &rai_iter);

    while (ogs_yaml_iter_next(&rai_iter)) {
        const char *rai_key = ogs_yaml_iter_key(&rai_iter);
        if (!rai_key) {
            ogs_error("Invalid key in mme.gtpc.client.sgsn.routes.rai");
            return OGS_ERROR;
        }

        if (!strcmp(rai_key, "lai")) {
            rc = parse_lai(&rai_iter, &rai->lai);
            if (rc != OGS_OK) {
                ogs_error("Cannot read mme.gtpc.client.sgsn.routes.rai.lai");
                return rc;
            }
            lai_parsed = true;
        } else if (!strcmp(rai_key, "rac")) {
            const char *v = ogs_yaml_iter_value(&rai_iter);
            if (!v) {
                ogs_error("Cannot read mme.gtpc.client.sgsn.routes.rai.rac");
                return OGS_ERROR;
            }
            rai->rac = atoi(v);
            rac_parsed = true;
        } else
                ogs_warn("unknown key `%s`", rai_key);
    }

    if (!lai_parsed || !rac_parsed) {
        ogs_error("SGSN route RAI requires lai and rac");
        return OGS_ERROR;
    }
    return OGS_OK;
}

int mme_context_parse_config(void)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;

    document = ogs_app()->document;
    ogs_assert(document);

    rv = mme_context_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if (!strcmp(root_key, "mme")) {
            ogs_yaml_iter_t mme_iter;
            ogs_yaml_iter_recurse(&root_iter, &mme_iter);
            while (ogs_yaml_iter_next(&mme_iter)) {
                const char *mme_key = ogs_yaml_iter_key(&mme_iter);
                if (!mme_key) {
                    ogs_error("Invalid key in mme");
                    return OGS_ERROR;
                }
                if (!strcmp(mme_key, "freeDiameter")) {
                    ogs_yaml_iter_t fd_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &fd_iter);
                    if (ogs_yaml_iter_type(&fd_iter) == YAML_SCALAR_NODE) {
                        self.diam_conf_path = ogs_yaml_iter_value(&fd_iter);
                    } else {
                        if (ogs_yaml_iter_require_type(&fd_iter,
                                    mme_key, YAML_MAPPING_NODE) != OGS_OK) {
                            ogs_error("Cannot read mme.freeDiameter");
                            return OGS_ERROR;
                        }

                        while (ogs_yaml_iter_next(&fd_iter)) {
                            const char *fd_key = ogs_yaml_iter_key(&fd_iter);
                            if (!fd_key) {
                                ogs_error("Invalid key in mme.freeDiameter");
                                return OGS_ERROR;
                            }
                            if (!strcmp(fd_key, "identity")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.identity");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_diamid = v;
                            } else if (!strcmp(fd_key, "realm")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.realm");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_diamrlm = v;
                            } else if (!strcmp(fd_key, "port")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.port");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_port = atoi(v);
                            } else if (!strcmp(fd_key, "sec_port")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.sec_port");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_port_tls = atoi(v);
                            } else if (!strcmp(fd_key, "listen_on")) {
                                const char *v = ogs_yaml_iter_value(&fd_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.listen_on");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_addr = v;
                            } else if (!strcmp(fd_key, "no_fwd")) {
                                int enabled = ogs_yaml_iter_bool(&fd_iter);
                                if (enabled == OGS_ERROR) {
                                    ogs_error("Cannot read "
                                            "mme.freeDiameter.no_fwd");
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
                                                    "mme.freeDiameter.load_extension");
                                            return OGS_ERROR;
                                        }
                                        if (!strcmp(ext_key, "module")) {
                                            module =
                                                ogs_yaml_iter_value(&ext_iter);
                                            if (!module) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.load_extension."
                                                        "module");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(ext_key, "conf")) {
                                            conf =
                                                ogs_yaml_iter_value(&ext_iter);
                                            if (!conf) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.load_extension.conf");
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
                                } while (ogs_yaml_iter_type(&ext_array) ==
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
                                    } else if (ogs_yaml_iter_type(
                                        &conn_array) == YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&conn_array))
                                            break;
                                        ogs_yaml_iter_recurse(
                                                &conn_array, &conn_iter);
                                    } else if (ogs_yaml_iter_type(
                                        &conn_array) == YAML_SCALAR_NODE) {
                                        break;
                                    } else
                                        ogs_assert_if_reached();

                                    while (ogs_yaml_iter_next(&conn_iter)) {
                                        const char *conn_key =
                                            ogs_yaml_iter_key(&conn_iter);
                                        if (!conn_key) {
                                            ogs_error("Invalid key in "
                                                    "mme.freeDiameter.connect");
                                            return OGS_ERROR;
                                        }
                                        if (!strcmp(conn_key, "identity")) {
                                            identity =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!identity) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.connect.identity");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(conn_key,
                                                    "address")) {
                                            addr =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!addr) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.connect.address");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(conn_key, "port")) {
                                            const char *v =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!v) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.connect.port");
                                                return OGS_ERROR;
                                            }
                                            port = atoi(v);
                                        } else if (!strcmp(conn_key, "tc_timer")) {
                                            const char *v =
                                                ogs_yaml_iter_value(&conn_iter);
                                            if (!v) {
                                                ogs_error("Cannot read "
                                                        "mme.freeDiameter.connect.tc_timer");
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
                                            "mme.freeDiameter.tc_timer");
                                    return OGS_ERROR;
                                }
                                self.diam_config->cnf_timer_tc = atoi(v);
                            } else
                                ogs_warn("unknown key `%s`", fd_key);
                        }
                    }
                } else if (!strcmp(mme_key, "relative_capacity")) {
                    const char *v = ogs_yaml_iter_value(&mme_iter);
                    if (!v) {
                        ogs_error("Cannot read mme.relative_capacity");
                        return OGS_ERROR;
                    }
                    self.relative_capacity = atoi(v);
                } else if (!strcmp(mme_key, "s1ap")) {
                    ogs_yaml_iter_t s1ap_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &s1ap_iter);
                    while (ogs_yaml_iter_next(&s1ap_iter)) {
                        const char *s1ap_key = ogs_yaml_iter_key(&s1ap_iter);
                        if (!s1ap_key) {
                            ogs_error("Invalid key in mme.s1ap");
                            return OGS_ERROR;
                        }
                        if (!strcmp(s1ap_key, "server")) {
                            ogs_yaml_iter_t server_iter, server_array;
                            ogs_yaml_iter_recurse(&s1ap_iter, &server_array);
                            do {
                                int family = AF_UNSPEC;
                                int i, num = 0;
                                const char *hostname[OGS_MAX_NUM_OF_HOSTNAME];
                                uint16_t port = self.s1ap_port;
                                const char *dev = NULL;
                                ogs_sockaddr_t *addr = NULL;

                                ogs_sockopt_t option;
                                bool is_option = false;

                                if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&server_iter, &server_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&server_array))
                                        break;
                                    ogs_yaml_iter_recurse(
                                            &server_array, &server_iter);
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SCALAR_NODE) {
                                    break;
                                } else
                                    ogs_assert_if_reached();

                                while (ogs_yaml_iter_next(&server_iter)) {
                                    const char *server_key =
                                        ogs_yaml_iter_key(&server_iter);
                                    if (!server_key) {
                                        ogs_error("Invalid key in "
                                                "mme.s1ap.server");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(server_key, "family")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.s1ap.server.family");
                                            return OGS_ERROR;
                                        }
                                        family = atoi(v);
                                        if (family != AF_UNSPEC &&
                                            family != AF_INET &&
                                            family != AF_INET6) {
                                            ogs_warn("Ignore family(%d) : "
                                                "AF_UNSPEC(%d), "
                                                "AF_INET(%d), AF_INET6(%d) ",
                                                family,
                                                AF_UNSPEC, AF_INET, AF_INET6);
                                            family = AF_UNSPEC;
                                        }
                                    } else if (!strcmp(server_key, "address")) {
                                        ogs_yaml_iter_t hostname_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &server_iter,
                                                    &hostname_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "mme.s1ap.server.address");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                    break;
                                            }

                                            ogs_assert(num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                            hostname[num++] =
                                                ogs_yaml_iter_value(
                                                        &hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(server_key, "port")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.s1ap.server.port");
                                            return OGS_ERROR;
                                        }
                                        port = atoi(v);
                                    } else if (!strcmp(server_key, "dev")) {
                                        dev = ogs_yaml_iter_value(&server_iter);
                                        if (!dev) {
                                            ogs_error("Cannot read "
                                                    "mme.s1ap.server.dev");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(server_key, "option")) {
                                        rv = ogs_app_parse_sockopt_config(
                                                &server_iter, &option);
                                        if (rv != OGS_OK) {
                                            ogs_error("ogs_app_parse_sockopt_"
                                                    "config() failed");
                                            return rv;
                                        }
                                        is_option = true;
                                    } else
                                        ogs_warn("unknown key `%s`",
                                                server_key);
                                }

                                addr = NULL;
                                for (i = 0; i < num; i++) {
                                    rv = ogs_addaddrinfo(&addr,
                                            family, hostname[i], port, 0);
                                    ogs_assert(rv == OGS_OK);
                                }

                                if (addr) {
                                    if (ogs_global_conf()->parameter.
                                            no_ipv4 == 0)
                                        ogs_socknode_add(
                                            &self.s1ap_list, AF_INET, addr,
                                            is_option ? &option : NULL);
                                    if (ogs_global_conf()->parameter.
                                            no_ipv6 == 0)
                                        ogs_socknode_add(
                                            &self.s1ap_list6, AF_INET6, addr,
                                            is_option ? &option : NULL);
                                    ogs_freeaddrinfo(addr);
                                }

                                if (dev) {
                                    rv = ogs_socknode_probe(
                                            ogs_global_conf()->parameter.
                                            no_ipv4 ?
                                                NULL : &self.s1ap_list,
                                            ogs_global_conf()->parameter.
                                            no_ipv6 ?
                                                NULL : &self.s1ap_list6,
                                            dev, port,
                                            is_option ? &option : NULL);
                                    ogs_assert(rv == OGS_OK);
                                }

                            } while (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE);
                        } else
                            ogs_warn("unknown key `%s`", s1ap_key);
                    }
                } else if (!strcmp(mme_key, "sbcap")) {
                    ogs_yaml_iter_t sbcap_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &sbcap_iter);
                    while (ogs_yaml_iter_next(&sbcap_iter)) {
                        const char *sbcap_key = ogs_yaml_iter_key(&sbcap_iter);
                        ogs_assert(sbcap_key);
                        if (!strcmp(sbcap_key, "server")) {
                            ogs_yaml_iter_t server_iter, server_array;
                            ogs_yaml_iter_recurse(&sbcap_iter, &server_array);
                            do {
                                int family = AF_UNSPEC;
                                int i, num = 0;
                                const char *hostname[OGS_MAX_NUM_OF_HOSTNAME];
                                uint16_t port = self.sbcap_port;
                                const char *dev = NULL;
                                ogs_sockaddr_t *addr = NULL;

                                ogs_sockopt_t option;
                                bool is_option = false;

                                if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&server_iter, &server_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&server_array))
                                        break;
                                    ogs_yaml_iter_recurse(
                                            &server_array, &server_iter);
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SCALAR_NODE) {
                                    break;
                                } else
                                    ogs_assert_if_reached();

                                while (ogs_yaml_iter_next(&server_iter)) {
                                    const char *server_key =
                                        ogs_yaml_iter_key(&server_iter);
                                    ogs_assert(server_key);
                                    if (!strcmp(server_key, "family")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (v) family = atoi(v);
                                        if (family != AF_UNSPEC &&
                                            family != AF_INET &&
                                            family != AF_INET6) {
                                            ogs_warn("Ignore family(%d) : "
                                                "AF_UNSPEC(%d), "
                                                "AF_INET(%d), AF_INET6(%d) ",
                                                family,
                                                AF_UNSPEC, AF_INET, AF_INET6);
                                            family = AF_UNSPEC;
                                        }
                                    } else if (!strcmp(server_key, "address")) {
                                        ogs_yaml_iter_t hostname_iter;
                                        ogs_yaml_iter_recurse(
                                                &server_iter, &hostname_iter);
                                        ogs_assert(ogs_yaml_iter_type(
                                                &hostname_iter) !=
                                            YAML_MAPPING_NODE);

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                    break;
                                            }

                                            ogs_assert(num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                            hostname[num++] =
                                                ogs_yaml_iter_value(
                                                        &hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(server_key, "port")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (v) port = atoi(v);
                                    } else if (!strcmp(server_key, "dev")) {
                                        dev = ogs_yaml_iter_value(&server_iter);
                                    } else if (!strcmp(server_key, "option")) {
                                        rv = ogs_app_parse_sockopt_config(
                                                &server_iter, &option);
                                        if (rv != OGS_OK) {
                                            ogs_error("ogs_app_parse_sockopt_"
                                                    "config() failed");
                                            return rv;
                                        }
                                        is_option = true;
                                    } else
                                        ogs_warn("unknown key `%s`",
                                                server_key);
                                }

                                addr = NULL;
                                for (i = 0; i < num; i++) {
                                    rv = ogs_addaddrinfo(&addr,
                                            family, hostname[i], port, 0);
                                    ogs_assert(rv == OGS_OK);
                                }

                                if (addr) {
                                    if (ogs_global_conf()->parameter.
                                            no_ipv4 == 0)
                                        ogs_socknode_add(
                                            &self.sbcap_list, AF_INET, addr,
                                            is_option ? &option : NULL);
                                    ogs_freeaddrinfo(addr);
                                }

                                if (dev) {
                                    rv = ogs_socknode_probe(
                                            ogs_global_conf()->parameter.
                                            no_ipv4 ?
                                                NULL : &self.sbcap_list,
                                                NULL,
                                            dev, port, NULL);
                                    ogs_assert(rv == OGS_OK);
                                }

                            } while (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE);
                        } else
                            ogs_warn("unknown key `%s`", sbcap_key);
                    }


                } else if (!strcmp(mme_key, "gtpc")) {
                    ogs_yaml_iter_t gtpc_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &gtpc_iter);
                    while (ogs_yaml_iter_next(&gtpc_iter)) {
                        const char *gtpc_key = ogs_yaml_iter_key(&gtpc_iter);
                        if (!gtpc_key) {
                            ogs_error("Invalid key in mme.gtpc");
                            return OGS_ERROR;
                        }
                        if (!strcmp(gtpc_key, "server")) {
                            /* handle config in gtp library */
                        } else if (!strcmp(gtpc_key, "client")) {
                            ogs_yaml_iter_t client_iter;
                            ogs_yaml_iter_recurse(&gtpc_iter, &client_iter);
                            while (ogs_yaml_iter_next(&client_iter)) {
                                const char *client_key =
                                    ogs_yaml_iter_key(&client_iter);
                                if (!client_key) {
                                    ogs_error("Invalid key in mme.gtpc.client");
                                    return OGS_ERROR;
                                }
                                if (!strcmp(client_key, "sgwc")) {
                                    ogs_yaml_iter_t sgwc_array, sgwc_iter;
                                    ogs_yaml_iter_recurse(
                                            &client_iter, &sgwc_array);
                                    do {
                                        mme_sgw_t *sgw = NULL;
                                        ogs_sockaddr_t *addr = NULL;
                                        int family = AF_UNSPEC;
                                        int i, num = 0;
                                        const char *hostname[
                                            OGS_MAX_NUM_OF_HOSTNAME];
                                        uint16_t port =
                                            ogs_gtp_self()->gtpc_port;
                                        uint16_t tac[OGS_MAX_NUM_OF_TAI] = {0,};
                                        int num_of_tac = 0;
                                        uint32_t e_cell_id[
                                            OGS_MAX_NUM_OF_CELL_ID] = {0,};
                                        int num_of_e_cell_id = 0;

                                        if (ogs_yaml_iter_type(&sgwc_array) ==
                                                YAML_MAPPING_NODE) {
                                            memcpy(&sgwc_iter, &sgwc_array,
                                                    sizeof(ogs_yaml_iter_t));
                                        } else if (ogs_yaml_iter_type(
                                                    &sgwc_array) ==
                                                YAML_SEQUENCE_NODE) {
                                            if (!ogs_yaml_iter_next(
                                                        &sgwc_array))
                                                break;
                                            ogs_yaml_iter_recurse(
                                                    &sgwc_array, &sgwc_iter);
                                        } else if (ogs_yaml_iter_type(
                                                    &sgwc_array) ==
                                                YAML_SCALAR_NODE) {
                                            break;
                                        } else
                                            ogs_assert_if_reached();

                                        while (ogs_yaml_iter_next(&sgwc_iter)) {
                                            const char *sgwc_key =
                                                ogs_yaml_iter_key(&sgwc_iter);
                                            if (!sgwc_key) {
                                                ogs_error("Invalid key in "
                                                        "mme.gtpc.client.sgwc");
                                                return OGS_ERROR;
                                            }
                                            if (!strcmp(sgwc_key, "family")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &sgwc_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgwc.family");
                                                    return OGS_ERROR;
                                                }
                                                family = atoi(v);
                                                if (family != AF_UNSPEC &&
                                                    family != AF_INET &&
                                                    family != AF_INET6) {
                                                    ogs_warn(
                                                        "Ignore family(%d) : "
                                                        "AF_UNSPEC(%d), "
                                                        "AF_INET(%d), "
                                                        "AF_INET6(%d) ",
                                                        family, AF_UNSPEC,
                                                        AF_INET, AF_INET6);
                                                    family = AF_UNSPEC;
                                                }
                                            } else if (!strcmp(sgwc_key,
                                                        "address")) {
                                                ogs_yaml_iter_t hostname_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &sgwc_iter,
                                                        &hostname_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgwc.address");
                                                    return rv;
                                                }

                                                do {
                                                    if (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                                    hostname[num++] =
                                                        ogs_yaml_iter_value(
                                                                &hostname_iter);
                                                } while (
                                                    ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(sgwc_key,
                                                        "port")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &sgwc_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgwc.port");
                                                    return OGS_ERROR;
                                                }
                                                port = atoi(v);
                                            } else if (!strcmp(
                                                        sgwc_key, "tac")) {
                                                ogs_yaml_iter_t tac_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &sgwc_iter,
                                                        &tac_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgwc.tac");
                                                    return rv;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &tac_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                    &tac_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num_of_tac <
                                                            OGS_MAX_NUM_OF_TAI);
                                                    v = ogs_yaml_iter_value(
                                                            &tac_iter);
                                                    if (v) {
                                                        tac[num_of_tac] =
                                                            atoi(v);
                                                        num_of_tac++;
                                                    }
                                                } while (
                                                    ogs_yaml_iter_type(
                                                        &tac_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(sgwc_key,
                                                        "e_cell_id")) {
                                                ogs_yaml_iter_t e_cell_id_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &sgwc_iter,
                                                        &e_cell_id_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgwc.e_cell_id");
                                                    return rv;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &e_cell_id_iter))
                                                            break;
                                                    }
                                                    ogs_assert(
                                                            num_of_e_cell_id <
                                                        OGS_MAX_NUM_OF_CELL_ID);
                                                    v = ogs_yaml_iter_value(
                                                            &e_cell_id_iter);
                                                    if (v) {
                                                        e_cell_id[
                                                            num_of_e_cell_id] =
                                                        ogs_uint64_from_string_hexadecimal(
                                                                (char*)v);
                                                        num_of_e_cell_id++;
                                                    }
                                                } while (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else
                                                ogs_warn("unknown key `%s`",
                                                        sgwc_key);
                                        }

                                        addr = NULL;
                                        for (i = 0; i < num; i++) {
                                            rv = ogs_addaddrinfo(&addr, family,
                                                    hostname[i], port, 0);
                                            ogs_assert(rv == OGS_OK);
                                        }

                                        ogs_filter_ip_version(&addr,
                                                ogs_global_conf()->parameter.
                                                no_ipv4,
                                                ogs_global_conf()->parameter.
                                                no_ipv6,
                                                ogs_global_conf()->parameter.
                                                prefer_ipv4);

                                        if (addr == NULL) continue;

                                        sgw = mme_sgw_add(addr);
                                        ogs_assert(sgw);

                                        sgw->num_of_tac = num_of_tac;
                                        if (num_of_tac != 0)
                                            memcpy(sgw->tac,
                                                    tac, sizeof(sgw->tac));

                                        sgw->num_of_e_cell_id =
                                            num_of_e_cell_id;
                                        if (num_of_e_cell_id != 0)
                                            memcpy(sgw->e_cell_id, e_cell_id,
                                                    sizeof(sgw->e_cell_id));

                                    } while (ogs_yaml_iter_type(&sgwc_array) ==
                                            YAML_SEQUENCE_NODE);

                                } else if (!strcmp(client_key, "smf")) {
                                    ogs_yaml_iter_t smf_array, smf_iter;
                                    ogs_yaml_iter_recurse(
                                            &client_iter, &smf_array);
                                    do {
                                        mme_pgw_t *pgw = NULL;
                                        ogs_sockaddr_t *addr = NULL;
                                        int family = AF_UNSPEC;
                                        int i, num = 0;
                                        const char *hostname[
                                            OGS_MAX_NUM_OF_HOSTNAME];
                                        uint16_t port =
                                            ogs_gtp_self()->gtpc_port;
                                        const char *apn[
                                            OGS_MAX_NUM_OF_APN] = {NULL,};
                                        uint8_t num_of_apn = 0;
                                        uint16_t tac[OGS_MAX_NUM_OF_TAI] = {0,};
                                        uint8_t num_of_tac = 0;
                                        uint32_t e_cell_id[
                                            OGS_MAX_NUM_OF_CELL_ID] = {0,};
                                        uint8_t num_of_e_cell_id = 0;

                                        if (ogs_yaml_iter_type(&smf_array) ==
                                                YAML_MAPPING_NODE) {
                                            memcpy(&smf_iter, &smf_array,
                                                    sizeof(ogs_yaml_iter_t));
                                        } else if (ogs_yaml_iter_type(
                                                    &smf_array) ==
                                            YAML_SEQUENCE_NODE) {
                                            if (!ogs_yaml_iter_next(&smf_array))
                                                break;
                                            ogs_yaml_iter_recurse(
                                                    &smf_array, &smf_iter);
                                        } else if (ogs_yaml_iter_type(
                                                    &smf_array) ==
                                                YAML_SCALAR_NODE) {
                                            break;
                                        } else
                                            ogs_assert_if_reached();

                                        while (ogs_yaml_iter_next(&smf_iter)) {
                                            const char *smf_key =
                                                ogs_yaml_iter_key(&smf_iter);
                                            if (!smf_key) {
                                                ogs_error("Invalid key in "
                                                        "mme.gtpc.client.smf");
                                                return OGS_ERROR;
                                            }
                                            if (!strcmp(smf_key, "family")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &smf_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.family");
                                                    return OGS_ERROR;
                                                }
                                                family = atoi(v);
                                                if (family != AF_UNSPEC &&
                                                    family != AF_INET &&
                                                    family != AF_INET6) {
                                                    ogs_warn(
                                                        "Ignore family(%d) : "
                                                        "AF_UNSPEC(%d), "
                                                        "AF_INET(%d), "
                                                        "AF_INET6(%d) ",
                                                        family, AF_UNSPEC,
                                                        AF_INET, AF_INET6);
                                                    family = AF_UNSPEC;
                                                }
                                            } else if (!strcmp(smf_key,
                                                        "address")) {
                                                ogs_yaml_iter_t hostname_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &smf_iter,
                                                        &hostname_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.address");
                                                    return rv;
                                                }

                                                do {
                                                    if (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                                    hostname[num++] =
                                                        ogs_yaml_iter_value(
                                                                &hostname_iter);
                                                } while (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(
                                                        smf_key, "port")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &smf_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.port");
                                                    return OGS_ERROR;
                                                }
                                                port = atoi(v);
                                            } else if (!strcmp(
                                                        smf_key, "apn")) {
                                                ogs_yaml_iter_t apn_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &smf_iter,
                                                        &apn_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.apn");
                                                    return rv;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                                &apn_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                    &apn_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num_of_apn <
                                                            OGS_MAX_NUM_OF_APN);
                                                    v = ogs_yaml_iter_value(
                                                            &apn_iter);
                                                    if (v) {
                                                        apn[num_of_apn] = v;
                                                        num_of_apn++;
                                                    }
                                                } while (ogs_yaml_iter_type(
                                                            &apn_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(
                                                        smf_key, "tac")) {
                                                ogs_yaml_iter_t tac_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &smf_iter,
                                                        &tac_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.tac");
                                                    return rv;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                                &tac_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                    &tac_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num_of_tac <
                                                            OGS_MAX_NUM_OF_TAI);
                                                    v = ogs_yaml_iter_value(
                                                            &tac_iter);
                                                    if (v) {
                                                        tac[num_of_tac] =
                                                            atoi(v);
                                                        num_of_tac++;
                                                    }
                                                } while (ogs_yaml_iter_type(
                                                            &tac_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(smf_key,
                                                        "e_cell_id")) {
                                                ogs_yaml_iter_t e_cell_id_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &smf_iter,
                                                        &e_cell_id_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.smf.e_cell_id");
                                                    return rv;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &e_cell_id_iter))
                                                            break;
                                                    }
                                                    ogs_assert(
                                                            num_of_e_cell_id <
                                                        OGS_MAX_NUM_OF_CELL_ID);
                                                    v = ogs_yaml_iter_value(
                                                            &e_cell_id_iter);
                                                    if (v) {
                                                        e_cell_id[
                                                            num_of_e_cell_id] =
                                                        ogs_uint64_from_string_hexadecimal(
                                                                (char*)v);
                                                        num_of_e_cell_id++;
                                                    }
                                                } while (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else
                                                ogs_warn("unknown key `%s`",
                                                        smf_key);
                                        }

                                        addr = NULL;
                                        for (i = 0; i < num; i++) {
                                            rv = ogs_addaddrinfo(&addr, family,
                                                    hostname[i], port, 0);
                                            ogs_assert(rv == OGS_OK);
                                        }

                                        ogs_filter_ip_version(&addr,
                                                ogs_global_conf()->parameter.
                                                no_ipv4,
                                                ogs_global_conf()->parameter.
                                                no_ipv6,
                                                ogs_global_conf()->parameter.
                                                prefer_ipv4);

                                        if (addr == NULL) continue;

                                        pgw = mme_pgw_add(addr);
                                        ogs_assert(pgw);

                                        pgw->num_of_apn = num_of_apn;
                                        if (num_of_apn != 0)
                                            memcpy(pgw->apn,
                                                    apn, sizeof(pgw->apn));

                                        pgw->num_of_tac = num_of_tac;
                                        if (num_of_tac != 0)
                                            memcpy(pgw->tac,
                                                    tac, sizeof(pgw->tac));

                                        pgw->num_of_e_cell_id =
                                            num_of_e_cell_id;
                                        if (num_of_e_cell_id != 0)
                                            memcpy(pgw->e_cell_id, e_cell_id,
                                                    sizeof(pgw->e_cell_id));

                                    } while (ogs_yaml_iter_type(&smf_array) ==
                                            YAML_SEQUENCE_NODE);
                                } else if (!strcmp(client_key, "sgsn")) {
                                    ogs_yaml_iter_t sgsn_array, sgsn_iter;
                                    ogs_yaml_iter_recurse(&client_iter,
                                            &sgsn_array);
                                    if (ogs_yaml_iter_require_type(
                                                &sgsn_array, client_key,
                                                YAML_SEQUENCE_NODE) != OGS_OK) {
                                        ogs_error("Cannot read "
                                                "mme.gtpc.client.sgsn");
                                        return OGS_ERROR;
                                    }
                                    do {
                                        mme_sgsn_t *sgsn = NULL;

                                        ogs_sockaddr_t *addr = NULL;
                                        int family = AF_UNSPEC;
                                        int i, num = 0;
                                        const char *hostname[
                                            OGS_MAX_NUM_OF_HOSTNAME];
                                        uint16_t port =
                                            ogs_gtp_self()->gtpc_port;

                                        OGS_LIST(route_list);
                                        bool default_route = false;

                                        if (ogs_yaml_iter_type(&sgsn_array) ==
                                                YAML_MAPPING_NODE) {
                                            memcpy(&sgsn_iter, &sgsn_array,
                                                    sizeof(ogs_yaml_iter_t));
                                        } else if (ogs_yaml_iter_type(
                                                    &sgsn_array) ==
                                            YAML_SEQUENCE_NODE) {
                                            if (!ogs_yaml_iter_next(
                                                        &sgsn_array))
                                                break;
                                            ogs_yaml_iter_recurse(&sgsn_array,
                                                    &sgsn_iter);
                                        } else if (ogs_yaml_iter_type(
                                                    &sgsn_array) ==
                                                YAML_SCALAR_NODE) {
                                            break;
                                        } else
                                            ogs_assert_if_reached();

                                        while (ogs_yaml_iter_next(&sgsn_iter)) {
                                            const char *sgsn_key =
                                                ogs_yaml_iter_key(&sgsn_iter);
                                            if (!sgsn_key) {
                                                ogs_error("Invalid key in "
                                                        "mme.gtpc.client.sgsn");
                                                return OGS_ERROR;
                                            }
                                            if (!strcmp(sgsn_key, "family")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &sgsn_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgsn.family");
                                                    return OGS_ERROR;
                                                }
                                                family = atoi(v);
                                                if (family != AF_UNSPEC &&
                                                    family != AF_INET &&
                                                    family != AF_INET6) {
                                                    ogs_warn("Ignore family(%d)"
                                                        ": AF_UNSPEC(%d), "
                                                        "AF_INET(%d), "
                                                        "AF_INET6(%d) ",
                                                        family, AF_UNSPEC,
                                                        AF_INET, AF_INET6);
                                                    family = AF_UNSPEC;
                                                }
                                            } else if (!strcmp(sgsn_key,
                                                        "address")) {
                                                ogs_yaml_iter_t hostname_iter;
                                                rv = ogs_yaml_iter_recurse_values(
                                                        &sgsn_iter,
                                                        &hostname_iter);
                                                if (rv != OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgsn.address");
                                                    return rv;
                                                }

                                                do {
                                                    if (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                &hostname_iter))
                                                            break;
                                                    }

                                                    ogs_assert(num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                                    hostname[num++] =
                                                        ogs_yaml_iter_value(
                                                                &hostname_iter);
                                                } while (
                                                    ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(sgsn_key,
                                                        "port")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &sgsn_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "mme.gtpc.client.sgsn.port");
                                                    return OGS_ERROR;
                                                }
                                                port = atoi(v);
                                            } else if (!strcmp(sgsn_key,
                                                        "routes")) {
                                                ogs_yaml_iter_t routes_array;
                                                ogs_yaml_iter_t routes_iter;
                                                ogs_yaml_iter_recurse(
                                                        &sgsn_iter,
                                                        &routes_array);
                                                do {
                                                    ogs_nas_rai_t rai;
                                                    uint16_t cell_id = 0;
                                                    bool rai_parsed = false;
                                                    bool cell_id_parsed = false;
                                                    mme_sgsn_route_t *sgsn_rt =
                                                        NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &routes_array) ==
                                                            YAML_MAPPING_NODE) {
                                                        memcpy(&routes_iter,
                                                                &routes_array,
                                                            sizeof(
                                                            ogs_yaml_iter_t));
                                                    } else if (
                                                        ogs_yaml_iter_type(
                                                            &routes_array) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                &routes_array))
                                                            break;
                                                        ogs_yaml_iter_recurse(
                                                            &routes_array,
                                                            &routes_iter);
                                                    } else if (
                                                            ogs_yaml_iter_type(
                                                            &routes_array) ==
                                                            YAML_SCALAR_NODE) {
                                                        break;
                                                    } else
                                                        ogs_assert_if_reached();

                                                    while (ogs_yaml_iter_next(
                                                                &routes_iter)) {
                                                        const char *routes_key =
                                                            ogs_yaml_iter_key(
                                                                &routes_iter);
                                                        if (!routes_key) {
                                                            ogs_error("Invalid key in "
                                                                    "mme.gtpc.client.sgsn."
                                                                    "routes");
                                                            return OGS_ERROR;
                                                        }
                                                        if (!strcmp(routes_key,
                                                                    "rai")) {
                                                            memset(&rai, 0,
                                                                sizeof(rai));
                                                            rv = parse_rai(
                                                                &routes_iter,
                                                                &rai);
                                                            if (rv != OGS_OK) {
                                                                ogs_error("Cannot read "
                                                                        "mme.gtpc.client."
                                                                        "sgsn.routes.rai");
                                                                return rv;
                                                            }
                                                            rai_parsed = true;
                                                        } else if (!strcmp(
                                                                routes_key,
                                                                "ci")) {
                                        ogs_yaml_iter_t cell_id_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &routes_iter,
                                                    &cell_id_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "mme.gtpc.client.sgsn.routes.ci");
                                            return OGS_ERROR;
                                        }
                                        do {
                                            const char *v = NULL;

                                            if (ogs_yaml_iter_type(
                                                        &cell_id_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &cell_id_iter))
                                                    break;
                                            }
                                            v = ogs_yaml_iter_value(
                                                    &cell_id_iter);
                                            if (v) {
                                                cell_id = atoi((char*)v);
                                                cell_id_parsed = true;
                                            }
                                        } while (
                                            ogs_yaml_iter_type(&cell_id_iter) ==
                                                YAML_SEQUENCE_NODE);

                                                        } else
                                                            ogs_warn("unknown "
                                                                    "key `%s`",
                                                                    routes_key);
                                                    }

                                                    if (!rai_parsed ||
                                                            !cell_id_parsed) {
                                                        ogs_error("SGSN route "
                                                            "requires rai "
                                                            "and ci");
                                                        return OGS_ERROR;
                                                    }
                                                    ogs_pool_alloc(
                                                        &mme_sgsn_route_pool,
                                                        &sgsn_rt);
                                                    ogs_assert(sgsn_rt);
                                                    memcpy(&sgsn_rt->rai, &rai,
                                                            sizeof(rai));
                                                    sgsn_rt->cell_id = cell_id;
                                                    ogs_list_add(&route_list,
                                                            sgsn_rt);

                                                } while (ogs_yaml_iter_type(
                                                            &routes_array) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(sgsn_key,
                                                        "default_route")) {
                                                default_route = true;
                                            } else
                                                ogs_warn("unknown key `%s`",
                                                        sgsn_key);
                                        }

                                        addr = NULL;
                                        for (i = 0; i < num; i++) {
                                            rv = ogs_addaddrinfo(&addr,
                                                    family, hostname[i], port,
                                                    0);
                                            ogs_assert(rv == OGS_OK);
                                        }

                                        ogs_filter_ip_version(&addr,
                                                ogs_global_conf()->parameter.
                                                no_ipv4,
                                                ogs_global_conf()->parameter.
                                                no_ipv6,
                                                ogs_global_conf()->parameter.
                                                prefer_ipv4);

                                        if (addr == NULL) continue;

                                        sgsn = mme_sgsn_add(addr);
                                        ogs_assert(sgsn);

                                        if (ogs_list_count(&route_list))
                                            ogs_list_copy(&sgsn->route_list,
                                                    &route_list);

                                        sgsn->default_route = default_route;

                                    } while (ogs_yaml_iter_type(&sgsn_array) ==
                                            YAML_SEQUENCE_NODE);
                                } else
                                    ogs_warn("unknown key `%s`", client_key);
                            }
                        } else
                            ogs_warn("unknown key `%s`", gtpc_key);
                    }
                } else if (!strcmp(mme_key, "gummei")) {
                    ogs_yaml_iter_t gummei_array, gummei_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &gummei_array);
                    do {
                        served_gummei_t *gummei = NULL;

                        if (ogs_yaml_iter_type(&gummei_array) ==
                                YAML_MAPPING_NODE) {
                            memcpy(&gummei_iter, &gummei_array,
                                    sizeof(ogs_yaml_iter_t));
                        } else if (ogs_yaml_iter_type(&gummei_array) ==
                            YAML_SEQUENCE_NODE) {
                            if (!ogs_yaml_iter_next(&gummei_array))
                                break;
                            ogs_yaml_iter_recurse(&gummei_array,
                                    &gummei_iter);
                        } else if (ogs_yaml_iter_type(&gummei_array) ==
                            YAML_SCALAR_NODE) {
                            break;
                        } else
                            ogs_assert_if_reached();

                        ogs_assert(self.num_of_served_gummei <
                                OGS_MAX_NUM_OF_SERVED_GUMMEI);
                        gummei = &self.served_gummei[
                            self.num_of_served_gummei];
                        ogs_assert(gummei);

                        while (ogs_yaml_iter_next(&gummei_iter)) {
                            const char *gummei_key =
                                ogs_yaml_iter_key(&gummei_iter);
                            if (!gummei_key) {
                                ogs_error("Invalid key in mme.gummei");
                                return OGS_ERROR;
                            }
                            if (!strcmp(gummei_key, "plmn_id")) {
                                ogs_yaml_iter_t plmn_id_array, plmn_id_iter;
                                ogs_yaml_iter_recurse(&gummei_iter,
                                        &plmn_id_array);
                                do {
                                    ogs_plmn_id_t *plmn_id = NULL;
                                    const char *mcc = NULL, *mnc = NULL;

                                    if (ogs_yaml_iter_type(&plmn_id_array) ==
                                            YAML_MAPPING_NODE) {
                                        memcpy(&plmn_id_iter, &plmn_id_array,
                                                sizeof(ogs_yaml_iter_t));
                                    } else if (ogs_yaml_iter_type(
                                                &plmn_id_array) ==
                                                YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&plmn_id_array))
                                            break;
                                        ogs_yaml_iter_recurse(&plmn_id_array,
                                                &plmn_id_iter);
                                    } else if (ogs_yaml_iter_type(
                                                &plmn_id_array) ==
                                                YAML_SCALAR_NODE) {
                                        break;
                                    } else
                                        ogs_assert_if_reached();

                                    ogs_assert(gummei->num_of_plmn_id <
                                            OGS_MAX_NUM_OF_PLMN_PER_MME);
                                    plmn_id = &gummei->plmn_id[
                                        gummei->num_of_plmn_id];
                                    ogs_assert(plmn_id);

                                    while (ogs_yaml_iter_next(&plmn_id_iter)) {
                                        const char *plmn_id_key =
                                            ogs_yaml_iter_key(&plmn_id_iter);
                                        if (!plmn_id_key) {
                                            ogs_error("Invalid key in "
                                                    "mme.gummei.plmn_id");
                                            return OGS_ERROR;
                                        }
                                        if (!strcmp(plmn_id_key, "mcc")) {
                                            mcc = ogs_yaml_iter_value(
                                                    &plmn_id_iter);
                                            if (!mcc) {
                                                ogs_error("Cannot read "
                                                        "mme.gummei.plmn_id.mcc");
                                                return OGS_ERROR;
                                            }
                                        } else if (!strcmp(
                                                    plmn_id_key, "mnc")) {
                                            mnc = ogs_yaml_iter_value(
                                                    &plmn_id_iter);
                                            if (!mnc) {
                                                ogs_error("Cannot read "
                                                        "mme.gummei.plmn_id.mnc");
                                                return OGS_ERROR;
                                            }
                                        }
                                    }

                                    if (mcc && mnc) {
                                        ogs_plmn_id_build(plmn_id,
                                            atoi(mcc), atoi(mnc), strlen(mnc));
                                        gummei->num_of_plmn_id++;
                                    }

                                } while (ogs_yaml_iter_type(&plmn_id_array) ==
                                        YAML_SEQUENCE_NODE);
                            } else if (!strcmp(gummei_key, "mme_gid")) {
                                ogs_yaml_iter_t mme_gid_iter;
                                if (ogs_yaml_iter_recurse_values(
                                            &gummei_iter,
                                            &mme_gid_iter) != OGS_OK) {
                                    ogs_error("Cannot read mme.gummei.mme_gid");
                                    return OGS_ERROR;
                                }

                                do {
                                    uint16_t *mme_gid = NULL;
                                    const char *v = NULL;

                                    if (ogs_yaml_iter_type(&mme_gid_iter) ==
                                            YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&mme_gid_iter))
                                            break;
                                    }

                                    ogs_assert(gummei->num_of_mme_gid <
                                            GRP_PER_MME);
                                    mme_gid = &gummei->mme_gid[
                                        gummei->num_of_mme_gid];
                                    ogs_assert(mme_gid);

                                    v = ogs_yaml_iter_value(&mme_gid_iter);
                                    if (v) {
                                        *mme_gid = atoi(v);
                                        gummei->num_of_mme_gid++;
                                    }
                                } while (
                                    ogs_yaml_iter_type(&mme_gid_iter) ==
                                        YAML_SEQUENCE_NODE);
                            } else if (!strcmp(gummei_key, "mme_code")) {
                                ogs_yaml_iter_t mme_code_iter;
                                if (ogs_yaml_iter_recurse_values(
                                            &gummei_iter,
                                            &mme_code_iter) != OGS_OK) {
                                    ogs_error("Cannot read "
                                            "mme.gummei.mme_code");
                                    return OGS_ERROR;
                                }

                                do {
                                    uint8_t *mme_code = NULL;
                                    const char *v = NULL;

                                    ogs_assert(gummei->num_of_mme_code <
                                            CODE_PER_MME);
                                    mme_code = &gummei->mme_code[
                                        gummei->num_of_mme_code];
                                    ogs_assert(mme_code);

                                    if (ogs_yaml_iter_type(&mme_code_iter) ==
                                            YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&mme_code_iter))
                                            break;
                                    }

                                    v = ogs_yaml_iter_value(&mme_code_iter);
                                    if (v) {
                                        *mme_code = atoi(v);
                                        gummei->num_of_mme_code++;
                                    }
                                } while (
                                    ogs_yaml_iter_type(&mme_code_iter) ==
                                        YAML_SEQUENCE_NODE);
                            } else
                                ogs_warn("unknown key `%s`", gummei_key);
                        }

                        if (gummei->num_of_plmn_id &&
                            gummei->num_of_mme_gid && gummei->num_of_mme_code) {
                            self.num_of_served_gummei++;
                        } else {
                            ogs_warn("Ignore gummei : "
                                    "plmn_id(%d), mme_gid(%d), mme_code(%d)",
                                gummei->num_of_plmn_id,
                                gummei->num_of_mme_gid,
                                gummei->num_of_mme_code);
                            gummei->num_of_plmn_id = 0;
                            gummei->num_of_mme_gid = 0;
                            gummei->num_of_mme_code = 0;
                        }
                    } while (ogs_yaml_iter_type(&gummei_array) ==
                            YAML_SEQUENCE_NODE);
                } else if (!strcmp(mme_key, "tai")) {
                    int num_of_list0 = 0;
                    int num_of_list1 = 0;
                    ogs_eps_tai0_list_t *list0 = NULL;
                    ogs_eps_tai1_list_t *list1 = NULL;
                    ogs_eps_tai2_list_t *list2 = NULL;

                    ogs_assert(self.num_of_served_tai <
                            OGS_MAX_NUM_OF_SUPPORTED_TA);
                    list0 = &self.served_tai[self.num_of_served_tai].list0;
                    list1 = &self.served_tai[self.num_of_served_tai].list1;
                    list2 = &self.served_tai[self.num_of_served_tai].list2;

                    ogs_yaml_iter_t tai_array, tai_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &tai_array);
                    do {
                        const char *mcc = NULL, *mnc = NULL;
                        int num_of_tac = 0;
                        uint16_t start[OGS_MAX_NUM_OF_TAI];
                        uint16_t end[OGS_MAX_NUM_OF_TAI];

                        if (ogs_yaml_iter_type(&tai_array) ==
                                YAML_MAPPING_NODE) {
                            memcpy(&tai_iter, &tai_array,
                                    sizeof(ogs_yaml_iter_t));
                        } else if (ogs_yaml_iter_type(&tai_array) ==
                            YAML_SEQUENCE_NODE) {
                            if (!ogs_yaml_iter_next(&tai_array))
                                break;
                            ogs_yaml_iter_recurse(&tai_array,
                                    &tai_iter);
                        } else if (ogs_yaml_iter_type(&tai_array) ==
                                YAML_SCALAR_NODE) {
                            break;
                        } else
                            ogs_assert_if_reached();

                        while (ogs_yaml_iter_next(&tai_iter)) {
                            const char *tai_key = ogs_yaml_iter_key(&tai_iter);
                            if (!tai_key) {
                                ogs_error("Invalid key in mme.tai");
                                return OGS_ERROR;
                            }
                            if (!strcmp(tai_key, "plmn_id")) {
                                ogs_yaml_iter_t plmn_id_iter;

                                ogs_yaml_iter_recurse(&tai_iter, &plmn_id_iter);
                                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                                    const char *plmn_id_key =
                                        ogs_yaml_iter_key(&plmn_id_iter);
                                    if (!plmn_id_key) {
                                        ogs_error("Invalid key in "
                                                "mme.tai.plmn_id");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(plmn_id_key, "mcc")) {
                                        mcc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mcc) {
                                            ogs_error("Cannot read "
                                                    "mme.tai.plmn_id.mcc");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(plmn_id_key, "mnc")) {
                                        mnc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mnc) {
                                            ogs_error("Cannot read "
                                                    "mme.tai.plmn_id.mnc");
                                            return OGS_ERROR;
                                        }
                                    }
                                }
                            } else if (!strcmp(tai_key, "tac")) {
                                ogs_yaml_iter_t tac_iter;
                                if (ogs_yaml_iter_recurse_values(
                                            &tai_iter, &tac_iter) != OGS_OK) {
                                    ogs_error("Cannot read mme.tai.tac");
                                    return OGS_ERROR;
                                }
                                do {
                                    char *v = NULL;
                                    char *low = NULL, *high = NULL;

                                    if (ogs_yaml_iter_type(&tac_iter) ==
                                            YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&tac_iter))
                                            break;
                                    }

                                    v = (char *)ogs_yaml_iter_value(
                                                &tac_iter);
                                    if (v) {
                                        low = strsep(&v, "-");
                                        if (low && strlen(low) == 0)
                                            low = NULL;

                                        high = v;
                                        if (high && strlen(high) == 0)
                                            high = NULL;

                                        if (low) {
                                            ogs_assert(num_of_tac <
                                                OGS_MAX_NUM_OF_TAI);
                                            start[num_of_tac] = atoi(low);
                                            if (high) {
                                                end[num_of_tac] = atoi(high);
                                                if (end[num_of_tac] <
                                                    start[num_of_tac])
                                                    ogs_error(
                                                        "Invalid TAI range: "
                                                        "LOW:%s,HIGH:%s",
                                                            low, high);
                                                else if (
                                                    (end[num_of_tac]-
                                                    start[num_of_tac]+1) >
                                                        OGS_MAX_NUM_OF_TAI)
                                                    ogs_error(
                                                        "Overflow TAI range: "
                                                        "LOW:%s,HIGH:%s",
                                                            low, high);
                                                else
                                                    num_of_tac++;
                                            } else {
                                                end[num_of_tac] =
                                                    start[num_of_tac];
                                                num_of_tac++;
                                            }
                                        }
                                    }
                                } while (
                                    ogs_yaml_iter_type(&tac_iter) ==
                                        YAML_SEQUENCE_NODE);
                            } else
                                ogs_warn("unknown key `%s`", tai_key);
                        }

                        if (mcc && mnc && num_of_tac) {
                            if (num_of_tac == 1 && start[0] == end[0]) {
                                ogs_assert(list2->num < OGS_MAX_NUM_OF_TAI);

                                list2->type = OGS_TAI2_TYPE;

                                ogs_plmn_id_build(
                                    &list2->tai[list2->num].plmn_id,
                                    atoi(mcc), atoi(mnc), strlen(mnc));
                                list2->tai[list2->num].tac = start[0];

                                list2->num++;

                            } else {
                                int tac, count = 0;
                                for (tac = 0; tac < num_of_tac; tac++) {
                                    ogs_assert(end[tac] >= start[tac]);
                                    if (start[tac] == end[tac]) {
                                        ogs_assert(num_of_list0 <
                                                OGS_MAX_NUM_OF_TAI);

                                        list0->tai[num_of_list0].type =
                                            OGS_TAI0_TYPE;

                                        ogs_plmn_id_build(
                                            &list0->tai[num_of_list0].plmn_id,
                                            atoi(mcc), atoi(mnc), strlen(mnc));
                                        list0->tai[num_of_list0].
                                            tac[count] = start[tac];

                                        list0->tai[num_of_list0].num =
                                            ++count;

                                    } else if (start[tac] < end[tac]) {
                                        ogs_assert(num_of_list1 <
                                                OGS_MAX_NUM_OF_TAI);

                                        list1->tai[num_of_list1].type =
                                            OGS_TAI1_TYPE;

                                        ogs_plmn_id_build(
                                            &list1->tai[num_of_list1].plmn_id,
                                            atoi(mcc), atoi(mnc), strlen(mnc));
                                        list1->tai[num_of_list1].tac =
                                            start[tac];

                                        list1->tai[num_of_list1].num =
                                            end[tac]-start[tac]+1;

                                        num_of_list1++;
                                    }
                                }

                                if (count)
                                    num_of_list0++;
                            }
                        } else {
                            ogs_warn("Ignore tai : mcc(%p), mnc(%p), "
                                    "num_of_tac(%d)", mcc, mnc, num_of_tac);
                        }
                    } while (ogs_yaml_iter_type(&tai_array) ==
                            YAML_SEQUENCE_NODE);

                    if (list2->num || num_of_list1 || num_of_list0) {
                        self.num_of_served_tai++;
                    }
                } else if (!strcmp(mme_key, "access_control")) {
                    ogs_yaml_iter_t access_control_array, access_control_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &access_control_array);
                    do {
                        if (ogs_yaml_iter_type(&access_control_array) ==
                                YAML_MAPPING_NODE) {
                            memcpy(&access_control_iter, &access_control_array,
                                    sizeof(ogs_yaml_iter_t));
                        } else if (ogs_yaml_iter_type(&access_control_array) ==
                            YAML_SEQUENCE_NODE) {
                            if (!ogs_yaml_iter_next(&access_control_array))
                                break;
                            ogs_yaml_iter_recurse(&access_control_array,
                                    &access_control_iter);
                        } else if (ogs_yaml_iter_type(&access_control_array) ==
                            YAML_SCALAR_NODE) {
                            break;
                        } else
                            ogs_assert_if_reached();

                        ogs_assert(self.num_of_access_control <
                                OGS_MAX_NUM_OF_PLMN_PER_MME);

                        while (ogs_yaml_iter_next(&access_control_iter)) {
                            const char *mnc = NULL, *mcc = NULL;
                            int reject_cause = 0;
                            const char *access_control_key =
                                ogs_yaml_iter_key(&access_control_iter);
                            if (!access_control_key) {
                                ogs_error("Invalid key in mme.access_control");
                                return OGS_ERROR;
                            }
                            if (!strcmp(access_control_key,
                                        "default_reject_cause")) {
                                const char *v = ogs_yaml_iter_value(
                                        &access_control_iter);
                                if (!v) {
                                    ogs_error("Cannot read "
                                            "mme.access_control.default_reject_cause");
                                    return OGS_ERROR;
                                }
                                self.default_reject_cause = atoi(v);
                            } else if (!strcmp(access_control_key, "plmn_id")) {
                                ogs_yaml_iter_t plmn_id_iter;

                                ogs_yaml_iter_recurse(&access_control_iter,
                                        &plmn_id_iter);
                                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                                    const char *plmn_id_key =
                                        ogs_yaml_iter_key(&plmn_id_iter);
                                    if (!plmn_id_key) {
                                        ogs_error("Invalid key in "
                                                "mme.access_control.plmn_id");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(plmn_id_key, "reject_cause")) {
                                        const char *v = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.access_control.plmn_id.reject_cause");
                                            return OGS_ERROR;
                                        }
                                        reject_cause = atoi(v);
                                    } else if (!strcmp(plmn_id_key, "mcc")) {
                                        mcc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mcc) {
                                            ogs_error("Cannot read "
                                                    "mme.access_control.plmn_id.mcc");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(plmn_id_key, "mnc")) {
                                        mnc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mnc) {
                                            ogs_error("Cannot read "
                                                    "mme.access_control.plmn_id.mnc");
                                            return OGS_ERROR;
                                        }
                                    }
                                }

                                if (mcc && mnc) {
                                    ogs_plmn_id_build(
                                        &self.access_control[
                                            self.num_of_access_control].
                                                plmn_id,
                                        atoi(mcc), atoi(mnc), strlen(mnc));
                                    if (reject_cause)
                                        self.access_control[
                                            self.num_of_access_control].
                                                reject_cause = reject_cause;
                                    self.num_of_access_control++;
                                }
                            } else
                                ogs_warn("unknown key `%s`",
                                        access_control_key);
                        }

                    } while (ogs_yaml_iter_type(&access_control_array) ==
                            YAML_SEQUENCE_NODE);
                } else if (!strcmp(mme_key, "hss_map")) {
                    ogs_yaml_iter_t hss_map_array, hss_map_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &hss_map_array);
                    do {
                        if (ogs_yaml_iter_type(&hss_map_array) ==
                                YAML_MAPPING_NODE) {
                            memcpy(&hss_map_iter, &hss_map_array,
                                    sizeof(ogs_yaml_iter_t));
                        } else if (ogs_yaml_iter_type(&hss_map_array) ==
                            YAML_SEQUENCE_NODE) {
                            if (!ogs_yaml_iter_next(&hss_map_array))
                                break;
                            ogs_yaml_iter_recurse(&hss_map_array,
                                    &hss_map_iter);
                        } else if (ogs_yaml_iter_type(&hss_map_array) ==
                            YAML_SCALAR_NODE) {
                            break;
                        } else
                            ogs_assert_if_reached();

                        while (ogs_yaml_iter_next(&hss_map_iter)) {
                            const char *mnc = NULL, *mcc = NULL, *realm = NULL, *host = NULL;
                            const char *hss_map_key =
                                ogs_yaml_iter_key(&hss_map_iter);
                            if (!hss_map_key) {
                                ogs_error("Invalid key in mme.hss_map");
                                return OGS_ERROR;
                            }
                            if (!strcmp(hss_map_key, "plmn_id")) {
                                ogs_yaml_iter_t plmn_id_iter;

                                ogs_yaml_iter_recurse(&hss_map_iter,
                                        &plmn_id_iter);
                                while (ogs_yaml_iter_next(&plmn_id_iter)) {
                                    const char *plmn_id_key =
                                        ogs_yaml_iter_key(&plmn_id_iter);
                                    if (!plmn_id_key) {
                                        ogs_error("Invalid key in "
                                                "mme.hss_map.plmn_id");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(plmn_id_key, "host")) {
                                        const char *v = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.hss_map.plmn_id.host");
                                            return OGS_ERROR;
                                        }
                                        host = ogs_strndup(v, OGS_MAX_FQDN_LEN);
                                    } else if (!strcmp(plmn_id_key, "realm")) {
                                        const char *v = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.hss_map.plmn_id.realm");
                                            return OGS_ERROR;
                                        }
                                        realm = ogs_strndup(v,
                                                OGS_MAX_FQDN_LEN);
                                    } else if (!strcmp(plmn_id_key, "mcc")) {
                                        mcc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mcc) {
                                            ogs_error("Cannot read "
                                                    "mme.hss_map.plmn_id.mcc");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(plmn_id_key, "mnc")) {
                                        mnc = ogs_yaml_iter_value(
                                                &plmn_id_iter);
                                        if (!mnc) {
                                            ogs_error("Cannot read "
                                                    "mme.hss_map.plmn_id.mnc");
                                            return OGS_ERROR;
                                        }
                                    }
                                }

                                if (mcc && mnc) {
                                    ogs_plmn_id_t plmn_id;
                                    mme_hssmap_t *hssmap = NULL;

                                    ogs_plmn_id_build(&plmn_id,
                                        atoi(mcc), atoi(mnc), strlen(mnc));

                                    hssmap = mme_hssmap_add(&plmn_id, realm, host);
                                    ogs_assert(hssmap);
                                }
                            } else
                                ogs_warn("unknown key `%s`",
                                        hss_map_key);
                        }
                    } while (ogs_yaml_iter_type(&hss_map_array) ==
                            YAML_SEQUENCE_NODE);
                } else if (!strcmp(mme_key, "security")) {
                    ogs_yaml_iter_t security_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &security_iter);
                    while (ogs_yaml_iter_next(&security_iter)) {
                        const char *security_key =
                            ogs_yaml_iter_key(&security_iter);
                        if (!security_key) {
                            ogs_error("Invalid key in mme.security");
                            return OGS_ERROR;
                        }
                        if (!strcmp(security_key, "integrity_order")) {
                            ogs_yaml_iter_t integrity_order_iter;
                            if (ogs_yaml_iter_recurse_values(
                                        &security_iter,
                                        &integrity_order_iter) != OGS_OK) {
                                ogs_error("Cannot read "
                                        "mme.security.integrity_order");
                                return OGS_ERROR;
                            }

                            do {
                                const char *v = NULL;

                                if (ogs_yaml_iter_type(&integrity_order_iter) ==
                                        YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(
                                                &integrity_order_iter))
                                        break;
                                }

                                v = ogs_yaml_iter_value(&integrity_order_iter);
                                if (v) {
                                    int integrity_index =
                                        self.num_of_integrity_order;
                                    if (strcmp(v, "EIA0") == 0) {
                                        self.integrity_order[integrity_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_EIA0;
                                        self.num_of_integrity_order++;
                                    } else if (strcmp(v, "EIA1") == 0) {
                                        self.integrity_order[integrity_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EIA1;
                                        self.num_of_integrity_order++;
                                    } else if (strcmp(v, "EIA2") == 0) {
                                        self.integrity_order[integrity_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EIA2;
                                        self.num_of_integrity_order++;
                                    } else if (strcmp(v, "EIA3") == 0) {
                                        self.integrity_order[integrity_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EIA3;
                                        self.num_of_integrity_order++;
                                    }
                                }
                            } while (
                                ogs_yaml_iter_type(&integrity_order_iter) ==
                                    YAML_SEQUENCE_NODE);
                        } else if (!strcmp(security_key, "ciphering_order")) {
                            ogs_yaml_iter_t ciphering_order_iter;
                            if (ogs_yaml_iter_recurse_values(
                                        &security_iter,
                                        &ciphering_order_iter) != OGS_OK) {
                                ogs_error("Cannot read "
                                        "mme.security.ciphering_order");
                                return OGS_ERROR;
                            }

                            do {
                                const char *v = NULL;

                                if (ogs_yaml_iter_type(&ciphering_order_iter) ==
                                        YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(
                                                &ciphering_order_iter))
                                        break;
                                }

                                v = ogs_yaml_iter_value(&ciphering_order_iter);
                                if (v) {
                                    int ciphering_index =
                                        self.num_of_ciphering_order;
                                    if (strcmp(v, "EEA0") == 0) {
                                        self.ciphering_order[ciphering_index] =
                                            OGS_NAS_SECURITY_ALGORITHMS_EEA0;
                                        self.num_of_ciphering_order++;
                                    } else if (strcmp(v, "EEA1") == 0) {
                                        self.ciphering_order[ciphering_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EEA1;
                                        self.num_of_ciphering_order++;
                                    } else if (strcmp(v, "EEA2") == 0) {
                                        self.ciphering_order[ciphering_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EEA2;
                                        self.num_of_ciphering_order++;
                                    } else if (strcmp(v, "EEA3") == 0) {
                                        self.ciphering_order[ciphering_index] =
                                        OGS_NAS_SECURITY_ALGORITHMS_128_EEA3;
                                        self.num_of_ciphering_order++;
                                    }
                                }
                            } while (
                                ogs_yaml_iter_type(&ciphering_order_iter) ==
                                    YAML_SEQUENCE_NODE);
                        } else
                            ogs_warn("unknown key `%s`", security_key);
                    }
                } else if (!strcmp(mme_key, "network_name")) {
                    ogs_yaml_iter_t network_name_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &network_name_iter);

                    while (ogs_yaml_iter_next(&network_name_iter)) {
                        const char *network_name_key =
                        ogs_yaml_iter_key(&network_name_iter);
                        if (!network_name_key) {
                            ogs_error("Invalid key in mme.network_name");
                            return OGS_ERROR;
                        }
                        if (!strcmp(network_name_key, "full")) {
                            const char *v =
                                ogs_yaml_iter_value(&network_name_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.network_name.full");
                                return OGS_ERROR;
                            }
                            ogs_nas_build_network_name(&self.full_name, v);
                        } else if (!strcmp(network_name_key, "short")) {
                            const char *v =
                                ogs_yaml_iter_value(&network_name_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.network_name.short");
                                return OGS_ERROR;
                            }
                            ogs_nas_build_network_name(&self.short_name, v);
                        } else
                            ogs_warn("unknown key `%s`", network_name_key);
                    }
                } else if (!strcmp(mme_key, "sgsap")) {
                    ogs_yaml_iter_t sgsap_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &sgsap_iter);
                    while (ogs_yaml_iter_next(&sgsap_iter)) {
                        const char *sgsap_key = ogs_yaml_iter_key(&sgsap_iter);
                        if (!sgsap_key) {
                            ogs_error("Invalid key in mme.sgsap");
                            return OGS_ERROR;
                        }
                        if (!strcmp(sgsap_key, "client")) {
                            ogs_yaml_iter_t client_iter, client_array;
                            ogs_yaml_iter_recurse(&sgsap_iter, &client_array);
                            do {
                                mme_vlr_t *vlr = NULL;
                                ogs_plmn_id_t plmn_id;
#define MAX_NUM_OF_CSMAP            128 /* Num of TAI-LAI MAP per MME */
                                struct {
                                    const char *tai_mcc, *tai_mnc;
                                    const char *lai_mcc, *lai_mnc;
                                    const char *tac, *lac;
                                } map[MAX_NUM_OF_CSMAP];
                                int map_num = 0;
                                ogs_sockaddr_t *addr = NULL, *local_addr = NULL;
                                int family = AF_UNSPEC;
                                int i, hostname_num = 0, local_hostname_num = 0;
                                const char *hostname[OGS_MAX_NUM_OF_HOSTNAME],
                                    *local_hostname[OGS_MAX_NUM_OF_HOSTNAME];
                                uint16_t port = self.sgsap_port;

                                ogs_sockopt_t option;
                                bool is_option = false;

                                if (ogs_yaml_iter_type(&client_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&client_iter, &client_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&client_array) ==
                                    YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&client_array))
                                        break;
                                    ogs_yaml_iter_recurse(
                                            &client_array, &client_iter);
                                } else if (ogs_yaml_iter_type(&client_array) ==
                                    YAML_SCALAR_NODE) {
                                    break;
                                } else
                                    ogs_assert_if_reached();

                                while (ogs_yaml_iter_next(&client_iter)) {
                                    const char *client_key =
                                        ogs_yaml_iter_key(&client_iter);
                                    if (!client_key) {
                                        ogs_error("Invalid key in "
                                                "mme.sgsap.client");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(client_key, "family")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&client_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.sgsap.client.family");
                                            return OGS_ERROR;
                                        }
                                        family = atoi(v);
                                        if (family != AF_UNSPEC &&
                                            family != AF_INET &&
                                            family != AF_INET6) {
                                            ogs_warn("Ignore family(%d) : "
                                                "AF_UNSPEC(%d), "
                                                "AF_INET(%d), AF_INET6(%d) ",
                                                family,
                                                AF_UNSPEC, AF_INET, AF_INET6);
                                            family = AF_UNSPEC;
                                        }
                                    } else if (!strcmp(client_key, "address")) {
                                        ogs_yaml_iter_t hostname_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &client_iter,
                                                    &hostname_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "mme.sgsap.client.address");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                    break;
                                            }

                                            ogs_assert(hostname_num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                            hostname[hostname_num++] =
                                                ogs_yaml_iter_value(
                                                        &hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(client_key,
                                                "local_address")) {
                                        ogs_yaml_iter_t local_hostname_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &client_iter,
                                                    &local_hostname_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "mme.sgsap.client.local_address");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &local_hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                        &local_hostname_iter))
                                                    break;
                                            }

                                            ogs_assert(local_hostname_num <
                                                    OGS_MAX_NUM_OF_HOSTNAME);
                                            local_hostname
                                                [local_hostname_num++] =
                                                ogs_yaml_iter_value(
                                                        &local_hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &local_hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(client_key, "port")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&client_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.sgsap.client.port");
                                            return OGS_ERROR;
                                        }
                                        port = atoi(v);
                                        self.sgsap_port = port;
                                    } else if (!strcmp(client_key, "option")) {
                                        rv = ogs_app_parse_sockopt_config(
                                                &client_iter, &option);
                                        if (rv != OGS_OK) {
                                            ogs_error("ogs_app_parse_sockopt_"
                                                    "config() failed");
                                            return rv;
                                        }
                                        is_option = true;
                                    } else if (!strcmp(client_key, "map")) {
                                        ogs_yaml_iter_t map_iter;
                                        ogs_yaml_iter_recurse(
                                                &client_iter, &map_iter);

                                        map[map_num].tai_mcc = NULL;
                                        map[map_num].tai_mnc = NULL;
                                        map[map_num].tac = NULL;
                                        map[map_num].lai_mcc = NULL;
                                        map[map_num].lai_mnc = NULL;
                                        map[map_num].lac = NULL;

                                        while (ogs_yaml_iter_next(&map_iter)) {
                                            const char *map_key =
                                                ogs_yaml_iter_key(&map_iter);
                                            if (!map_key) {
                                                ogs_error("Invalid key in "
                                                        "mme.sgsap.client.map");
                                                return OGS_ERROR;
                                            }
                                            if (!strcmp(map_key, "tai")) {
                                                ogs_yaml_iter_t tai_iter;
                                                ogs_yaml_iter_recurse(&map_iter,
                                                        &tai_iter);

                                                while (ogs_yaml_iter_next(
                                                            &tai_iter)) {
                                                    const char *tai_key =
                                                        ogs_yaml_iter_key(
                                                                &tai_iter);
                                                    if (!tai_key) {
                                                        ogs_error("Invalid key in "
                                                                "mme.sgsap.client.map.tai");
                                                        return OGS_ERROR;
                                                    }

                                                    if (!strcmp(tai_key,
                                                                "plmn_id")) {
                                                        ogs_yaml_iter_t
                                                            plmn_id_iter;
                                                        ogs_yaml_iter_recurse(
                                                                &tai_iter,
                                                                &plmn_id_iter);

                                                        while (
                                                            ogs_yaml_iter_next(
                                                            &plmn_id_iter)) {
                                                            const char
                                                                *plmn_id_key =
                                                            ogs_yaml_iter_key(
                                                                &plmn_id_iter);
                                                            if (!plmn_id_key) {
                                                                ogs_error("Invalid key in "
                                                                        "mme.sgsap.client."
                                                                        "map.tai.plmn_id");
                                                                return OGS_ERROR;
                                                            }

                                                            if (!strcmp(
                                                                    plmn_id_key,
                                                                    "mcc")) {
                                                            map[map_num].
                                                                tai_mcc =
                                                            ogs_yaml_iter_value(
                                                                &plmn_id_iter);
                                                            if (!map[map_num].tai_mcc) {
                                                                ogs_error("Cannot read "
                                                                        "mme.sgsap.client."
                                                                        "map.tai.plmn_id.mcc");
                                                                return OGS_ERROR;
                                                            }
                                                            } else if (!strcmp(
                                                                plmn_id_key,
                                                                "mnc")) {
                                                            map[map_num].
                                                                tai_mnc =
                                                            ogs_yaml_iter_value(
                                                                &plmn_id_iter);
                                                            if (!map[map_num].tai_mnc) {
                                                                ogs_error("Cannot read "
                                                                        "mme.sgsap.client."
                                                                        "map.tai.plmn_id.mnc");
                                                                return OGS_ERROR;
                                                            }
                                                            } else
                                                            ogs_warn(
                                                            "unknown key `%s`",
                                                            plmn_id_key);
                                                        }
                                                    } else if (!strcmp(tai_key,
                                                                "tac")) {
                                                        map[map_num].tac =
                                                            ogs_yaml_iter_value(
                                                                &tai_iter);
                                                        if (!map[map_num].tac) {
                                                            ogs_error("Cannot read "
                                                                    "mme.sgsap.client.map."
                                                                    "tai.tac");
                                                            return OGS_ERROR;
                                                        }
                                                    } else
                                                        ogs_warn(
                                                            "unknown key `%s`",
                                                            tai_key);
                                                }
                                            } else if (!strcmp(map_key,
                                                        "lai")) {
                                                ogs_yaml_iter_t lai_iter;
                                                ogs_yaml_iter_recurse(&map_iter,
                                                        &lai_iter);

                                                while (ogs_yaml_iter_next(
                                                            &lai_iter)) {
                                                    const char *lai_key =
                                                        ogs_yaml_iter_key(
                                                                &lai_iter);
                                                    if (!lai_key) {
                                                        ogs_error("Invalid key in "
                                                                "mme.sgsap.client.map.lai");
                                                        return OGS_ERROR;
                                                    }

                                                    if (!strcmp(lai_key,
                                                                "plmn_id")) {
                                                        ogs_yaml_iter_t
                                                            plmn_id_iter;
                                                        ogs_yaml_iter_recurse(
                                                                &lai_iter,
                                                                &plmn_id_iter);

                                                        while (
                                                            ogs_yaml_iter_next(
                                                            &plmn_id_iter)) {
                                                            const char
                                                                *plmn_id_key =
                                                            ogs_yaml_iter_key(
                                                                &plmn_id_iter);
                                                            if (!plmn_id_key) {
                                                                ogs_error("Invalid key in "
                                                                        "mme.sgsap.client."
                                                                        "map.lai.plmn_id");
                                                                return OGS_ERROR;
                                                            }

                                                            if (!strcmp(
                                                                plmn_id_key,
                                                                "mcc")) {
                                                            map[map_num].
                                                                lai_mcc =
                                                            ogs_yaml_iter_value(
                                                                &plmn_id_iter);
                                                            if (!map[map_num].lai_mcc) {
                                                                ogs_error("Cannot read "
                                                                        "mme.sgsap.client."
                                                                        "map.lai.plmn_id.mcc");
                                                                return OGS_ERROR;
                                                            }
                                                            } else if (!strcmp(
                                                                plmn_id_key,
                                                                "mnc")) {
                                                            map[map_num].
                                                                lai_mnc =
                                                            ogs_yaml_iter_value(
                                                                &plmn_id_iter);
                                                            if (!map[map_num].lai_mnc) {
                                                                ogs_error("Cannot read "
                                                                        "mme.sgsap.client."
                                                                        "map.lai.plmn_id.mnc");
                                                                return OGS_ERROR;
                                                            }
                                                            } else
                                                            ogs_warn(
                                                            "unknown key `%s`",
                                                            plmn_id_key);
                                                        }
                                                    } else if (!strcmp(lai_key,
                                                                "lac")) {
                                                        map[map_num].lac =
                                                            ogs_yaml_iter_value(
                                                                    &lai_iter);
                                                        if (!map[map_num].lac) {
                                                            ogs_error("Cannot read "
                                                                    "mme.sgsap.client.map."
                                                                    "lai.lac");
                                                            return OGS_ERROR;
                                                        }
                                                    } else
                                                        ogs_warn(
                                                            "unknown key `%s`",
                                                            lai_key);
                                                }
                                            } else
                                                ogs_warn("unknown key `%s`",
                                                        map_key);
                                        }

                                        if (!map[map_num].tai_mcc) {
                                            ogs_error("No map.tai.plmn_id.mcc "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }
                                        if (!map[map_num].tai_mnc) {
                                            ogs_error("No map.tai.plmn_id.mnc "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }
                                        if (!map[map_num].tac) {
                                            ogs_error("No map.tai.tac "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }
                                        if (!map[map_num].lai_mcc) {
                                            ogs_error("No map.lai.plmn_id.mcc "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }
                                        if (!map[map_num].lai_mnc) {
                                            ogs_error("No map.lai.plmn_id.mnc "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }
                                        if (!map[map_num].lac) {
                                            ogs_error("No map.lai.lac "
                                                    "in configuration file");
                                            return OGS_ERROR;
                                        }

                                        map_num++;

                                    } else if (!strcmp(client_key, "tai")) {
                                        ogs_error(
                                            "tai/lai configuraton changed to "
                                            "map.tai/map.lai");
                                        ogs_log_print(OGS_LOG_ERROR,
                                            "sgsap:\n"
                                            "  client\n"
                                            "    address: 127.0.0.2\n"
                                            "    map:\n"
                                            "      tai:\n"
                                            "        plmn_id:\n"
                                            "          mcc: 001\n"
                                            "          mnc: 01\n"
                                            "        tac: 4131\n"
                                            "      lai:\n"
                                            "        plmn_id:\n"
                                            "          mcc: 001\n"
                                            "          mnc: 01\n"
                                            "        lac: 43691\n");
                                        return OGS_ERROR;
                                    } else if (!strcmp(client_key, "lai")) {
                                        ogs_error(
                                            "tai/lai configuraton changed to "
                                            "map.tai/map.lai");
                                        ogs_log_print(OGS_LOG_ERROR,
                                            "sgsap:\n"
                                            "  client\n"
                                            "    address: 127.0.0.2\n"
                                            "    map:\n"
                                            "      tai:\n"
                                            "        plmn_id:\n"
                                            "          mcc: 001\n"
                                            "          mnc: 01\n"
                                            "        tac: 4131\n"
                                            "      lai:\n"
                                            "        plmn_id:\n"
                                            "          mcc: 001\n"
                                            "          mnc: 01\n"
                                            "        lac: 43691\n");
                                        return OGS_ERROR;
                                    } else
                                        ogs_warn("unknown key `%s`",
                                                client_key);

                                }

                                if (map_num == 0) {
                                    ogs_error("No TAI-LAI Map");
                                    return OGS_ERROR;
                                }

                                addr = NULL;
                                for (i = 0; i < hostname_num; i++) {
                                    rv = ogs_addaddrinfo(&addr,
                                            family, hostname[i], port, 0);
                                    ogs_assert(rv == OGS_OK);
                                }

                                ogs_filter_ip_version(&addr,
                                        ogs_global_conf()->parameter.no_ipv4,
                                        ogs_global_conf()->parameter.no_ipv6,
                                        ogs_global_conf()->parameter.
                                        prefer_ipv4);

                                if (addr == NULL) continue;

                                local_addr = NULL;
                                for (i = 0; i < local_hostname_num; i++) {
                                    rv = ogs_addaddrinfo(&local_addr,
                                            family, local_hostname[i], port, 0);
                                    ogs_assert(rv == OGS_OK);
                                }

                                ogs_filter_ip_version(&local_addr,
                                        ogs_global_conf()->parameter.no_ipv4,
                                        ogs_global_conf()->parameter.no_ipv6,
                                        ogs_global_conf()->parameter.
                                        prefer_ipv4);

                                vlr = mme_vlr_add(addr, local_addr,
                                        is_option ? &option : NULL);
                                ogs_assert(vlr);

                                for (i = 0; i < map_num; i++) {
                                    mme_csmap_t *csmap = mme_csmap_add(vlr);
                                    ogs_assert(csmap);

                                    ogs_plmn_id_build(&plmn_id,
                                            atoi(map[i].tai_mcc),
                                            atoi(map[i].tai_mnc),
                                            strlen(map[i].tai_mnc));
                                    ogs_nas_from_plmn_id(
                                            &csmap->tai.nas_plmn_id, &plmn_id);
                                    csmap->tai.tac = atoi(map[i].tac);
                                    ogs_plmn_id_build(&plmn_id,
                                            atoi(map[i].lai_mcc),
                                            atoi(map[i].lai_mnc),
                                            strlen(map[i].lai_mnc));
                                    ogs_nas_from_plmn_id(
                                            &csmap->lai.nas_plmn_id, &plmn_id);
                                    csmap->lai.lac = atoi(map[i].lac);
                                }
                            } while (ogs_yaml_iter_type(&client_array) ==
                                    YAML_SEQUENCE_NODE);
                        } else
                            ogs_warn("unknown key `%s`", sgsap_key);
                    }
                } else if (!strcmp(mme_key, "mme_name")) {
                    const char *v = ogs_yaml_iter_value(&mme_iter);
                    if (!v) {
                        ogs_error("Cannot read mme.mme_name");
                        return OGS_ERROR;
                    }
                    self.mme_name = v;
                } else if (!strcmp(mme_key, "eir")) {
                    ogs_yaml_iter_t eir_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &eir_iter);

                    while (ogs_yaml_iter_next(&eir_iter)) {
                        const char *eir_key = ogs_yaml_iter_key(&eir_iter);
                        if (!eir_key) {
                            ogs_error("Invalid key in mme.eir");
                            return OGS_ERROR;
                        }
                        if (!strcmp(eir_key, "enabled")) {
                            int enabled = ogs_yaml_iter_bool(&eir_iter);
                            if (enabled == OGS_ERROR) {
                                ogs_error("Cannot read mme.eir.enabled");
                                return OGS_ERROR;
                            }
                            self.eir.enabled = enabled;
                        } else if (!strcmp(eir_key, "host")) {
                            const char *v = ogs_yaml_iter_value(&eir_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.eir.host");
                                return OGS_ERROR;
                            }
                            self.eir.host = v;
                        } else if (!strcmp(eir_key, "realm")) {
                            const char *v = ogs_yaml_iter_value(&eir_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.eir.realm");
                                return OGS_ERROR;
                            }
                            self.eir.realm = v;
                        } else if (!strcmp(eir_key, "timeout")) {
                            const char *v = ogs_yaml_iter_value(&eir_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.eir.timeout");
                                return OGS_ERROR;
                            }
                            self.eir.timeout = atoi(v);
                        } else if (!strcmp(eir_key, "unknown_action")) {
                            rv = ogs_app_parse_eir_action(&eir_iter,
                                    eir_key, &self.eir.unknown_action);
                            if (rv != OGS_OK) return rv;
                        } else if (!strcmp(eir_key, "failure_action")) {
                            rv = ogs_app_parse_eir_action(&eir_iter,
                                    eir_key, &self.eir.failure_action);
                            if (rv != OGS_OK) return rv;
                        } else if (!strcmp(eir_key, "missing_pei_action")) {
                            rv = ogs_app_parse_eir_action(&eir_iter,
                                    eir_key, &self.eir.missing_pei_action);
                            if (rv != OGS_OK) return rv;
                        } else
                            ogs_warn("unknown key `%s`", eir_key);
                    }
                } else if (!strcmp(mme_key, "time")) {
                    ogs_yaml_iter_t time_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &time_iter);
                    while (ogs_yaml_iter_next(&time_iter)) {
                        const char *time_key = ogs_yaml_iter_key(&time_iter);
                        if (!time_key) {
                            ogs_error("Invalid key in mme.time");
                            return OGS_ERROR;
                        }
                        if (!strcmp(time_key, "t3402")) {
                            rv = ogs_app_parse_timer_seconds("mme",
                                    &time_iter, &self.time.t3402.value);
                            if (rv != OGS_OK)
                                return rv;
                        } else if (!strcmp(time_key, "t3396")) {
                            rv = ogs_app_parse_timer_seconds("mme",
                                    &time_iter, &self.time.t3396.value);
                            if (rv != OGS_OK)
                                return rv;
                        } else if (!strcmp(time_key, "t3412")) {
                            rv = ogs_app_parse_timer_seconds("mme",
                                    &time_iter, &self.time.t3412.value);
                            if (rv != OGS_OK)
                                return rv;
                        } else if (!strcmp(time_key, "t3423")) {
                            rv = ogs_app_parse_timer_seconds("mme",
                                    &time_iter, &self.time.t3423.value);
                            if (rv != OGS_OK)
                                return rv;
                        } else if (!strcmp(time_key, "t3512")) {
                            /* handle config in amf */
                        } else if (!strcmp(time_key, "nf_instance")) {
                            /* handle config in app library */
                        } else if (!strcmp(time_key, "subscription")) {
                            /* handle config in app library */
                        } else if (!strcmp(time_key, "message")) {
                            /* handle config in app library */
                        } else if (!strcmp(time_key, "handover")) {
                            /* handle config in app library */
                        } else
                            ogs_warn("unknown key `%s`", time_key);
                    }
                } else if (!strcmp(mme_key, "metrics")) {
                    /* handle config in metrics library */
                } else if (!strcmp(mme_key, "dns")) {
#ifndef MME_HAVE_CARES
                    ogs_error("`mme.dns` is configured, but this MME was "
                            "built without c-ares support");
                    return OGS_ERROR;
#else
                    ogs_yaml_iter_t dns_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &dns_iter);
                    self.dns.enabled = true;
                    while (ogs_yaml_iter_next(&dns_iter)) {
                        const char *dns_key = ogs_yaml_iter_key(&dns_iter);
                        if (!dns_key) {
                            ogs_error("Invalid key in mme.dns");
                            return OGS_ERROR;
                        }
                        if (!strcmp(dns_key, "server")) {
                            ogs_yaml_iter_t server_array, server_iter;
                            ogs_yaml_iter_recurse(&dns_iter, &server_array);
                            do {
                                const char *address = NULL;
                                uint16_t port = 53;

                                if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&server_iter, &server_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&server_array))
                                        break;
                                    ogs_yaml_iter_recurse(
                                            &server_array, &server_iter);
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_SCALAR_NODE) {
                                    break;
                                } else
                                    ogs_assert_if_reached();

                                while (ogs_yaml_iter_next(&server_iter)) {
                                    const char *server_key =
                                        ogs_yaml_iter_key(&server_iter);
                                    if (!server_key) {
                                        ogs_error("Invalid key in "
                                                "mme.dns.server");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(server_key, "address")) {
                                        address =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!address) {
                                            ogs_error("Cannot read "
                                                    "mme.dns.server.address");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(server_key, "port")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "mme.dns.server.port");
                                            return OGS_ERROR;
                                        }
                                        port = atoi(v);
                                    } else
                                        ogs_warn("unknown key `%s`",
                                                server_key);
                                }

                                if (address &&
                                    self.dns.num_of_server <
                                        MME_DNS_MAX_SERVER) {
                                    self.dns.server[
                                        self.dns.num_of_server].address =
                                            address;
                                    self.dns.server[
                                        self.dns.num_of_server].port = port;
                                    self.dns.num_of_server++;
                                }
                            } while (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE);
                        } else if (!strcmp(dns_key, "timeout")) {
                            const char *v = ogs_yaml_iter_value(&dns_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.dns.timeout");
                                return OGS_ERROR;
                            }
                            self.dns.timeout = atoi(v);
                        } else if (!strcmp(dns_key, "retries")) {
                            const char *v = ogs_yaml_iter_value(&dns_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.dns.retries");
                                return OGS_ERROR;
                            }
                            self.dns.retries = atoi(v);
                        } else if (!strcmp(dns_key, "cache_ttl")) {
                            const char *v = ogs_yaml_iter_value(&dns_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.dns.cache_ttl");
                                return OGS_ERROR;
                            }
                            self.dns.cache_ttl = atoi(v);
                        } else if (!strcmp(dns_key, "guard_timeout")) {
                            const char *v = ogs_yaml_iter_value(&dns_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.dns.guard_timeout");
                                return OGS_ERROR;
                            }
                            self.dns.guard_timeout = atoi(v);
                        } else if (!strcmp(dns_key, "protocol")) {
                            const char *v = ogs_yaml_iter_value(&dns_iter);
                            if (!v) {
                                ogs_error("Cannot read mme.dns.protocol");
                                return OGS_ERROR;
                            }
                            if (!strcmp(v, "auto"))
                                self.dns.protocol = 0;
                            else if (!strcmp(v, "s5"))
                                self.dns.protocol = 1;
                            else if (!strcmp(v, "s8"))
                                self.dns.protocol = 2;
                            else {
                                ogs_error("unknown mme.dns.protocol "
                                        "`%s` (auto|s5|s8)", v);
                                return OGS_ERROR;
                            }
                        } else
                            ogs_warn("unknown key `%s`", dns_key);
                    }

                    if (self.dns.num_of_server == 0) {
                        ogs_error("`mme.dns` is configured "
                                "without any `server`");
                        return OGS_ERROR;
                    }
#endif /* MME_HAVE_CARES */
                } else if (!strcmp(mme_key, "emergency")) {
                    ogs_yaml_iter_t emerg_iter;
                    ogs_yaml_iter_recurse(&mme_iter, &emerg_iter);
                    while (ogs_yaml_iter_next(&emerg_iter)) {
                        const char *emerg_key = ogs_yaml_iter_key(&emerg_iter);
                        if (!emerg_key) {
                            ogs_error("Invalid key in mme.emergency");
                            return OGS_ERROR;
                        }
                        if (!strcmp(emerg_key, "dnn")) {
                            const char *dnn = ogs_yaml_iter_value(&emerg_iter);
                            if (!dnn) {
                                ogs_error("Cannot read mme.emergency.dnn");
                                return OGS_ERROR;
                            }
                            self.emergency.dnn = dnn;
                        } else if (!strcmp(emerg_key, "number")) {
                            ogs_yaml_iter_t number_array, number_iter;
                            ogs_yaml_iter_recurse(&emerg_iter, &number_array);
                            do {
                                const char *digits = NULL;
                                uint8_t categories = 0;

                                if (ogs_yaml_iter_type(&number_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&number_iter, &number_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&number_array) ==
                                        YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&number_array))
                                        break;
                                    ogs_yaml_iter_recurse(&number_array, &number_iter);
                                } else if (ogs_yaml_iter_type(&number_array) ==
                                        YAML_SCALAR_NODE) {
                                    break;
                                } else
                                    ogs_assert_if_reached();

                                while (ogs_yaml_iter_next(&number_iter)) {
                                    const char *number_key =
                                        ogs_yaml_iter_key(&number_iter);
                                    if (!number_key) {
                                        ogs_error("Invalid key in "
                                                "mme.emergency.number");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(number_key, "digits")) {
                                        digits = ogs_yaml_iter_value(&number_iter);
                                        if (!digits) {
                                            ogs_error("Cannot read "
                                                    "mme.emergency.number.digits");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(number_key, "categories")) {
                                        ogs_yaml_iter_t categories_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &number_iter,
                                                    &categories_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "mme.emergency.number.categories");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            const char *v = NULL;

                                            if (ogs_yaml_iter_type(&categories_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &categories_iter))
                                                    break;
                                            }

                                            v = ogs_yaml_iter_value(&categories_iter);
                                            if (v) {
                                                if (strstr(v, "police")) {
                                                    categories |=
                                                        OGS_NAS_SERVICE_CATEGORY_POLICE;
                                                } else if (strstr(v, "ambulance")) {
                                                    categories |=
                                                        OGS_NAS_SERVICE_CATEGORY_AMBULANCE;
                                                } else if (strstr(v, "fire")) {
                                                    categories |=
                                                        OGS_NAS_SERVICE_CATEGORY_FIRE_BRIGADE;
                                                } else if (strstr(v, "marine")) {
                                                    categories |=
                                                        OGS_NAS_SERVICE_CATEGORY_MARINE_GUARD;
                                                } else if (strstr(v, "mountain")) {
                                                    categories |=
                                                        OGS_NAS_SERVICE_CATEGORY_MOUNTAIN_RESCUE;
                                                } else {
                                                    categories = strtol(v, NULL, 0);
                                                    if (categories < 1 || categories > 0x1f)
                                                        ogs_warn("invalid categories `%s`", v);
                                                }
                                            }
                                        } while (
                                            ogs_yaml_iter_type(&categories_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else
                                        ogs_warn("unknown key `%s`", number_key);
                                }
                                if (digits && categories > 0 && categories <= 0x1f)
                                    mme_emerg_add(categories, digits);
                            } while (ogs_yaml_iter_type(&number_array) ==
                                YAML_SEQUENCE_NODE);
                        } else
                            ogs_warn("unknown key `%s`", emerg_key);
                    }
                } else
                    ogs_warn("unknown key `%s`", mme_key);
            }
        }
    }

    rv = mme_context_validation();
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

mme_sgsn_t *mme_sgsn_add(ogs_sockaddr_t *addr)
{
    mme_sgsn_t *sgsn = NULL;

    ogs_assert(addr);

    ogs_pool_alloc(&mme_sgsn_pool, &sgsn);
    ogs_assert(sgsn);
    memset(sgsn, 0, sizeof *sgsn);

    sgsn->gnode.sa_list = addr;

    ogs_list_init(&sgsn->gnode.local_list);
    ogs_list_init(&sgsn->gnode.remote_list);

    ogs_list_init(&sgsn->route_list);
    //ogs_list_init(&sgsn->sgsn_ue_list);

    ogs_list_add(&self.sgsn_list, sgsn);

    return sgsn;
}

void mme_sgsn_remove(mme_sgsn_t *sgsn)
{
    mme_sgsn_route_t *rt = NULL, *next_rt = NULL;
    ogs_assert(sgsn);

    ogs_list_remove(&self.sgsn_list, sgsn);

    ogs_gtp_xact_delete_all(&sgsn->gnode);
    ogs_freeaddrinfo(sgsn->gnode.sa_list);

     /* Free routes in list */
    ogs_list_for_each_safe(&sgsn->route_list, next_rt, rt) {
        ogs_list_remove(&sgsn->route_list, rt);
        ogs_pool_free(&mme_sgsn_route_pool, rt);
    }

    ogs_pool_free(&mme_sgsn_pool, sgsn);
}

void mme_sgsn_remove_all(void)
{
    mme_sgsn_t *sgsn = NULL, *next_sgsn = NULL;

    ogs_list_for_each_safe(&self.sgsn_list, next_sgsn, sgsn)
        mme_sgsn_remove(sgsn);
}

mme_sgsn_t *mme_sgsn_find_by_addr(const ogs_sockaddr_t *addr)
{
    mme_sgsn_t *sgsn = NULL;

    ogs_assert(addr);

    ogs_list_for_each(&self.sgsn_list, sgsn) {
        if (ogs_sockaddr_is_equal(&sgsn->gnode.addr, addr) == true)
            break;
    }

    return sgsn;
}

/* Find SGSN holding route provided in params. Return SGSN configured as default
 * routing if no matching route found. */
mme_sgsn_t *mme_sgsn_find_by_routing_address(const ogs_nas_rai_t *rai, uint16_t cell_id)
{
    mme_sgsn_t *sgsn = NULL;
    ogs_list_for_each(&self.sgsn_list, sgsn) {
        mme_sgsn_route_t *rt = NULL;
        ogs_list_for_each(&sgsn->route_list, rt) {
            if (rt->cell_id == cell_id &&
                memcmp(&rt->rai, rai, sizeof(ogs_nas_rai_t)) == 0)
                return sgsn;
        }
    }

    /* If no exact match found, try using any with same RAI: */
    ogs_list_for_each(&self.sgsn_list, sgsn) {
        mme_sgsn_route_t *rt = NULL;
        ogs_list_for_each(&sgsn->route_list, rt) {
            if (memcmp(&rt->rai, rai, sizeof(ogs_nas_rai_t)) == 0)
                return sgsn;
        }
    }

    /* No route found, return default route if available: */
    return mme_sgsn_find_by_default_routing_address();
}

/* Return SGSN configured as default routing */
mme_sgsn_t *mme_sgsn_find_by_default_routing_address(void)
{
    mme_sgsn_t *sgsn = NULL;
    ogs_list_for_each(&self.sgsn_list, sgsn) {
        if (sgsn->default_route)
            return sgsn;
    }
    return NULL;
}

mme_sgw_t *mme_sgw_add(ogs_sockaddr_t *addr)
{
    mme_sgw_t *sgw = NULL;

    ogs_assert(addr);

    ogs_pool_alloc(&mme_sgw_pool, &sgw);
    ogs_assert(sgw);
    memset(sgw, 0, sizeof *sgw);

    sgw->gnode.sa_list = addr;

    ogs_list_init(&sgw->gnode.local_list);
    ogs_list_init(&sgw->gnode.remote_list);

    ogs_list_init(&sgw->sgw_ue_list);

    ogs_list_add(&self.sgw_list, sgw);

    return sgw;
}

void mme_sgw_remove(mme_sgw_t *sgw)
{
    ogs_assert(sgw);

    ogs_list_remove(&self.sgw_list, sgw);

    ogs_gtp_xact_delete_all(&sgw->gnode);
    ogs_freeaddrinfo(sgw->gnode.sa_list);

    ogs_pool_free(&mme_sgw_pool, sgw);
}

void mme_sgw_remove_all(void)
{
    mme_sgw_t *sgw = NULL, *next_sgw = NULL;

    ogs_list_for_each_safe(&self.sgw_list, next_sgw, sgw)
        mme_sgw_remove(sgw);
}

mme_sgw_t *mme_sgw_find_by_addr(const ogs_sockaddr_t *addr)
{
    mme_sgw_t *sgw = NULL;

    ogs_assert(addr);

    ogs_list_for_each(&self.sgw_list, sgw) {
        if (ogs_sockaddr_is_equal(&sgw->gnode.addr, addr) == true)
            break;
    }

    return sgw;
}

mme_pgw_t *mme_pgw_add(ogs_sockaddr_t *addr)
{
    mme_pgw_t *pgw = NULL;

    ogs_assert(addr);

    ogs_pool_alloc(&mme_pgw_pool, &pgw);
    ogs_assert(pgw);
    memset(pgw, 0, sizeof *pgw);

    pgw->sa_list = addr;

    ogs_list_add(&self.pgw_list, pgw);

    return pgw;
}

void mme_pgw_remove(mme_pgw_t *pgw)
{
    ogs_assert(pgw);

    ogs_list_remove(&self.pgw_list, pgw);

    ogs_freeaddrinfo(pgw->sa_list);
    ogs_pool_free(&mme_pgw_pool, pgw);
}

void mme_pgw_remove_all(void)
{
    mme_pgw_t *pgw = NULL, *next_pgw = NULL;

    ogs_list_for_each_safe(&self.pgw_list, next_pgw, pgw)
        mme_pgw_remove(pgw);
}

static bool compare_apn_enb_info(
    const mme_pgw_t *pgw, const mme_sess_t *sess)
{
    mme_ue_t *mme_ue = NULL;
    int i;

    ogs_assert(pgw);
    ogs_assert(sess);
    ogs_assert(sess->session);
    ogs_assert(sess->session->name);
    mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
    ogs_assert(mme_ue);

    for (i = 0; i < pgw->num_of_apn; i++)
      if (!ogs_strcasecmp(pgw->apn[i], sess->session->name)) return true;

    for (i = 0; i < pgw->num_of_e_cell_id; i++)
      if (pgw->e_cell_id[i] == mme_ue->e_cgi.cell_id) return true;

    for (i = 0; i < pgw->num_of_tac; i++)
      if (pgw->tac[i] == mme_ue->tai.tac) return true;

    return false;
}

ogs_sockaddr_t *mme_pgw_addr_find_by_apn_enb(
    ogs_list_t *list, int family, const mme_sess_t *sess)
{
    mme_pgw_t *pgw = NULL;
    ogs_assert(list);

    ogs_list_for_each(list, pgw) {
        ogs_assert(pgw->sa_list);
        ogs_sockaddr_t *addr = pgw->sa_list;

        while (addr) {
            if (addr->ogs_sa_family == family &&
                (!sess || compare_apn_enb_info(pgw, sess))) {
                return addr;
            }
            addr = addr->next;
        }
    }

    return NULL;
}

mme_vlr_t *mme_vlr_add(
        ogs_sockaddr_t *sa_list,
        ogs_sockaddr_t *local_sa_list,
        ogs_sockopt_t *option)
{
    mme_vlr_t *vlr = NULL;

    ogs_assert(sa_list);

    ogs_pool_alloc(&mme_vlr_pool, &vlr);
    ogs_assert(vlr);
    memset(vlr, 0, sizeof *vlr);

    vlr->max_num_of_ostreams = OGS_DEFAULT_SCTP_MAX_NUM_OF_OSTREAMS;
    vlr->ostream_id = 0;

    vlr->sa_list = sa_list;
    vlr->local_sa_list = local_sa_list;
    if (option) {
        vlr->max_num_of_ostreams = option->sctp.sinit_num_ostreams;
        vlr->option = ogs_memdup(option, sizeof *option);
    }

    ogs_list_add(&self.vlr_list, vlr);

    return vlr;
}

void mme_vlr_remove(mme_vlr_t *vlr)
{
    ogs_assert(vlr);

    ogs_list_remove(&self.vlr_list, vlr);

    mme_vlr_close(vlr);

    ogs_freeaddrinfo(vlr->sa_list);
    ogs_freeaddrinfo(vlr->local_sa_list);
    if (vlr->option)
        ogs_free(vlr->option);

    ogs_pool_free(&mme_vlr_pool, vlr);
}

void mme_vlr_remove_all(void)
{
    mme_vlr_t *vlr = NULL, *next_vlr = NULL;

    ogs_list_for_each_safe(&self.vlr_list, next_vlr, vlr)
        mme_vlr_remove(vlr);
}

void mme_vlr_close(mme_vlr_t *vlr)
{
    ogs_assert(vlr);

    if (vlr->poll) {
        ogs_pollset_remove(vlr->poll);
        vlr->poll = NULL;
    }
    if (vlr->sock) {
        ogs_sctp_destroy(vlr->sock);
        vlr->sock = NULL;
    }
}

mme_vlr_t *mme_vlr_find_by_sock(const ogs_sock_t *sock)
{
    mme_vlr_t *vlr = NULL;
    ogs_assert(sock);

    ogs_list_for_each(&self.vlr_list, vlr) {
        if (vlr->sock == sock)
            return vlr;
    }

    return NULL;
}

mme_csmap_t *mme_csmap_add(mme_vlr_t *vlr)
{
    mme_csmap_t *csmap = NULL;

    ogs_assert(vlr);

    ogs_pool_alloc(&mme_csmap_pool, &csmap);
    ogs_assert(csmap);
    memset(csmap, 0, sizeof *csmap);

    csmap->vlr = vlr;

    ogs_list_add(&self.csmap_list, csmap);

    return csmap;
}

void mme_csmap_remove(mme_csmap_t *csmap)
{
    ogs_assert(csmap);

    ogs_list_remove(&self.csmap_list, csmap);

    ogs_pool_free(&mme_csmap_pool, csmap);
}

void mme_csmap_remove_all(void)
{
    mme_csmap_t *csmap = NULL, *next_csmap = NULL;

    ogs_list_for_each_safe(&self.csmap_list, next_csmap, csmap)
        mme_csmap_remove(csmap);
}

mme_csmap_t *mme_csmap_find_by_tai(const ogs_eps_tai_t *tai)
{
    mme_csmap_t *csmap = NULL;
    ogs_assert(tai);

    ogs_list_for_each(&self.csmap_list, csmap) {
        ogs_nas_eps_tai_t ogs_nas_tai;
        ogs_nas_from_plmn_id(&ogs_nas_tai.nas_plmn_id, &tai->plmn_id);
        ogs_nas_tai.tac = tai->tac;
        if (memcmp(&csmap->tai, &ogs_nas_tai, sizeof(ogs_nas_eps_tai_t)) == 0)
            return csmap;
    }

    return NULL;
}

mme_csmap_t *mme_csmap_find_by_nas_lai(const ogs_nas_lai_t *lai)
{
    mme_csmap_t *csmap = NULL;
    ogs_assert(lai);

    ogs_list_for_each(&self.csmap_list, csmap) {
        if (memcmp(&csmap->lai, lai, sizeof *lai) == 0)
            return csmap;
    }

    return NULL;
}

mme_hssmap_t *mme_hssmap_add(ogs_plmn_id_t *plmn_id, const char *realm,
                             const char *host)
{
    mme_hssmap_t *hssmap = NULL;

    ogs_assert(plmn_id);

    ogs_pool_alloc(&mme_hssmap_pool, &hssmap);
    ogs_assert(hssmap);
    memset(hssmap, 0, sizeof *hssmap);

    hssmap->plmn_id = *plmn_id;
    if (realm)
        hssmap->realm = ogs_strdup(realm);
    else
        hssmap->realm = ogs_epc_domain_from_plmn_id(plmn_id);

    if (host)
        hssmap->host = ogs_strdup(host);
    else
        hssmap->host = NULL;

    ogs_list_add(&self.hssmap_list, hssmap);

    return hssmap;
}

void mme_hssmap_remove(mme_hssmap_t *hssmap)
{
    ogs_assert(hssmap);

    ogs_list_remove(&self.hssmap_list, hssmap);

    if (hssmap->realm != NULL)
        ogs_free(hssmap->realm);

    if (hssmap->host != NULL)
        ogs_free(hssmap->host);

    ogs_pool_free(&mme_hssmap_pool, hssmap);
}

void mme_hssmap_remove_all(void)
{
    mme_hssmap_t *hssmap = NULL, *next_hssmap = NULL;

    ogs_list_for_each_safe(&self.hssmap_list, next_hssmap, hssmap)
        mme_hssmap_remove(hssmap);
}

mme_hssmap_t *mme_hssmap_find_by_imsi_bcd(const char *imsi_bcd)
{
    mme_hssmap_t *hssmap = NULL;
    ogs_assert(imsi_bcd);

    ogs_list_for_each(&self.hssmap_list, hssmap) {
        char plmn_id_str[OGS_PLMNIDSTRLEN] = "";

        ogs_plmn_id_to_string(&hssmap->plmn_id, plmn_id_str);
        if (strncmp(plmn_id_str, imsi_bcd, strlen(plmn_id_str)) == 0) {
            return hssmap;
        }
    }

    return NULL;
}

void mme_ue_set_hss_identity(mme_ue_t *mme_ue,
        const uint8_t *host, size_t host_len,
        const uint8_t *realm, size_t realm_len)
{
    char *new_host = NULL, *new_realm = NULL;
    bool same_host, same_realm;

    ogs_assert(mme_ue);

    if (!host || !host_len || !realm || !realm_len) {
        ogs_warn("[%s] Cannot set incomplete HSS identity "
                "[host:%s/%zu realm:%s/%zu]",
                mme_ue->imsi_bcd,
                host ? "present" : "missing", host_len,
                realm ? "present" : "missing", realm_len);
        return;
    }

    same_host = mme_ue->hss_host &&
        strlen(mme_ue->hss_host) == host_len &&
        memcmp(mme_ue->hss_host, host, host_len) == 0;
    same_realm = mme_ue->hss_realm &&
        strlen(mme_ue->hss_realm) == realm_len &&
        memcmp(mme_ue->hss_realm, realm, realm_len) == 0;

    if (same_host && same_realm)
        return;

    /* Diameter AVPs are OctetStrings and not NUL-terminated. Allocate the
     * new pair before releasing the old pair so host/realm are replaced
     * together in the MME event thread. */
    new_host = ogs_strndup((const char *)host, host_len);
    ogs_assert(new_host);
    new_realm = ogs_strndup((const char *)realm, realm_len);
    ogs_assert(new_realm);

    if (mme_ue->hss_host || mme_ue->hss_realm) {
        ogs_info("[%s] HSS identity changed [%s/%s] -> [%.*s/%.*s]",
                mme_ue->imsi_bcd,
                mme_ue->hss_host ? mme_ue->hss_host : "-",
                mme_ue->hss_realm ? mme_ue->hss_realm : "-",
                (int)host_len, (const char *)host,
                (int)realm_len, (const char *)realm);
    }

    if (mme_ue->hss_host)
        ogs_free(mme_ue->hss_host);
    if (mme_ue->hss_realm)
        ogs_free(mme_ue->hss_realm);

    mme_ue->hss_host = new_host;
    mme_ue->hss_realm = new_realm;
}

void mme_ue_clear_hss_identity(mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);

    if (!mme_ue->hss_host && !mme_ue->hss_realm)
        return;

    ogs_debug("[%s] Forget HSS identity [%s/%s]",
            mme_ue->imsi_bcd,
            mme_ue->hss_host ? mme_ue->hss_host : "-",
            mme_ue->hss_realm ? mme_ue->hss_realm : "-");

    if (mme_ue->hss_host) {
        ogs_free(mme_ue->hss_host);
        mme_ue->hss_host = NULL;
    }
    if (mme_ue->hss_realm) {
        ogs_free(mme_ue->hss_realm);
        mme_ue->hss_realm = NULL;
    }
}

mme_enb_t *mme_enb_add(ogs_sock_t *sock, ogs_sockaddr_t *addr)
{
    mme_enb_t *enb = NULL;
    mme_event_t e;

    ogs_assert(sock);
    ogs_assert(addr);

    ogs_pool_id_calloc(&mme_enb_pool, &enb);
    if (!enb) {
        ogs_error("ogs_pool_id_calloc() failed");
        return NULL;
    }

    enb->sctp.sock = sock;
    enb->sctp.addr = addr;
    enb->sctp.type = mme_enb_sock_type(enb->sctp.sock);

    if (enb->sctp.type == SOCK_STREAM) {
        enb->sctp.poll.read = ogs_pollset_add(ogs_app()->pollset,
            OGS_POLLIN, sock->fd, s1ap_recv_upcall, sock);
        ogs_assert(enb->sctp.poll.read);

        ogs_list_init(&enb->sctp.write_queue);
    }

    enb->max_num_of_ostreams = 0;
    enb->ostream_id = 0;

    ogs_list_init(&enb->enb_ue_list);

    ogs_hash_set(self.enb_addr_hash,
            enb->sctp.addr, sizeof(ogs_sockaddr_t), enb);

    memset(&e, 0, sizeof(e));
    e.enb_id = enb->id;
    ogs_fsm_init(&enb->sm, s1ap_state_initial, s1ap_state_final, &e);

    ogs_list_add(&self.enb_list, enb);
    mme_metrics_inst_global_inc(MME_METR_GLOB_GAUGE_ENB);

    ogs_info("[Added] Number of eNBs is now %d",
            ogs_list_count(&self.enb_list));

    return enb;
}

void mme_enb_mark_setup_complete(mme_enb_t *enb)
{
    ogs_assert(enb);

    if (enb->setup_complete)
        return;

    enb->setup_complete = true;
    self.num_of_setup_enb++;
}

int mme_enb_remove(mme_enb_t *enb)
{
    mme_event_t e;

    ogs_assert(enb);
    ogs_assert(enb->sctp.sock);

    if (enb->setup_complete)
        self.num_of_setup_enb--;
    ogs_list_remove(&self.enb_list, enb);

    memset(&e, 0, sizeof(e));
    e.enb_id = enb->id;
    ogs_fsm_fini(&enb->sm, &e);

    ogs_hash_set(self.enb_addr_hash,
            enb->sctp.addr, sizeof(ogs_sockaddr_t), NULL);

    /*
     * S1 Setup on a new SCTP association may have already replaced this ID
     * while shutdown of the old association was still pending. Removing
     * the old context must not erase the replacement's ID mapping. A false
     * result only skips unindexing; the old context is still torn down.
     */
    if (enb->enb_id_presence == true)
        ogs_hash_unset_if_owner(self.enb_id_hash,
                &enb->enb_id, sizeof(enb->enb_id), enb);

    /*
     * CHECK:
     *
     * S1-Reset Ack buffer is not cleared at this point.
     * ogs_sctp_flush_and_destroy will clear this buffer
     */

    ogs_sctp_flush_and_destroy(&enb->sctp);

    ogs_pool_id_free(&mme_enb_pool, enb);
    mme_metrics_inst_global_dec(MME_METR_GLOB_GAUGE_ENB);
    ogs_info("[Removed] Number of eNBs is now %d",
            ogs_list_count(&self.enb_list));

    return OGS_OK;
}

int mme_enb_remove_all(void)
{
    mme_enb_t *enb = NULL, *next_enb = NULL;

    ogs_list_for_each_safe(&self.enb_list, next_enb, enb)
        mme_enb_remove(enb);

    return OGS_OK;
}

mme_enb_t *mme_enb_find_by_addr(const ogs_sockaddr_t *addr)
{
    ogs_assert(addr);
    return (mme_enb_t *)ogs_hash_get(self.enb_addr_hash,
            addr, sizeof(ogs_sockaddr_t));

    return NULL;
}

mme_enb_t *mme_enb_find_by_enb_id(uint32_t enb_id)
{
    return (mme_enb_t *)ogs_hash_get(self.enb_id_hash, &enb_id, sizeof(enb_id));
}

int mme_enb_set_enb_id(mme_enb_t *enb, uint32_t enb_id)
{
    ogs_assert(enb);

    /*
     * Remove our previous ID before changing its key bytes, but leave it
     * alone if another association has already taken over that mapping.
     */
    if (enb->enb_id_presence == true)
        ogs_hash_unset_if_owner(self.enb_id_hash,
                &enb->enb_id, sizeof(enb->enb_id), enb);

    enb->enb_id = enb_id;

    /*
     * A reconnect can register the same eNB-ID before the old association's
     * shutdown event is handled: the last registration wins. The hash keeps
     * its own copy of the key, so freeing or reusing the old context does not
     * break lookups (including handover target lookup).
     */
    ogs_hash_set(self.enb_id_hash, &enb->enb_id, sizeof(enb->enb_id), enb);

    enb->enb_id_presence = true;

    return OGS_OK;
}

int mme_enb_sock_type(ogs_sock_t *sock)
{
    ogs_socknode_t *snode = NULL;

    ogs_assert(sock);

    ogs_list_for_each(&mme_self()->s1ap_list, snode)
        if (snode->sock == sock) return SOCK_SEQPACKET;

    ogs_list_for_each(&mme_self()->s1ap_list6, snode)
        if (snode->sock == sock) return SOCK_SEQPACKET;

    return SOCK_STREAM;
}

mme_enb_t *mme_enb_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&mme_enb_pool, id);
}

/** enb_ue_context handling function */
enb_ue_t *enb_ue_add(mme_enb_t *enb, uint32_t enb_ue_s1ap_id)
{
    enb_ue_t *enb_ue = NULL;

    ogs_assert(enb);

    if ((enb->max_num_of_ostreams - 1) < 1) {
        ogs_error("enb->max_num_of_ostreams too small (%d)",
                enb->max_num_of_ostreams);
        return NULL;
    }

    ogs_pool_id_calloc(&enb_ue_pool, &enb_ue);
    if (enb_ue == NULL) {
        ogs_error("Could not allocate enb_ue context from pool");
        return NULL;
    }

    enb_ue->t_s1_holding = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_s1_holding_timer_expire,
            OGS_UINT_TO_POINTER(enb_ue->id));
    if (!enb_ue->t_s1_holding) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&enb_ue_pool, enb_ue);
        return NULL;
    }

    enb_ue->index = ogs_pool_index(&enb_ue_pool, enb_ue);
    ogs_assert(enb_ue->index > 0 && enb_ue->index <= ogs_global_conf()->max.ue);

    enb_ue->enb_ue_s1ap_id = enb_ue_s1ap_id;
    enb_ue->mme_ue_s1ap_id = enb_ue->index;

    /*
     * SCTP output stream identification
     * Default ogs_global_conf()->parameter.sctp_streams : 30
     *   0 : Non UE signalling
     *   1-29 : UE specific association
     */
    enb_ue->enb_ostream_id =
        OGS_NEXT_ID(enb->ostream_id, 1, enb->max_num_of_ostreams-1);

    enb_ue->enb_id = enb->id;

    ogs_list_add(&enb->enb_ue_list, enb_ue);

    stats_add_enb_ue();

    return enb_ue;
}

void enb_ue_remove(enb_ue_t *enb_ue)
{
    mme_enb_t *enb = NULL;

    ogs_assert(enb_ue);

    enb = mme_enb_find_by_id(enb_ue->enb_id);

    if (enb) ogs_list_remove(&enb->enb_ue_list, enb_ue);

    ogs_assert(enb_ue->t_s1_holding);
    ogs_timer_delete(enb_ue->t_s1_holding);

    ogs_pool_id_free(&enb_ue_pool, enb_ue);

    stats_remove_enb_ue();
}

void enb_ue_switch_to_enb(enb_ue_t *enb_ue, mme_enb_t *new_enb)
{
    mme_enb_t *enb = NULL;
    ogs_assert(enb_ue);
    ogs_assert(new_enb);

    enb = mme_enb_find_by_id(enb_ue->enb_id);
    ogs_assert(enb);

    /* Remove from the old enb */
    ogs_list_remove(&enb->enb_ue_list, enb_ue);

    /* Add to the new enb */
    ogs_list_add(&new_enb->enb_ue_list, enb_ue);

    /* Switch to enb */
    enb_ue->enb_id = new_enb->id;

    /*
     * Re-bind the SCTP output stream to the target eNB if needed.
     *
     * enb_ue->enb_ostream_id was allocated in enb_ue_add() in the range
     * [1, max_num_of_ostreams-1] negotiated with the SOURCE eNB. eNBs
     * from different vendors can negotiate a different number of SCTP
     * streams; when the target eNB negotiated fewer streams, the
     * carried-over stream id is out of range on the new association and
     * ogs_sctp_senddata() fails with EINVAL(22), so e.g. the
     * PathSwitchRequestAcknowledge is lost silently and the eNB reports
     * ho-failure-in-target-EPC-eNB-or-target-system.
     *
     * The stream id is re-allocated from the target eNB's range only
     * when it is out of range, so a handover between eNBs that
     * negotiated the same stream count is not affected.
     */
    if (new_enb->max_num_of_ostreams < 2) {
        /*
         * The target eNB negotiated a single SCTP stream: there is no
         * UE-associated stream available (stream 0 is reserved for the
         * sole use of non-UE-associated signalling, 3GPP TS 36.412
         * clause 7, and enb_ue_add() rejects such an eNB as well).
         * Keep the current stream id unchanged; UE-associated
         * signalling toward this eNB will fail to be delivered, as
         * before this change.
         */
        ogs_error("Target eNB has no UE-associated SCTP stream "
                "[MAX:%d]; UE-associated signalling cannot be delivered",
                new_enb->max_num_of_ostreams);
        return;
    }

    if (enb_ue->enb_ostream_id >= new_enb->max_num_of_ostreams) {
        uint16_t old_ostream_id = enb_ue->enb_ostream_id;

        enb_ue->enb_ostream_id =
            OGS_NEXT_ID(new_enb->ostream_id, 1,
                    new_enb->max_num_of_ostreams-1);

        ogs_warn("SCTP output stream re-bound to the target eNB "
                "[OLD:%d NEW:%d MAX:%d] "
                "ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d]",
                old_ostream_id, enb_ue->enb_ostream_id,
                new_enb->max_num_of_ostreams,
                enb_ue->enb_ue_s1ap_id, enb_ue->mme_ue_s1ap_id);
    }
}

enb_ue_t *enb_ue_find_by_enb_ue_s1ap_id(
        const mme_enb_t *enb, uint32_t enb_ue_s1ap_id)
{
    enb_ue_t *enb_ue = NULL;

    ogs_list_for_each(&enb->enb_ue_list, enb_ue) {
        if (enb_ue_s1ap_id == enb_ue->enb_ue_s1ap_id)
            break;
    }

    return enb_ue;
}

enb_ue_t *enb_ue_find(uint32_t index)
{
    return ogs_pool_find(&enb_ue_pool, index);
}

enb_ue_t *enb_ue_find_by_mme_ue_s1ap_id(uint32_t mme_ue_s1ap_id)
{
    return enb_ue_find(mme_ue_s1ap_id);
}

enb_ue_t *enb_ue_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&enb_ue_pool, id);
}

/** sgw_ue_context handling function */
sgw_ue_t *sgw_ue_add(mme_sgw_t *sgw)
{
    sgw_ue_t *sgw_ue = NULL;

    ogs_assert(sgw);

    ogs_pool_id_calloc(&sgw_ue_pool, &sgw_ue);
    ogs_assert(sgw_ue);

    sgw_ue->t_s11_holding = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_s11_holding_timer_expire,
            OGS_UINT_TO_POINTER(sgw_ue->id));
    if (!sgw_ue->t_s11_holding) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&sgw_ue_pool, sgw_ue);
        return NULL;
    }

    sgw_ue->sgw = sgw;

    ogs_list_add(&sgw->sgw_ue_list, sgw_ue);

    return sgw_ue;
}

void sgw_ue_remove(sgw_ue_t *sgw_ue)
{
    mme_sgw_t *sgw = NULL;

    ogs_assert(sgw_ue);
    sgw = sgw_ue->sgw;
    ogs_assert(sgw);

    ogs_list_remove(&sgw->sgw_ue_list, sgw_ue);

    ogs_assert(sgw_ue->t_s11_holding);
    ogs_timer_delete(sgw_ue->t_s11_holding);

    ogs_pool_id_free(&sgw_ue_pool, sgw_ue);
}

void sgw_ue_switch_to_sgw(sgw_ue_t *sgw_ue, mme_sgw_t *new_sgw)
{
    ogs_assert(sgw_ue);
    ogs_assert(sgw_ue->sgw);
    ogs_assert(new_sgw);

    /* Remove from the old sgw */
    ogs_list_remove(&sgw_ue->sgw->sgw_ue_list, sgw_ue);

    /* Add to the new sgw */
    ogs_list_add(&new_sgw->sgw_ue_list, sgw_ue);

    /* Switch to sgw */
    sgw_ue->sgw = new_sgw;
}

sgw_ue_t *sgw_ue_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&sgw_ue_pool, id);
}

sgw_relocation_e sgw_ue_check_if_relocated(mme_ue_t *mme_ue)
{
    enb_ue_t *enb_ue = NULL;
    sgw_ue_t *old_source_ue = NULL, *source_ue = NULL, *target_ue = NULL;
    mme_sgw_t *current = NULL, *changed = NULL;

    ogs_assert(mme_ue);
    enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);
    ogs_assert(enb_ue);
    source_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
    ogs_assert(source_ue);

    current = source_ue->sgw;
    ogs_assert(current);

    changed = changed_sgw_node(current, enb_ue);
    if (!changed) return SGW_WITHOUT_RELOCATION;

    /* Check if Old Source UE */
    old_source_ue = sgw_ue_find_by_id(source_ue->source_ue_id);
    if (old_source_ue) {
        sgw_ue_source_deassociate_target(old_source_ue);
        sgw_ue_remove(old_source_ue);
    }

    target_ue = sgw_ue_find_by_id(source_ue->target_ue_id);
    if (target_ue) {
        ogs_error("SGW-UE source has already been associated with target");
        return SGW_HAS_ALREADY_BEEN_RELOCATED;
    }

    target_ue = sgw_ue_add(changed);
    ogs_assert(target_ue);

    sgw_ue_source_associate_target(source_ue, target_ue);

    return SGW_WITH_RELOCATION;
}

void mme_ue_new_guti(mme_ue_t *mme_ue)
{
    served_gummei_t *served_gummei = NULL;

    ogs_assert(mme_ue);
    ogs_assert(mme_self()->num_of_served_gummei > 0);

    served_gummei = &mme_self()->served_gummei[0];

    ogs_assert(served_gummei->num_of_plmn_id > 0);
    ogs_assert(served_gummei->num_of_mme_gid > 0);
    ogs_assert(served_gummei->num_of_mme_code > 0);

    if (MME_NEXT_GUTI_IS_AVAILABLE(mme_ue)) {
        ogs_warn("GUTI has already been allocated");
        return;
    }

    memset(&mme_ue->next.guti, 0, sizeof(ogs_nas_eps_guti_t));

    /* Use the first configured plmn_id and mme group id */
    ogs_nas_from_plmn_id(
            &mme_ue->next.guti.nas_plmn_id, &served_gummei->plmn_id[0]);
    mme_ue->next.guti.mme_gid = served_gummei->mme_gid[0];
    mme_ue->next.guti.mme_code = served_gummei->mme_code[0];

    mme_ue->next.m_tmsi = mme_m_tmsi_alloc();
    ogs_assert(mme_ue->next.m_tmsi);
    mme_ue->next.guti.m_tmsi = *(mme_ue->next.m_tmsi);
}

void mme_ue_publish_next_guti(mme_ue_t *mme_ue)
{
    ogs_assert(MME_NEXT_GUTI_IS_AVAILABLE(mme_ue));

    if (ogs_hash_get(self.guti_ue_hash,
            &mme_ue->next.guti, sizeof(mme_ue->next.guti)) == mme_ue)
        return;

    ogs_hash_set(self.guti_ue_hash,
            &mme_ue->next.guti, sizeof(mme_ue->next.guti), mme_ue);
    ogs_info("[%s] Pending GUTI[G:%d,C:%d,M_TMSI:0x%x]",
            mme_ue->imsi_bcd, mme_ue->next.guti.mme_gid,
            mme_ue->next.guti.mme_code, mme_ue->next.guti.m_tmsi);
}

void mme_ue_unpublish_next_guti(mme_ue_t *mme_ue)
{
    if (MME_NEXT_GUTI_IS_AVAILABLE(mme_ue))
        ogs_hash_unset_if_owner(self.guti_ue_hash,
                &mme_ue->next.guti, sizeof(mme_ue->next.guti), mme_ue);
}

void mme_ue_confirm_guti(mme_ue_t *mme_ue)
{
    ogs_assert(MME_NEXT_GUTI_IS_AVAILABLE(mme_ue));

    if (MME_CURRENT_GUTI_IS_AVAILABLE(mme_ue)) {
        /* MME has a VALID GUTI
         * As such, we need to remove previous GUTI in hash table */
        ogs_hash_unset_if_owner(self.guti_ue_hash,
                &mme_ue->current.guti, sizeof(ogs_nas_eps_guti_t), mme_ue);
        ogs_assert(mme_m_tmsi_free(mme_ue->current.m_tmsi) == OGS_OK);
    }

    /* Copying from Next to Current Guti */
    mme_ue->current.m_tmsi = mme_ue->next.m_tmsi;
    memcpy(&mme_ue->current.guti,
            &mme_ue->next.guti, sizeof(ogs_nas_eps_guti_t));

    /* Hashing Current GUTI */
    ogs_hash_set(self.guti_ue_hash,
            &mme_ue->current.guti, sizeof(ogs_nas_eps_guti_t), mme_ue);

    /* Clear Next GUTI */
    mme_ue->next.m_tmsi = NULL;

    ogs_debug("Confirm GUTI[G:%d,C:%d,M_TMSI:0x%x]",
              mme_ue->current.guti.mme_gid,
              mme_ue->current.guti.mme_code,
              mme_ue->current.guti.m_tmsi);
}

void mme_ue_set_p_tmsi(
        mme_ue_t *mme_ue,
        ogs_nas_mobile_identity_tmsi_t *nas_mobile_identity_tmsi)
{
    ogs_assert(mme_ue);
    ogs_assert(nas_mobile_identity_tmsi);

    /*
     * If the P-TMSI received from MSC/VLR is different from the current P-TMSI
     * known by the MME, store this new P-TMSI as 'Next P-TMSI'. This value will
     * be sent to the UE through the Attach Accept or TAU Accept message.
     *
     * When the UE sends an Attach Complete or TAU Complete message,
     * the MME updates the 'Current P-TMSI' with the value in 'Next P-TMSI',
     * thereby confirming and saving the new P-TMSI.
     */
    mme_ue->next.p_tmsi = be32toh(nas_mobile_identity_tmsi->tmsi);
    if (mme_ue->next.p_tmsi != INVALID_P_TMSI) {
        if (mme_ue->current.p_tmsi == mme_ue->next.p_tmsi)
            mme_ue->next.p_tmsi = INVALID_P_TMSI;
    }
}
void mme_ue_confirm_p_tmsi(mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);
    ogs_assert(mme_ue->next.p_tmsi);

    mme_ue->current.p_tmsi = mme_ue->next.p_tmsi;
    mme_ue->next.p_tmsi = INVALID_P_TMSI;
}

static bool compare_ue_info(mme_sgw_t *node, enb_ue_t *enb_ue)
{
    int i;

    ogs_assert(node);
    ogs_assert(enb_ue);

    for (i = 0; i < node->num_of_tac; i++)
        if (node->tac[i] == enb_ue->saved.tai.tac) return true;

    for (i = 0; i < node->num_of_e_cell_id; i++)
        if (node->e_cell_id[i] == enb_ue->saved.e_cgi.cell_id) return true;

    return false;
}

static mme_sgw_t *selected_sgw_node(mme_sgw_t *current, enb_ue_t *enb_ue)
{
    mme_sgw_t *next, *node;

    ogs_assert(current);
    ogs_assert(enb_ue);

    next = ogs_list_next(current);
    for (node = next; node; node = ogs_list_next(node)) {
        if (compare_ue_info(node, enb_ue) == true) return node;
    }

    for (node = ogs_list_first(&mme_self()->sgw_list);
            node != next; node = ogs_list_next(node)) {
        if (compare_ue_info(node, enb_ue) == true) return node;
    }

    return next ? next : ogs_list_first(&mme_self()->sgw_list);
}

static mme_sgw_t *changed_sgw_node(mme_sgw_t *current, enb_ue_t *enb_ue)
{
    mme_sgw_t *changed = NULL;

    ogs_assert(current);
    ogs_assert(enb_ue);

    changed = selected_sgw_node(current, enb_ue);
    if (changed && changed != current &&
        compare_ue_info(changed, enb_ue) == true) return changed;

    return NULL;
}

mme_ue_t *mme_ue_add(enb_ue_t *enb_ue)
{
    mme_enb_t *enb = NULL;
    mme_ue_t *mme_ue = NULL;
    sgw_ue_t *sgw_ue = NULL;

    char buf[OGS_ADDRSTRLEN];

    ogs_assert(enb_ue);

    enb = mme_enb_find_by_id(enb_ue->enb_id);
    if (!enb) {
        ogs_error("[%d] eNB has already been removed", enb_ue->enb_id);
        return NULL;
    }

    ogs_pool_id_calloc(&mme_ue_pool, &mme_ue);
    if (mme_ue == NULL) {
        ogs_error("Could not allocate mme_ue context from pool");
        return NULL;
    }

    /* Add All Timers */
    mme_ue->t3413.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3413_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t3413.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t3413.pkbuf = NULL;
    mme_ue->t3422.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3422_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t3422.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t3422.pkbuf = NULL;
    mme_ue->t3450.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3450_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t3450.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t3450.pkbuf = NULL;
    mme_ue->t3460.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3460_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t3460.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t3460.pkbuf = NULL;
    mme_ue->t3470.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3470_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t3470.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t3470.pkbuf = NULL;
    mme_ue->t_mobile_reachable.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_mobile_reachable_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t_mobile_reachable.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t_mobile_reachable.pkbuf = NULL;
    mme_ue->t_implicit_detach.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_implicit_detach_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (!mme_ue->t_implicit_detach.timer) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->t_implicit_detach.pkbuf = NULL;

    mme_ue->gn.t_gn_holding = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_gn_holding_timer_expire,
            OGS_UINT_TO_POINTER(mme_ue->id));
    if (! mme_ue->gn.t_gn_holding) {
        ogs_error("ogs_timer_add() failed");
        ogs_pool_id_free(&mme_ue_pool, mme_ue);
        return NULL;
    }
    mme_ue->gn.gtp_xact_id = OGS_INVALID_POOL_ID;

    ogs_list_init(&mme_ue->sess_list);

    /* Set MME-S11-TEID */
    ogs_pool_alloc(&mme_s11_teid_pool, &mme_ue->mme_s11_teid_node);
    ogs_assert(mme_ue->mme_s11_teid_node);
    mme_ue->mme_s11_teid = *(mme_ue->mme_s11_teid_node);
    ogs_hash_set(self.mme_s11_teid_hash,
            &mme_ue->mme_s11_teid, sizeof(mme_ue->mme_s11_teid), mme_ue);

    /* Set MME-Gn-TEID */
    ogs_pool_alloc(&mme_gn_teid_pool, &mme_ue->gn.mme_gn_teid_node);
    ogs_assert(mme_ue->gn.mme_gn_teid_node);
    mme_ue->gn.mme_gn_teid = *(mme_ue->gn.mme_gn_teid_node);
    ogs_hash_set(self.mme_gn_teid_hash,
            &mme_ue->gn.mme_gn_teid, sizeof(mme_ue->gn.mme_gn_teid), mme_ue);

    /*
     * When used for the first time, if last node is set,
     * the search is performed from the first SGW in a round-robin manner.
     */
    if (mme_self()->sgw == NULL)
        mme_self()->sgw = ogs_list_last(&mme_self()->sgw_list);

    /* setup GTP path with selected SGW */
    mme_self()->sgw = selected_sgw_node(mme_self()->sgw, enb_ue);
    ogs_assert(mme_self()->sgw);

    sgw_ue = sgw_ue_add(mme_self()->sgw);
    ogs_assert(sgw_ue);
    ogs_assert(sgw_ue->gnode);

    sgw_ue_associate_mme_ue(sgw_ue, mme_ue);

    ogs_debug("UE using SGW on IP[%s]", OGS_ADDR(sgw_ue->gnode->sa_list, buf));

    /* Clear VLR */
    mme_ue->csmap = NULL;
    mme_ue->vlr_ostream_id = 0;

    /* Initialization */
    mme_ue->nas_eps.mme.ksi = OGS_NAS_KSI_NO_KEY_IS_AVAILABLE;
    mme_ue->nas_eps.ue.ksi = OGS_NAS_KSI_NO_KEY_IS_AVAILABLE;

    mme_ue_fsm_init(mme_ue);

    ogs_list_add(&self.mme_ue_list, mme_ue);

    ogs_info("[EBI-TRACK] UE-CREATED ue_id[%d] bitmap[0x%04x]",
            mme_ue->id, mme_ue->ebi_bitmap);
    ogs_info("[Added] Number of MME-UEs is now %d",
            ogs_pool_size(&mme_ue_pool) - ogs_pool_avail(&mme_ue_pool));

    return mme_ue;
}

void mme_ue_remove(mme_ue_t *mme_ue)
{
    sgw_ue_t *sgw_ue = NULL;
    ogs_assert(mme_ue);

    ogs_list_remove(&self.mme_ue_list, mme_ue);

    mme_ue_fsm_fini(mme_ue);

    ogs_hash_set(self.mme_s11_teid_hash,
            &mme_ue->mme_s11_teid, sizeof(mme_ue->mme_s11_teid), NULL);
    ogs_hash_set(self.mme_gn_teid_hash,
            &mme_ue->gn.mme_gn_teid, sizeof(mme_ue->gn.mme_gn_teid), NULL);

    sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
    if (sgw_ue) sgw_ue_remove(sgw_ue);

    if (mme_ue->imsi_len != 0)
        ogs_hash_unset_if_owner(mme_self()->imsi_ue_hash,
                mme_ue->imsi, mme_ue->imsi_len, mme_ue);

    if (MME_CURRENT_GUTI_IS_AVAILABLE(mme_ue)) {
        ogs_hash_unset_if_owner(self.guti_ue_hash,
                &mme_ue->current.guti, sizeof(ogs_nas_eps_guti_t), mme_ue);
        ogs_assert(mme_m_tmsi_free(mme_ue->current.m_tmsi) == OGS_OK);
    }

    if (MME_NEXT_GUTI_IS_AVAILABLE(mme_ue)) {
        mme_ue_unpublish_next_guti(mme_ue);
        ogs_assert(mme_m_tmsi_free(mme_ue->next.m_tmsi) == OGS_OK);
    }

    /* Clear the saved PDN Connectivity Request */
    OGS_NAS_CLEAR_DATA(&mme_ue->pdn_connectivity_request);

    /* Clear Service Indicator */
    CLEAR_SERVICE_INDICATOR(mme_ue);

    /* Free UeRadioCapability */
    OGS_ASN_CLEAR_DATA(&mme_ue->ueRadioCapability);

    /* Clear Transparent Container */
    OGS_ASN_CLEAR_DATA(&mme_ue->container);

    /* Clear learned HSS identity */
    mme_ue_clear_hss_identity(mme_ue);

    /* Delete All Timers */
    CLEAR_MME_UE_ALL_TIMERS(mme_ue);
    ogs_timer_delete(mme_ue->t3413.timer);
    ogs_timer_delete(mme_ue->t3422.timer);
    ogs_timer_delete(mme_ue->t3450.timer);
    ogs_timer_delete(mme_ue->t3460.timer);
    ogs_timer_delete(mme_ue->t3470.timer);
    ogs_timer_delete(mme_ue->t_mobile_reachable.timer);
    ogs_timer_delete(mme_ue->t_implicit_detach.timer);
    ogs_timer_delete(mme_ue->gn.t_gn_holding);

    mme_ue->enb_ue_id = OGS_INVALID_POOL_ID;

    mme_sess_remove_all(mme_ue);
    mme_session_remove_all(mme_ue);

    ogs_info("[EBI-TRACK] UE-REMOVED ue_id[%d] IMSI[%s] bitmap[0x%04x]",
            mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);

    ogs_pool_free(&mme_s11_teid_pool, mme_ue->mme_s11_teid_node);
    ogs_pool_free(&mme_gn_teid_pool, mme_ue->gn.mme_gn_teid_node);
    ogs_pool_id_free(&mme_ue_pool, mme_ue);
    ogs_info("[Removed] Number of MME-UEs is now %d",
            ogs_pool_size(&mme_ue_pool) - ogs_pool_avail(&mme_ue_pool));
}

void mme_ue_remove_all(void)
{
    mme_ue_t *mme_ue = NULL, *next = NULL;;

    ogs_list_for_each_safe(&self.mme_ue_list, next, mme_ue) {
        enb_ue_t *enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);

        if (enb_ue) enb_ue_remove(enb_ue);

        mme_ue_remove(mme_ue);
    }
}

mme_ue_t *mme_ue_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&mme_ue_pool, id);
}

void mme_ue_fsm_init(mme_ue_t *mme_ue)
{
    mme_event_t e;

    ogs_assert(mme_ue);

    memset(&e, 0, sizeof(e));
    e.mme_ue_id = mme_ue->id;
    ogs_fsm_init(&mme_ue->sm, emm_state_initial, emm_state_final, &e);
}

void mme_ue_fsm_fini(mme_ue_t *mme_ue)
{
    mme_event_t e;

    ogs_assert(mme_ue);

    memset(&e, 0, sizeof(e));
    e.mme_ue_id = mme_ue->id;
    ogs_fsm_fini(&mme_ue->sm, &e);
}

mme_ue_t *mme_ue_find_by_imsi_bcd(const char *imsi_bcd)
{
    uint8_t imsi[OGS_MAX_IMSI_LEN];
    int imsi_len = 0;

    ogs_assert(imsi_bcd);

    ogs_bcd_to_buffer(imsi_bcd, imsi, &imsi_len);

    return mme_ue_find_by_imsi(imsi, imsi_len);
}

mme_ue_t *mme_ue_find_by_imsi(const uint8_t *imsi, int imsi_len)
{
    ogs_assert(imsi && imsi_len);

    return (mme_ue_t *)ogs_hash_get(self.imsi_ue_hash, imsi, imsi_len);
}

static mme_ue_t *find_ue_by_guti(
        const ogs_nas_eps_guti_t *guti, bool allow_pending, mme_ue_match_e *match)
{
    mme_ue_t *mme_ue = NULL;

    ogs_assert(guti);

    mme_ue = ogs_hash_get(self.guti_ue_hash, guti, sizeof(*guti));
    if (!mme_ue)
        return NULL;

    if (MME_CURRENT_GUTI_IS_AVAILABLE(mme_ue) &&
            memcmp(guti, &mme_ue->current.guti, sizeof(*guti)) == 0) {
        if (match)
            *match = MME_UE_MATCH_GUTI;
        return mme_ue;
    }

    /* Only a NAS Attach Request may look up a pending GUTI. */
    if (!allow_pending)
        return NULL;

    if (match)
        *match = MME_UE_MATCH_PENDING_GUTI;
    return mme_ue;
}

mme_ue_t *mme_ue_find_by_guti(const ogs_nas_eps_guti_t *guti)
{
    return find_ue_by_guti(guti, false, NULL);
}

mme_ue_t *mme_ue_find_by_s11_local_teid(uint32_t teid)
{
    return ogs_hash_get(self.mme_s11_teid_hash, &teid, sizeof(teid));
}

mme_ue_t *mme_ue_find_by_gn_local_teid(uint32_t teid)
{
    return ogs_hash_get(self.mme_gn_teid_hash, &teid, sizeof(teid));
}

mme_ue_t *mme_ue_find_by_message(
        const ogs_nas_eps_message_t *message, mme_ue_match_e *match)
{
    mme_ue_t *mme_ue = NULL;
    const ogs_nas_eps_attach_request_t *attach_request = NULL;
    const ogs_nas_eps_detach_request_from_ue_t *detach_request = NULL;
    const ogs_nas_eps_tracking_area_update_request_t *tau_request = NULL;
    const ogs_nas_eps_extended_service_request_t *extended_service_request = NULL;
    const ogs_nas_eps_mobile_identity_t *eps_mobile_identity = NULL;
    const ogs_nas_mobile_identity_t *mobile_identity = NULL;

    char imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];
    const ogs_nas_eps_mobile_identity_guti_t *eps_mobile_identity_guti = NULL;
    const ogs_nas_mobile_identity_tmsi_t *mobile_identity_tmsi = NULL;
    const served_gummei_t *served_gummei = NULL;
    ogs_nas_eps_guti_t ogs_nas_guti;

    if (match)
        *match = MME_UE_MATCH_NONE;

    switch (message->emm.h.message_type) {
    case OGS_NAS_EPS_ATTACH_REQUEST:
        attach_request = &message->emm.attach_request;
        eps_mobile_identity = &attach_request->eps_mobile_identity;

        switch(eps_mobile_identity->imsi.type) {
        case OGS_NAS_EPS_MOBILE_IDENTITY_IMSI:
            if (sizeof(ogs_nas_mobile_identity_imsi_t) !=
                    eps_mobile_identity->length) {
                ogs_error("mobile_identity length (%d != %d)",
                        (int)sizeof(ogs_nas_mobile_identity_imsi_t),
                        eps_mobile_identity->length);
                return NULL;
            }
            ogs_nas_eps_imsi_to_bcd(
                &eps_mobile_identity->imsi, eps_mobile_identity->length,
                imsi_bcd);

            mme_ue = mme_ue_find_by_imsi_bcd(imsi_bcd);
            if (mme_ue) {
                if (match)
                    *match = MME_UE_MATCH_IMSI;
                ogs_info("[%s] known UE by IMSI", imsi_bcd);
            } else {
                ogs_info("[%s] Unknown UE by IMSI", imsi_bcd);
            }
            break;
        case OGS_NAS_EPS_MOBILE_IDENTITY_GUTI:
            eps_mobile_identity_guti = &eps_mobile_identity->guti;

            ogs_nas_guti.nas_plmn_id = eps_mobile_identity_guti->nas_plmn_id;
            ogs_nas_guti.mme_gid = eps_mobile_identity_guti->mme_gid;
            ogs_nas_guti.mme_code = eps_mobile_identity_guti->mme_code;
            ogs_nas_guti.m_tmsi = eps_mobile_identity_guti->m_tmsi;

            mme_ue = find_ue_by_guti(&ogs_nas_guti, true, match);
            if (mme_ue) {
                ogs_info("[%s] Known UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        mme_ue->imsi_bcd,
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            } else {
                ogs_info("Unknown UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            }
            break;
        default:
            ogs_error("Unknown EPS Mobile Identity Type [%d]",
                    eps_mobile_identity->imsi.type);
        }
        break;
    case OGS_NAS_EPS_TRACKING_AREA_UPDATE_REQUEST:
        tau_request = &message->emm.tracking_area_update_request;
        eps_mobile_identity = &tau_request->old_guti;

        switch(eps_mobile_identity->imsi.type) {
        case OGS_NAS_EPS_MOBILE_IDENTITY_GUTI:
            eps_mobile_identity_guti = &eps_mobile_identity->guti;

            ogs_nas_guti.nas_plmn_id = eps_mobile_identity_guti->nas_plmn_id;
            ogs_nas_guti.mme_gid = eps_mobile_identity_guti->mme_gid;
            ogs_nas_guti.mme_code = eps_mobile_identity_guti->mme_code;
            ogs_nas_guti.m_tmsi = eps_mobile_identity_guti->m_tmsi;

            mme_ue = find_ue_by_guti(&ogs_nas_guti, false, match);
            if (mme_ue) {
                ogs_info("[%s] Known UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        mme_ue->imsi_bcd,
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            } else {
                ogs_info("Unknown UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            }
            break;
        default:
            ogs_error("Unknown EPS Mobile Identity Type [%d]",
                    eps_mobile_identity->imsi.type);
        }
        break;
    case OGS_NAS_EPS_DETACH_REQUEST:
        detach_request = &message->emm.detach_request_from_ue;
        eps_mobile_identity = &detach_request->eps_mobile_identity;

        switch(eps_mobile_identity->imsi.type) {
        case OGS_NAS_EPS_MOBILE_IDENTITY_GUTI:
            eps_mobile_identity_guti = &eps_mobile_identity->guti;

            ogs_nas_guti.nas_plmn_id = eps_mobile_identity_guti->nas_plmn_id;
            ogs_nas_guti.mme_gid = eps_mobile_identity_guti->mme_gid;
            ogs_nas_guti.mme_code = eps_mobile_identity_guti->mme_code;
            ogs_nas_guti.m_tmsi = eps_mobile_identity_guti->m_tmsi;

            mme_ue = find_ue_by_guti(&ogs_nas_guti, false, match);
            if (mme_ue) {
                ogs_info("[%s] Known UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        mme_ue->imsi_bcd,
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            } else {
                ogs_info("Unknown UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            }
            break;
        default:
            ogs_error("Unknown EPS Mobile Identity Type [%d]",
                    eps_mobile_identity->imsi.type);
        }
        break;
    case OGS_NAS_EPS_EXTENDED_SERVICE_REQUEST:
        extended_service_request = &message->emm.extended_service_request;
        mobile_identity = &extended_service_request->m_tmsi;

        switch(mobile_identity->tmsi.type) {
        case OGS_NAS_MOBILE_IDENTITY_TMSI:
            mobile_identity_tmsi = &mobile_identity->tmsi;
            served_gummei = &mme_self()->served_gummei[0];

            /* Use the first configured plmn_id and mme group id */
            ogs_nas_from_plmn_id(
                    &ogs_nas_guti.nas_plmn_id, &served_gummei->plmn_id[0]);
            ogs_nas_guti.mme_gid = served_gummei->mme_gid[0];
            ogs_nas_guti.mme_code = served_gummei->mme_code[0];
            ogs_nas_guti.m_tmsi = mobile_identity_tmsi->tmsi;

            mme_ue = find_ue_by_guti(&ogs_nas_guti, false, match);
            if (mme_ue) {
                ogs_info("[%s] Known UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        mme_ue->imsi_bcd,
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            } else {
                ogs_info("Unknown UE by GUTI[G:%d,C:%d,M_TMSI:0x%x]",
                        ogs_nas_guti.mme_gid,
                        ogs_nas_guti.mme_code,
                        ogs_nas_guti.m_tmsi);
            }
            break;
        default:
            ogs_error("Unknown Mobile Identity Type [%d]",
                    mobile_identity->tmsi.type);
        }
        break;
    default:
        break;
    }

    return mme_ue;
}

static const char *mme_ue_imsi_source_name(mme_ue_imsi_source_e source)
{
    switch (source) {
    case MME_UE_IMSI_FROM_ATTACH_REQUEST:
        return "ATTACH_REQUEST";
    case MME_UE_IMSI_FROM_IDENTITY_RESPONSE:
        return "IDENTITY_RESPONSE";
    case MME_UE_IMSI_FROM_SGSN_CONTEXT_RESPONSE:
        return "SGSN_CONTEXT_RESPONSE";
    case MME_UE_IMSI_FROM_AUTHENTICATION_RESPONSE:
        return "AUTHENTICATION_RESPONSE";
    }
    return "UNKNOWN";
}

static const char *mme_ue_emm_state_name(mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);

    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_de_registered))
        return "DE_REGISTERED";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_authentication))
        return "AUTHENTICATION";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_security_mode))
        return "SECURITY_MODE";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_initial_context_setup))
        return "INITIAL_CONTEXT_SETUP";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_registered))
        return "REGISTERED";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_ue_context_will_remove))
        return "UE_CONTEXT_WILL_REMOVE";
    if (OGS_FSM_CHECK(&mme_ue->sm, emm_state_exception))
        return "EXCEPTION";

    return "OTHER";
}

int mme_ue_set_imsi(mme_ue_t *mme_ue, char *imsi_bcd,
        mme_ue_imsi_source_e source)
{
    mme_ue_t *old_mme_ue = NULL;
    mme_sess_t *old_sess = NULL;
    mme_bearer_t *old_bearer = NULL;
    sgw_ue_t *sgw_ue = NULL, *old_sgw_ue = NULL;
    uint16_t target_bitmap_before = 0;
    bool target_had_imsi = false;
    char target_imsi_bcd[OGS_MAX_IMSI_BCD_LEN+1];
    int i;
    ogs_assert(mme_ue && imsi_bcd);

    /*
     * Remember who this context was before the overwrite below - by the
     * time the migration logs, mme_ue->imsi_bcd is already the new IMSI.
     */
    target_had_imsi = MME_UE_HAVE_IMSI(mme_ue) ? true : false;
    ogs_cpystrn(target_imsi_bcd, mme_ue->imsi_bcd, OGS_MAX_IMSI_BCD_LEN+1);

    /*
     * Issues: #4357
     *
     * Remove the old IMSI hash entry BEFORE overwriting mme_ue->imsi.
     *
     * Previously, the hash removal at the end of this function used
     * mme_ue->imsi AFTER it had already been overwritten with the new IMSI,
     * so the OLD IMSI entry was never actually removed from the hash table.
     *
     * This caused a dangling pointer: the old IMSI key still pointed to
     * this mme_ue_t, and after mme_ue_remove() freed the object (with
     * mme_ue_fsm_fini()), a subsequent lookup by the old IMSI would return
     * a context with an invalid FSM state, leading to ogs_assert_if_reached()
     * in mme_state_operational().
     */
    if (mme_ue->imsi_len != 0)
        ogs_hash_unset_if_owner(mme_self()->imsi_ue_hash,
                mme_ue->imsi, mme_ue->imsi_len, mme_ue);

    ogs_cpystrn(mme_ue->imsi_bcd, imsi_bcd, OGS_MAX_IMSI_BCD_LEN+1);
    ogs_bcd_to_buffer(mme_ue->imsi_bcd, mme_ue->imsi, &mme_ue->imsi_len);

    /* Check if OLD mme_ue_t is existed */
    old_mme_ue = mme_ue_find_by_imsi(mme_ue->imsi, mme_ue->imsi_len);
    if (old_mme_ue && (source == MME_UE_IMSI_FROM_ATTACH_REQUEST ||
                source == MME_UE_IMSI_FROM_IDENTITY_RESPONSE)) {
        /*
         * The IMSI is not authenticated yet: the context that has it keeps
         * it, and its sessions, until this one is. The security context of
         * this one was not set up for that IMSI, so the request is
         * authenticated, and the Authentication Response calls this
         * function again (TS 24.301 5.5.1.2.7 f)).
         */
        CLEAR_SECURITY_CONTEXT(mme_ue);
        old_mme_ue = NULL;
    }
    if (old_mme_ue) {
        /* Check if OLD mme_ue_t is different with NEW mme_ue_t */
        if (ogs_pool_index(&mme_ue_pool, mme_ue) !=
            ogs_pool_index(&mme_ue_pool, old_mme_ue)) {
            ogs_warn("[%s] OLD UE Context Release", mme_ue->imsi_bcd);

            /*
             * Who reached the OLD UE context migration?
             *
             *   AUTHENTICATION_RESPONSE  identity of an ATTACH_REQUEST or
             *                            IDENTITY_RESPONSE, authenticated
             *   SGSN_CONTEXT_RESPONSE    identity arrives mid-procedure
             *
             * The migration hands session, bearer, EBI and SGW-S11-TEID
             * ownership from one context to another. Replacing it means
             * keeping the context that owns the identity and moving the
             * S1 association instead, so first we need to know which
             * callers actually get here, and in what state.
             */
            ogs_warn("[MIGRATION-TRACK] source[%s] "
                    "target_ue_id[%d] target_imsi[%s] target_state[%s] "
                    "target_sessions[%d] target_bitmap[0x%04x]",
                    mme_ue_imsi_source_name(source),
                    mme_ue->id,
                    target_had_imsi ? target_imsi_bcd : "Unknown",
                    mme_ue_emm_state_name(mme_ue),
                    ogs_list_count(&mme_ue->sess_list),
                    mme_ue->ebi_bitmap);
            ogs_warn("[MIGRATION-TRACK]     "
                    "old_ue_id[%d] old_imsi[%s] old_state[%s] "
                    "old_sessions[%d] old_bitmap[0x%04x] "
                    "old_ecm_connected[%d]",
                    old_mme_ue->id,
                    old_mme_ue->imsi_bcd,
                    mme_ue_emm_state_name(old_mme_ue),
                    ogs_list_count(&old_mme_ue->sess_list),
                    old_mme_ue->ebi_bitmap,
                    ECM_CONNECTED(old_mme_ue) ? 1 : 0);
            if (ECM_CONNECTED(old_mme_ue)) {
                /*
                 * Keep the old S1 context until the new attach/TAU procedure
                 * is authenticated. CLEAR_S1_CONTEXT(mme_ue) will then send
                 * UEContextReleaseCommand to the old E-UTRAN context.
                 *
                 * The hold is recorded in mme_ue rather than old_mme_ue,
                 * which is removed below once its sessions have been moved
                 * across.
                 */
                ogs_warn("[%s] Holding old S1 context", mme_ue->imsi_bcd);
                HOLDING_S1_CONTEXT_FOR(mme_ue, old_mme_ue);

                /*
                 * Unlike the ordinary callers, nothing associates a new S1
                 * context with old_mme_ue after this, so clear it here
                 * rather than in the macro. ECM_IDLE(old_mme_ue) has to
                 * see the context as released.
                 */
                old_mme_ue->enb_ue_id = OGS_INVALID_POOL_ID;
            }

    /*
     * We should delete the MME-Session Context in the MME-UE Context.
     * Otherwise, all unnecessary SESSIONs remain in SMF/UPF.
     *
     * In order to do this, MME-Session Context should be moved
     * from OLD MME-UE Context to NEW MME-UE Context.
     *
     * If needed, The Session deletion process in NEW-MME UE context will work.
     *
     * Note that we should not send Session-Release to the SGW-C at this point.
     * Another GTPv2-C Transaction can cause fatal errors.
     */
            /* Phase-1 : Change MME-UE Context in Session Context */
            target_bitmap_before = mme_ue->ebi_bitmap;
            ogs_info("[EBI-TRACK] UE-MIGRATION begin: "
                    "old_ue_id[%d] new_ue_id[%d] "
                    "old_bitmap[0x%04x] new_bitmap[0x%04x] IMSI[%s]",
                    old_mme_ue->id, mme_ue->id,
                    old_mme_ue->ebi_bitmap, mme_ue->ebi_bitmap,
                    mme_ue->imsi_bcd);
            ogs_list_for_each(&old_mme_ue->sess_list, old_sess) {
                ogs_list_for_each(&old_sess->bearer_list, old_bearer) {
                    old_bearer->mme_ue_id = mme_ue->id;

                    if (mme_ebi_reserve(mme_ue, old_bearer->ebi) == OGS_OK)
                        ogs_info("Bearer reserved (EBI=%d IMSI=%s)",
                                old_bearer->ebi, mme_ue->imsi_bcd);
                    else {
                        /*
                         * Interpreting the collision:
                         *   - EBI bit set in target_bitmap_before:
                         *     the target UE carried a stale reservation
                         *     from before this migration.
                         *   - EBI bit set only in target_bitmap_now:
                         *     the source held duplicate bearer contexts
                         *     with the same EBI (cross-check with the
                         *     source dump's duplicate field).
                         *
                         * The target UE is NOT dumped here: its
                         * sess_list is still empty before Phase-2, so a
                         * SUMMARY would misreport the legitimately
                         * migrated reservations as bitmap_only.
                         */
                        ogs_error("[EBI-TRACK] UE-MIGRATION reserve failed "
                                "EBI[%d] target_bitmap_before[0x%04x] "
                                "target_bitmap_now[0x%04x] IMSI[%s]",
                                old_bearer->ebi,
                                target_bitmap_before,
                                mme_ue->ebi_bitmap,
                                mme_ue->imsi_bcd);
                        mme_ebi_track_dump(old_mme_ue,
                                "UE-MIGRATION-SOURCE-RESERVE-FAIL");
                    }
                }
                old_sess->mme_ue_id = mme_ue->id;
            }
            ogs_info("[EBI-TRACK] UE-MIGRATION end: new_bitmap[0x%04x]",
                    mme_ue->ebi_bitmap);

            /* Phase-2 : Move Session Context from OLD to NEW MME-UE Context */
            ogs_assert(ogs_list_empty(&mme_ue->sess_list));

            /*
             * Preserve subscription data when migrating retained PDNs, even
             * when the target already has a subscription but no PDNs.
             *
             * Keeping PDNs through GUTI re-attach authentication (#4577) also
             * requires their APN data to survive old-UE removal. Commit
             * d86e013f fixed this by transferring the subscription list and
             * rebinding sess->session, which pointed into the old UE's array.
             *
             * mme_sess_set_session() now gives each PDN its own configuration
             * and APN name. These allocations stay with the same PDN objects
             * during migration, so pointer rebinding is no longer needed.
             *
             * The subscription list and default APN identifier must still
             * move to the new UE. Free the target's previous subscription
             * first, then clear the old count after the shallow copy so
             * old-UE removal cannot free the transferred APN names.
             */
            ogs_assert(old_mme_ue->num_of_session <= OGS_MAX_NUM_OF_SESS);
            mme_session_remove_all(mme_ue);
            mme_ue->num_of_session = old_mme_ue->num_of_session;
            mme_ue->context_identifier = old_mme_ue->context_identifier;
            for (i = 0; i < mme_ue->num_of_session; i++) {
                mme_ue->session[i] = old_mme_ue->session[i];
            }
            old_mme_ue->num_of_session = 0;

            memcpy(&mme_ue->sess_list,
                    &old_mme_ue->sess_list, sizeof(mme_ue->sess_list));

            /* Phase-3 : Clear Session Context in OLD MME-UE Context */
            memset(&old_mme_ue->sess_list, 0, sizeof(old_mme_ue->sess_list));

            /* Phase-4 : Move sgw_ue->sgw_s11_teid */
            sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
            ogs_assert(sgw_ue);
            old_sgw_ue = sgw_ue_find_by_id(old_mme_ue->sgw_ue_id);
            ogs_assert(old_sgw_ue);
            sgw_ue->sgw_s11_teid = old_sgw_ue->sgw_s11_teid;

            mme_ue_remove(old_mme_ue);
        }
    }

    /* Register new IMSI in hash, unless another context keeps it.
     * Old IMSI hash entry was already removed at the top of this function. */
    old_mme_ue = mme_ue_find_by_imsi(mme_ue->imsi, mme_ue->imsi_len);
    if (!old_mme_ue || old_mme_ue == mme_ue)
        ogs_hash_set(self.imsi_ue_hash,
                mme_ue->imsi, mme_ue->imsi_len, mme_ue);

    mme_ue->hssmap = mme_hssmap_find_by_imsi_bcd(mme_ue->imsi_bcd);
    if (mme_ue->hssmap) {
        char plmn_id_str[OGS_PLMNIDSTRLEN];
        const char *realm = mme_ue->hssmap->realm ? mme_ue->hssmap->realm : "NULL";
        const char *host = mme_ue->hssmap->host ? mme_ue->hssmap->host : "NULL";

        ogs_plmn_id_to_string(&mme_ue->hssmap->plmn_id, plmn_id_str);
        ogs_debug("[%s]: HSS Map HPLMN[%s] Realm[%s] Host[%s]",
                   mme_ue->imsi_bcd, plmn_id_str, realm, host);

    }

    return OGS_OK;
}

bool mme_ue_have_indirect_tunnel(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;

    ogs_assert(mme_ue);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        ogs_list_for_each(&sess->bearer_list, bearer) {
            if (MME_HAVE_ENB_DL_INDIRECT_TUNNEL(bearer) ||
                MME_HAVE_ENB_UL_INDIRECT_TUNNEL(bearer) ||
                MME_HAVE_SGW_DL_INDIRECT_TUNNEL(bearer) ||
                MME_HAVE_SGW_UL_INDIRECT_TUNNEL(bearer)) {
                return true;
            }
        }
    }

    return false;
}

void mme_ue_clear_indirect_tunnel(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;

    ogs_assert(mme_ue);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        ogs_list_for_each(&sess->bearer_list, bearer) {
            CLEAR_INDIRECT_TUNNEL(bearer);
        }
    }
}

bool mme_ue_have_active_eps_bearers(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL;

    ogs_assert(mme_ue);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        if (mme_sess_have_active_eps_bearers(sess) == true)
            return true;
    }

    return false;
}

bool mme_sess_have_active_eps_bearers(mme_sess_t *sess)
{
    mme_bearer_t *bearer = NULL;
    ogs_assert(sess);

    ogs_list_for_each(&sess->bearer_list, bearer) {
        if (OGS_FSM_CHECK(&bearer->sm, esm_state_active))
            return true;
    }

    return false;
}

bool mme_ue_have_session_release_pending(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL;

    ogs_assert(mme_ue);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        if (mme_sess_have_session_release_pending(sess) == true)
            return true;
    }

    return false;
}

bool mme_sess_have_session_release_pending(mme_sess_t *sess)
{
    mme_bearer_t *bearer = NULL;
    ogs_assert(sess);

    ogs_list_for_each(&sess->bearer_list, bearer) {
        if (OGS_FSM_CHECK(&bearer->sm, esm_state_pdn_will_disconnect))
            return true;
    }

    return false;
}

int mme_ue_xact_count(mme_ue_t *mme_ue, uint8_t org)
{
    sgw_ue_t *sgw_ue = NULL;
    ogs_gtp_node_t *gnode = NULL;

    ogs_assert(org == OGS_GTP_LOCAL_ORIGINATOR ||
                org == OGS_GTP_REMOTE_ORIGINATOR);

    sgw_ue = sgw_ue_find_by_id(mme_ue->sgw_ue_id);
    if (!sgw_ue) return 0;

    gnode = sgw_ue->gnode;
    if (!gnode) return 0;

    return org == OGS_GTP_LOCAL_ORIGINATOR ?
            ogs_list_count(&gnode->local_list) :
                ogs_list_count(&gnode->remote_list);
}

void enb_ue_associate_mme_ue(enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    mme_enb_t *enb_obj = NULL;

    ogs_assert(mme_ue);
    ogs_assert(enb_ue);

    mme_ue->enb_ue_id = enb_ue->id;
    enb_ue->mme_ue_id = mme_ue->id;

    /* Capture the eNB-ID so /ue-info can still report the last-attached
     * cell after the enb_ue_t is freed at UE Context Release.  Skip
     * silently if the eNB hasn't completed S1 Setup with an enb_id IE;
     * a later association on a properly-set-up eNB will overwrite. */
    enb_obj = mme_enb_find_by_id(enb_ue->enb_id);
    if (enb_obj && enb_obj->enb_id_presence) {
        mme_ue->last_enb_id = enb_obj->enb_id;
        mme_ue->last_enb_id_presence = true;
    }
}

void enb_ue_deassociate_mme_ue(enb_ue_t *enb_ue, mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);
    ogs_assert(enb_ue);

    if (mme_ue->enb_ue_id == enb_ue->id)
        mme_ue->enb_ue_id = OGS_INVALID_POOL_ID;
    else
        ogs_error("Cannot deassociate mme_ue->enb_ue_id[%d] != enb_ue->id[%d]",
                mme_ue->enb_ue_id, enb_ue->id);
}

void enb_ue_source_associate_target(enb_ue_t *source_ue, enb_ue_t *target_ue)
{
    ogs_assert(source_ue);
    ogs_assert(target_ue);

    target_ue->mme_ue_id = source_ue->mme_ue_id;
    target_ue->source_ue_id = source_ue->id;
    source_ue->target_ue_id = target_ue->id;
}

void enb_ue_source_deassociate_target(enb_ue_t *enb_ue)
{
    enb_ue_t *source_ue = NULL;
    enb_ue_t *target_ue = NULL;
    ogs_assert(enb_ue);

    if (enb_ue->target_ue_id >= OGS_MIN_POOL_ID &&
        enb_ue->target_ue_id <= OGS_MAX_POOL_ID) {
        source_ue = enb_ue;
        target_ue = enb_ue_find_by_id(enb_ue->target_ue_id);

        ogs_assert(source_ue->target_ue_id >= OGS_MIN_POOL_ID &&
                source_ue->target_ue_id <= OGS_MAX_POOL_ID);
        source_ue->target_ue_id = OGS_INVALID_POOL_ID;

        if (target_ue) {
            ogs_assert(target_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                    target_ue->source_ue_id <= OGS_MAX_POOL_ID);
            target_ue->source_ue_id = OGS_INVALID_POOL_ID;
        } else
            ogs_error("Target-UE-ID [%d] has already been removed "
                    "(ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d])",
                    source_ue->target_ue_id,
                    source_ue->enb_ue_s1ap_id, source_ue->mme_ue_s1ap_id);


    } else if (enb_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                enb_ue->source_ue_id <= OGS_MAX_POOL_ID) {
        target_ue = enb_ue;
        source_ue = enb_ue_find_by_id(enb_ue->source_ue_id);

        if (source_ue) {
            ogs_assert(source_ue->target_ue_id >= OGS_MIN_POOL_ID &&
                    source_ue->target_ue_id <= OGS_MAX_POOL_ID);
            source_ue->target_ue_id = OGS_INVALID_POOL_ID;
        } else
            ogs_error("Source-UE-ID [%d] has already been removed "
                    "(ENB_UE_S1AP_ID[%d] MME_UE_S1AP_ID[%d])",
                    target_ue->source_ue_id,
                    target_ue->enb_ue_s1ap_id, target_ue->mme_ue_s1ap_id);

        ogs_assert(target_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                target_ue->source_ue_id <= OGS_MAX_POOL_ID);
        target_ue->source_ue_id = OGS_INVALID_POOL_ID;
    }
}

void sgw_ue_associate_mme_ue(sgw_ue_t *sgw_ue, mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);
    ogs_assert(sgw_ue);

    mme_ue->sgw_ue_id = sgw_ue->id;
    sgw_ue->mme_ue_id = mme_ue->id;
}

void sgw_ue_deassociate_mme_ue(sgw_ue_t *sgw_ue, mme_ue_t *mme_ue)
{
    ogs_assert(mme_ue);
    ogs_assert(sgw_ue);

    if (mme_ue->sgw_ue_id == sgw_ue->id)
        mme_ue->sgw_ue_id = OGS_INVALID_POOL_ID;
    else
        ogs_error("Cannot deassociate mme_ue->sgw_ue_id[%d] != sgw_ue->id[%d]",
                mme_ue->sgw_ue_id, sgw_ue->id);
}

void sgw_ue_source_associate_target(sgw_ue_t *source_ue, sgw_ue_t *target_ue)
{
    ogs_assert(source_ue);
    ogs_assert(target_ue);

    target_ue->mme_ue_id = source_ue->mme_ue_id;
    target_ue->source_ue_id = source_ue->id;
    source_ue->target_ue_id = target_ue->id;
}

void sgw_ue_source_deassociate_target(sgw_ue_t *sgw_ue)
{
    sgw_ue_t *source_ue = NULL;
    sgw_ue_t *target_ue = NULL;

    ogs_assert(sgw_ue);

    if (sgw_ue->target_ue_id >= OGS_MIN_POOL_ID &&
        sgw_ue->target_ue_id <= OGS_MAX_POOL_ID) {
        source_ue = sgw_ue;
        target_ue = sgw_ue_find_by_id(sgw_ue->target_ue_id);

        ogs_assert(source_ue->target_ue_id >= OGS_MIN_POOL_ID &&
                source_ue->target_ue_id <= OGS_MAX_POOL_ID);
        source_ue->target_ue_id = OGS_INVALID_POOL_ID;

        if (target_ue) {
            ogs_assert(target_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                    target_ue->source_ue_id <= OGS_MAX_POOL_ID);
            target_ue->source_ue_id = OGS_INVALID_POOL_ID;
        } else
            ogs_error("Target-UE-ID [%d] has already been removed "
                    "(SGW-S11-TEID[%d])",
                    source_ue->target_ue_id, source_ue->sgw_s11_teid);

    } else if (sgw_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                sgw_ue->source_ue_id <= OGS_MAX_POOL_ID) {
        target_ue = sgw_ue;
        source_ue = sgw_ue_find_by_id(sgw_ue->source_ue_id);

        if (source_ue) {
            ogs_assert(source_ue->target_ue_id >= OGS_MIN_POOL_ID &&
                    source_ue->target_ue_id <= OGS_MAX_POOL_ID);
            source_ue->target_ue_id = OGS_INVALID_POOL_ID;
        } else
            ogs_error("Source-UE-ID [%d] has already been removed "
                    "(SGW-S11-TEID[%d])",
                    target_ue->source_ue_id, target_ue->sgw_s11_teid);

        ogs_assert(target_ue->source_ue_id >= OGS_MIN_POOL_ID &&
                target_ue->source_ue_id <= OGS_MAX_POOL_ID);
        target_ue->source_ue_id = OGS_INVALID_POOL_ID;
    }
}

mme_sess_t *mme_sess_add(mme_ue_t *mme_ue, uint8_t pti)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;

    ogs_assert(mme_ue);

    ogs_pool_id_calloc(&mme_sess_pool, &sess);
    ogs_assert(sess);

    ogs_list_init(&sess->bearer_list);

    sess->mme_ue_id = mme_ue->id;
    sess->pti = pti;
    /* Explicit for clarity: OGS_INVALID_POOL_ID happens to be 0, so the
     * pool calloc already guarantees this, but the DNS selection code
     * depends on it and must not break if the constant ever changes. */
    sess->dns_id = OGS_INVALID_POOL_ID;

    bearer = mme_bearer_add(sess);
    if (!bearer) {
        ogs_error("[%s] Failed to add default bearer (sess_id=%d, PTI=%u)",
                mme_ue->imsi_bcd, sess->id, pti);
        ogs_pool_id_free(&mme_sess_pool, sess);
        return NULL;
    }

    ogs_list_add(&mme_ue->sess_list, sess);

    stats_add_mme_session();

    return sess;
}

void mme_sess_remove(mme_sess_t *sess)
{
    mme_ue_t *mme_ue = NULL;

    ogs_assert(sess);
    mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
    ogs_assert(mme_ue);

    ogs_list_remove(&mme_ue->sess_list, sess);

    mme_bearer_remove_all(sess);

    OGS_NAS_CLEAR_DATA(&sess->ue_pco);
    OGS_NAS_CLEAR_DATA(&sess->ue_epco);
    OGS_TLV_CLEAR_DATA(&sess->pgw_pco);
    OGS_TLV_CLEAR_DATA(&sess->pgw_epco);

    mme_dns_sess_clear(sess);

    mme_sess_set_session(sess, NULL);

    ogs_pool_id_free(&mme_sess_pool, sess);

    stats_remove_mme_session();
}

void mme_sess_remove_all(mme_ue_t *mme_ue)
{
    mme_sess_t *sess = NULL, *next_sess = NULL;

    sess = mme_sess_first(mme_ue);
    while (sess) {
        next_sess = mme_sess_next(sess);

        mme_sess_remove(sess);

        sess = next_sess;
    }
}

void mme_sess_set_session(mme_sess_t *sess, const ogs_session_t *session)
{
    ogs_session_t *new_session = NULL;

    ogs_assert(sess);

    if (session) {
        ogs_assert(session->name);
        new_session = ogs_calloc(1, sizeof(*new_session));
        ogs_assert(new_session);
        new_session->name = ogs_strdup(session->name);
        ogs_assert(new_session->name);

        /* Copy only the EPC fields populated by S6a/Gn. Framed routes are
         * delivered directly to the SMF and are not owned by the MME. */
        new_session->context_identifier = session->context_identifier;
        new_session->session_type = session->session_type;
        new_session->qos = session->qos;
        new_session->ambr = session->ambr;
        new_session->ue_ip = session->ue_ip;
        new_session->smf_ip = session->smf_ip;
        memcpy(new_session->charging_characteristics,
                session->charging_characteristics,
                sizeof(new_session->charging_characteristics));
        new_session->charging_characteristics_presence =
            session->charging_characteristics_presence;
    }

    if (sess->session) {
        ogs_free(sess->session->name);
        ogs_free(sess->session);
    }
    sess->session = new_session;
}

mme_sess_t *mme_sess_find_by_pti(const mme_ue_t *mme_ue, uint8_t pti)
{
    mme_sess_t *sess = NULL;

    sess = mme_sess_first(mme_ue);
    while(sess) {
        if (pti == sess->pti)
            return sess;

        sess = mme_sess_next(sess);
    }

    return NULL;
}

mme_sess_t *mme_sess_find_by_ebi(const mme_ue_t *mme_ue, uint8_t ebi)
{
    mme_bearer_t *bearer = NULL;

    bearer = mme_bearer_find_by_ue_ebi(mme_ue, ebi);
    if (bearer)
        return mme_sess_find_by_id(bearer->sess_id);

    return NULL;
}

mme_sess_t *mme_sess_find_by_apn(const mme_ue_t *mme_ue, const char *apn)
{
    mme_sess_t *sess = NULL;

    sess = mme_sess_first(mme_ue);
    while (sess) {
        if (sess->session) {
            ogs_assert(sess->session->name);
            if (ogs_strcasecmp(sess->session->name, apn) == 0)
                return sess;
        }
        sess = mme_sess_next(sess);
    }

    return NULL;
}

mme_sess_t *mme_sess_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&mme_sess_pool, id);
}

mme_sess_t *mme_sess_first(const mme_ue_t *mme_ue)
{
    return ogs_list_first(&mme_ue->sess_list);
}

mme_sess_t *mme_sess_next(mme_sess_t *sess)
{
    return ogs_list_next(sess);
}

unsigned int mme_sess_count(const mme_ue_t *mme_ue)
{
    unsigned int count = 0;
    mme_sess_t *sess = NULL;

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        count++;
    }

    return count;
}

mme_bearer_t *mme_bearer_add(mme_sess_t *sess)
{
    mme_event_t e;

    mme_bearer_t *bearer = NULL;
    mme_ue_t *mme_ue = NULL;

    ogs_assert(sess);
    mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
    ogs_assert(mme_ue);

    ogs_pool_id_calloc(&mme_bearer_pool, &bearer);
    ogs_assert(bearer);

    ogs_list_init(&bearer->update.xact_list);

    /*
     * Allocate a new EBI from the UE bitmap.
     * If all EBIs are exhausted, reject bearer creation.
     */
    bearer->ebi = mme_ebi_alloc(mme_ue);
    if (bearer->ebi == INVALID_EPS_BEARER_ID) {
        ogs_error("Bearer add failed: EBI pool exhausted (IMSI=%s)",
                mme_ue->imsi_bcd);
        ogs_pool_id_free(&mme_bearer_pool, bearer);
        return NULL;
    }

    ogs_info("[EBI-TRACK] Bearer added (EBI=%d ue_id=%d IMSI=%s "
            "bitmap=0x%04x)",
            bearer->ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);

    bearer->trace_created = ogs_time_now();

    bearer->mme_ue_id = mme_ue->id;
    bearer->sess_id = sess->id;

    ogs_list_add(&sess->bearer_list, bearer);

    bearer->t3489.timer = ogs_timer_add(
            ogs_app()->timer_mgr, mme_timer_t3489_expire,
            OGS_UINT_TO_POINTER(bearer->id));
    bearer->t3489.pkbuf = NULL;

    memset(&e, 0, sizeof(e));
    e.bearer_id = bearer->id;
    ogs_fsm_init(&bearer->sm, esm_state_initial, esm_state_final, &e);

    return bearer;
}

void mme_bearer_remove(mme_bearer_t *bearer)
{
    mme_event_t e;
    mme_ue_t *mme_ue = NULL;
    mme_sess_t *sess = NULL;
    ogs_gtp_xact_t *xact = NULL, *next_xact = NULL;

    ogs_assert(bearer);
    mme_ue = mme_ue_find_by_id(bearer->mme_ue_id);
    ogs_assert(mme_ue);
    sess = mme_sess_find_by_id(bearer->sess_id);
    ogs_assert(sess);

    ogs_info("[EBI-TRACK] Bearer removing (EBI=%d ue_id=%d IMSI=%s ESM=%s "
            "AGE=%lldms bitmap_before=0x%04x)",
            bearer->ebi, mme_ue->id, mme_ue->imsi_bcd,
            mme_ebi_track_esm_state_name(bearer),
            bearer->trace_created ? (long long)
                ogs_time_to_msec(ogs_time_now() - bearer->trace_created) :
                -1LL,
            mme_ue->ebi_bitmap);

    memset(&e, 0, sizeof(e));
    e.bearer_id = bearer->id;
    ogs_fsm_fini(&bearer->sm, &e);

    CLEAR_BEARER_ALL_TIMERS(bearer);
    ogs_timer_delete(bearer->t3489.timer);

    ogs_list_remove(&sess->bearer_list, bearer);

    OGS_TLV_CLEAR_DATA(&bearer->tft);

    ogs_expect(OGS_OK == mme_ebi_free(mme_ue, bearer->ebi));

    ogs_list_for_each_entry_safe(&bearer->update.xact_list,
            next_xact, xact, to_update_node) {
        ogs_timer_stop(xact->tm_peer);
        ogs_list_remove(&bearer->update.xact_list, &xact->to_update_node);
    }

    ogs_pool_id_free(&mme_bearer_pool, bearer);
}

void mme_bearer_remove_all(mme_sess_t *sess)
{
    mme_bearer_t *bearer = NULL, *next_bearer = NULL;

    ogs_assert(sess);

    bearer = mme_bearer_first(sess);
    while (bearer) {
        next_bearer = mme_bearer_next(bearer);

        mme_bearer_remove(bearer);

        bearer = next_bearer;
    }
}

mme_bearer_t *mme_bearer_find_by_sess_ebi(const mme_sess_t *sess, uint8_t ebi)
{
    mme_bearer_t *bearer = NULL;

    ogs_assert(sess);

    bearer = mme_bearer_first(sess);
    while (bearer) {
        if (ebi == bearer->ebi)
            return bearer;

        bearer = mme_bearer_next(bearer);
    }

    return NULL;
}

ogs_gtp_xact_t *mme_bearer_first_update_xact(mme_bearer_t *bearer)
{
    ogs_assert(bearer);
    return ogs_list_entry(ogs_list_first(&bearer->update.xact_list),
            ogs_gtp_xact_t, to_update_node);
}

mme_bearer_t *mme_bearer_find_by_ue_ebi(const mme_ue_t *mme_ue, uint8_t ebi)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;

    ogs_assert(mme_ue);

    sess = mme_sess_first(mme_ue);
    while (sess) {
        bearer = mme_bearer_find_by_sess_ebi(sess, ebi);
        if (bearer) {
            return bearer;
        }

        sess = mme_sess_next(sess);
    }

    return NULL;
}

mme_bearer_t *mme_bearer_find_or_add_by_message(
        mme_ue_t *mme_ue, ogs_nas_eps_message_t *message, int create_action)
{
    int r;
    uint8_t pti = OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED;
    uint8_t ebi = OGS_NAS_EPS_BEARER_IDENTITY_UNASSIGNED;

    mme_bearer_t *bearer = NULL;
    mme_sess_t *sess = NULL;
    mme_ue_t *sess_mme_ue = NULL;
    enb_ue_t *enb_ue = NULL;

    ogs_assert(mme_ue);
    ogs_assert(message);

    enb_ue = enb_ue_find_by_id(mme_ue->enb_ue_id);

    pti = message->esm.h.procedure_transaction_identity;
    ebi = message->esm.h.eps_bearer_identity;

    ogs_debug("mme_bearer_find_or_add_by_message() : "
            "ESM message type:%d, PTI:%d, EBI:%d",
            message->esm.h.message_type, pti, ebi);

    /*
     * TS 24.301 7.3.2: a PDN DISCONNECT REQUEST carries no EPS bearer
     * identity in its ESM header.  Checking it here, before the generic
     * non-zero-EBI lookup below returns the named bearer, keeps an
     * assigned or reserved header EBI (6.5.2.6 a) from selecting the
     * default or a dedicated bearer and dispatching the disconnect on it.
     */
    if (message->esm.h.message_type == OGS_NAS_EPS_PDN_DISCONNECT_REQUEST &&
            ebi != OGS_NAS_EPS_BEARER_IDENTITY_UNASSIGNED) {
        ogs_error("PDN disconnect with EBI[%d] in the ESM header", ebi);
        if (pti != OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED) {
            r = nas_eps_send_pdn_disconnect_reject(mme_ue, pti,
                    OGS_NAS_ESM_CAUSE_INVALID_EPS_BEARER_IDENTITY);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
        }
        return NULL;
    }

    if (ebi != OGS_NAS_EPS_BEARER_IDENTITY_UNASSIGNED) {
        bearer = mme_bearer_find_by_ue_ebi(mme_ue, ebi);
        if (!bearer) {
            ogs_error("No Bearer : EBI[%d]", ebi);
            r = nas_eps_send_attach_reject(enb_ue, mme_ue,
                    OGS_NAS_EMM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED,
                    OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }

        return bearer;
    }

    if (pti == OGS_NAS_PROCEDURE_TRANSACTION_IDENTITY_UNASSIGNED) {
        ogs_error("ESM message type: %d, Both PTI[%d] and EBI[%d] are 0",
                message->esm.h.message_type, pti, ebi);
        r = nas_eps_send_attach_reject(enb_ue, mme_ue,
                OGS_NAS_EMM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED,
                OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
        ogs_expect(r == OGS_OK);
        ogs_assert(r != OGS_ERROR);
        return NULL;
    }

    if (message->esm.h.message_type == OGS_NAS_EPS_PDN_DISCONNECT_REQUEST) {
        ogs_nas_eps_pdn_disconnect_request_t *pdn_disconnect_request =
            &message->esm.pdn_disconnect_request;
        ogs_nas_linked_eps_bearer_identity_t *linked_eps_bearer_identity =
            &pdn_disconnect_request->linked_eps_bearer_identity;

        bearer = mme_bearer_find_by_ue_ebi(mme_ue,
                linked_eps_bearer_identity->eps_bearer_identity);
        if (!bearer) {
            ogs_error("No Bearer : Linked-EBI[%d]",
                    linked_eps_bearer_identity->eps_bearer_identity);
            r = nas_eps_send_pdn_disconnect_reject(mme_ue, pti,
                    OGS_NAS_ESM_CAUSE_INVALID_EPS_BEARER_IDENTITY);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }

        /*
         * TS 24.301 6.5.2.2: the Linked EBI of a PDN DISCONNECT REQUEST
         * identifies the default bearer of the PDN connection.  A dedicated
         * bearer here is an invalid EPS bearer identity and 6.5.2.6 says to
         * answer with PDN DISCONNECT REJECT cause #43, not to dispatch the
         * disconnect on the dedicated bearer's ESM state machine.
         */
        sess = mme_sess_find_by_id(bearer->sess_id);
        if (!sess || mme_default_bearer_in_sess(sess) != bearer) {
            ogs_error("PDN disconnect for non-default Linked-EBI[%d]",
                    linked_eps_bearer_identity->eps_bearer_identity);
            r = nas_eps_send_pdn_disconnect_reject(mme_ue, pti,
                    OGS_NAS_ESM_CAUSE_INVALID_EPS_BEARER_IDENTITY);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }
    } else if (message->esm.h.message_type ==
            OGS_NAS_EPS_BEARER_RESOURCE_ALLOCATION_REQUEST) {
        ogs_nas_eps_bearer_resource_allocation_request_t
            *bearer_allocation_request =
                &message->esm.bearer_resource_allocation_request;
        ogs_nas_linked_eps_bearer_identity_t *linked_eps_bearer_identity =
            &bearer_allocation_request->linked_eps_bearer_identity;

        bearer = mme_bearer_find_by_ue_ebi(mme_ue,
                linked_eps_bearer_identity->eps_bearer_identity);
        if (!bearer) {
            ogs_error("No Bearer : Linked-EBI[%d]",
                    linked_eps_bearer_identity->eps_bearer_identity);
            r = nas_eps_send_bearer_resource_allocation_reject(
                    mme_ue, pti,
                    OGS_NAS_ESM_CAUSE_INVALID_EPS_BEARER_IDENTITY);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }

    } else if (message->esm.h.message_type ==
            OGS_NAS_EPS_BEARER_RESOURCE_MODIFICATION_REQUEST) {
        ogs_nas_eps_bearer_resource_modification_request_t
            *bearer_modification_request =
                &message->esm.bearer_resource_modification_request;
        ogs_nas_linked_eps_bearer_identity_t *linked_eps_bearer_identity =
            &bearer_modification_request->eps_bearer_identity_for_packet_filter;

        bearer = mme_bearer_find_by_ue_ebi(mme_ue,
                linked_eps_bearer_identity->eps_bearer_identity);
        if (!bearer) {
            ogs_error("No Bearer : Linked-EBI[%d]",
                    linked_eps_bearer_identity->eps_bearer_identity);
            r = nas_eps_send_bearer_resource_modification_reject(
                    mme_ue, pti,
                    OGS_NAS_ESM_CAUSE_INVALID_EPS_BEARER_IDENTITY);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }
    }

    if (bearer) {
        sess = mme_sess_find_by_id(bearer->sess_id);
        ogs_assert(sess);
        sess->pti = pti;

        return bearer;
    }

    if (message->esm.h.message_type == OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST) {
        ogs_nas_eps_pdn_connectivity_request_t *pdn_connectivity_request =
            &message->esm.pdn_connectivity_request;
        if (pdn_connectivity_request->presencemask &
            OGS_NAS_EPS_PDN_CONNECTIVITY_REQUEST_ACCESS_POINT_NAME_PRESENT) {
            sess = mme_sess_find_by_apn(mme_ue,
                    pdn_connectivity_request->access_point_name.apn);
            if (sess && create_action != OGS_GTP_CREATE_IN_ATTACH_REQUEST) {

                sess->pti = pti;

                r = nas_eps_send_pdn_connectivity_reject(
                        sess,
                        OGS_NAS_ESM_CAUSE_MULTIPLE_PDN_CONNECTIONS_FOR_A_GIVEN_APN_NOT_ALLOWED,
                        create_action);
                ogs_expect(r == OGS_OK);
                ogs_assert(r != OGS_ERROR);
                ogs_warn("APN duplicated [%s]",
                    pdn_connectivity_request->access_point_name.apn);
                return NULL;
            }
        } else if (pdn_connectivity_request->request_type.value !=
                OGS_NAS_EPS_REQUEST_TYPE_EMERGENCY) {
            sess = mme_sess_first(mme_ue);
            ogs_debug("[%s:%p]", mme_ue->imsi_bcd, mme_ue);
            if (sess) {
                ogs_debug("[%s:%d:%d:%p]",
                    sess->session ? sess->session->name : "Unknown",
                    sess->pti, pti, sess);

                sess_mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
                ogs_debug("[%s:%p]",
                    sess_mme_ue ? sess_mme_ue->imsi_bcd : "Unknown",
                    sess_mme_ue);
            }
        }

        if (!sess) {
            sess = mme_sess_add(mme_ue, pti);
            ogs_assert(sess);

            ogs_debug("[%s:%p]", mme_ue->imsi_bcd, mme_ue);
            ogs_debug("[%s:%d:%d:%p]",
                sess->session ? sess->session->name : "Unknown",
                sess->pti, pti, sess);

            sess_mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
            ogs_debug("[%s:%p]",
                sess_mme_ue ? sess_mme_ue->imsi_bcd : "Unknown",
                sess_mme_ue);
        } else {
            sess->pti = pti;
            ogs_debug("[%s:%p]", mme_ue->imsi_bcd, mme_ue);
            ogs_debug("[%s:%d:%d:%p]",
                sess->session ? sess->session->name : "Unknown",
                sess->pti, pti, sess);

            sess_mme_ue = mme_ue_find_by_id(sess->mme_ue_id);
            ogs_debug("[%s:%p]",
                sess_mme_ue ? sess_mme_ue->imsi_bcd : "Unknown",
                sess_mme_ue);
        }

    } else {
        sess = mme_sess_find_by_pti(mme_ue, pti);
        if (!sess) {
            ogs_error("No Session : ESM message type[%d], PTI[%d]",
                    message->esm.h.message_type, pti);
            r = nas_eps_send_attach_reject(enb_ue, mme_ue,
                    OGS_NAS_EMM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED,
                    OGS_NAS_ESM_CAUSE_PROTOCOL_ERROR_UNSPECIFIED);
            ogs_expect(r == OGS_OK);
            ogs_assert(r != OGS_ERROR);
            return NULL;
        }
    }

    bearer = mme_default_bearer_in_sess(sess);
    if (!bearer) {
        ogs_error("No Bearer(%d) : ESM message type:%d, PTI:%d, EBI:%d",
                mme_sess_count(mme_ue), message->esm.h.message_type, pti, ebi);
        ogs_assert_if_reached();
    }

    return bearer;
}

mme_bearer_t *mme_default_bearer_in_sess(mme_sess_t *sess)
{
    ogs_assert(sess);
    return mme_bearer_first(sess);
}

mme_bearer_t *mme_linked_bearer(mme_bearer_t *bearer)
{
    mme_sess_t *sess = NULL;

    ogs_assert(bearer);
    sess = mme_sess_find_by_id(bearer->sess_id);
    ogs_assert(sess);

    return mme_default_bearer_in_sess(sess);
}

mme_bearer_t *mme_bearer_first(const mme_sess_t *sess)
{
    ogs_assert(sess);

    return ogs_list_first(&sess->bearer_list);
}

mme_bearer_t *mme_bearer_next(mme_bearer_t *bearer)
{
    ogs_assert(bearer);
    return ogs_list_next(bearer);
}

mme_bearer_t *mme_bearer_find_by_id(ogs_pool_id_t id)
{
    return ogs_pool_find_by_id(&mme_bearer_pool, id);
}

void mme_session_remove_all(mme_ue_t *mme_ue)
{
    int i;

    ogs_assert(mme_ue);

    ogs_assert(mme_ue->num_of_session <= OGS_MAX_NUM_OF_SESS);
    for (i = 0; i < mme_ue->num_of_session; i++) {
        if (mme_ue->session[i].name)
            ogs_free(mme_ue->session[i].name);
    }
    memset(mme_ue->session, 0, sizeof(mme_ue->session));

    mme_ue->num_of_session = 0;
}

ogs_session_t *mme_session_find_by_apn(mme_ue_t *mme_ue, const char *apn)
{
    ogs_session_t *session = NULL;
    int i = 0;

    ogs_assert(mme_ue);
    ogs_assert(apn);

    ogs_assert(mme_ue->num_of_session <= OGS_MAX_NUM_OF_SESS);
    for (i = 0; i < mme_ue->num_of_session; i++) {
        session = &mme_ue->session[i];
        ogs_assert(session->name);
        if (ogs_strcasecmp(session->name, apn) == 0)
            return session;
    }

    return NULL;
}

ogs_session_t *mme_default_session(mme_ue_t *mme_ue)
{
    ogs_session_t *session = NULL;
    int i = 0;

    ogs_assert(mme_ue);

    ogs_assert(mme_ue->num_of_session <= OGS_MAX_NUM_OF_SESS);
    for (i = 0; i < mme_ue->num_of_session; i++) {
        session = &mme_ue->session[i];
        if (session->context_identifier == mme_ue->context_identifier)
            return session;
    }

    return NULL;
}

int mme_find_served_tai(ogs_eps_tai_t *tai)
{
    int i = 0, j = 0, k = 0;

    ogs_assert(tai);

    for (i = 0; i < self.num_of_served_tai; i++) {
        ogs_eps_tai0_list_t *list0 = &self.served_tai[i].list0;
        ogs_eps_tai1_list_t *list1 = &self.served_tai[i].list1;
        ogs_eps_tai2_list_t *list2 = &self.served_tai[i].list2;

        for (j = 0; list0->tai[j].num; j++) {
            ogs_assert(list0->tai[j].type == OGS_TAI0_TYPE);
            ogs_assert(list0->tai[j].num <= OGS_MAX_NUM_OF_TAI);

            for (k = 0; k < list0->tai[j].num; k++) {
                if (memcmp(&list0->tai[j].plmn_id,
                            &tai->plmn_id, OGS_PLMN_ID_LEN) == 0 &&
                    list0->tai[j].tac[k] == tai->tac) {
                    return i;
                }
            }
        }

        for (j = 0; list1->tai[j].num; j++) {
            ogs_assert(list1->tai[j].type == OGS_TAI1_TYPE);
            ogs_assert(list1->tai[j].num <= OGS_MAX_NUM_OF_TAI);

            if (memcmp(&list1->tai[j].plmn_id,
                        &tai->plmn_id, OGS_PLMN_ID_LEN) == 0 &&
                    list1->tai[j].tac <= tai->tac &&
                    tai->tac < (list1->tai[j].tac+list1->tai[j].num))
                return i;
        }

        if (list2->num) {
            ogs_assert(list2->type == OGS_TAI2_TYPE);
            ogs_assert(list2->num <= OGS_MAX_NUM_OF_TAI);

            for (j = 0; j < list2->num; j++) {
                if (memcmp(&list2->tai[j].plmn_id,
                            &tai->plmn_id, OGS_PLMN_ID_LEN) == 0 &&
                    list2->tai[j].tac == tai->tac) {
                    return i;
                }
            }
        }
    }

    return -1;
}

#if 0 /* DEPRECATED */
int mme_m_tmsi_pool_generate(void)
{
    int j;
    int index = 0;

    ogs_trace("M-TMSI Pool try to generate...");
    while (index < ogs_global_conf()->max.ue*2) {
        mme_m_tmsi_t *m_tmsi = NULL;
        int conflict = 0;

        m_tmsi = &m_tmsi_pool.array[index];
        ogs_assert(m_tmsi);
        *m_tmsi = ogs_random32();

        /* for mapped-GUTI */
        *m_tmsi |= 0xc0000000;
        *m_tmsi &= 0xff00ffff;

        for (j = 0; j < index; j++) {
            if (*m_tmsi == m_tmsi_pool.array[j]) {
                conflict = 1;
                ogs_trace("[M-TMSI CONFLICT]  %d:0x%x == %d:0x%x",
                        index, *m_tmsi, j, m_tmsi_pool.array[j]);
                break;
            }
        }
        if (conflict == 1) {
            continue;
        }

        index++;
    }
    m_tmsi_pool.size = index;
    ogs_trace("M-TMSI Pool generate...done");

    return OGS_OK;
}
#endif

mme_m_tmsi_t *mme_m_tmsi_alloc(void)
{
    mme_m_tmsi_t *m_tmsi = NULL;

    ogs_pool_alloc(&m_tmsi_pool, &m_tmsi);
    ogs_assert(m_tmsi);

    /* TS23.003
     * 2.8.2.1.2 Mapping in the UE
     *
     * E-UTRAN <M-TMSI> maps as follows:
     * - 6 bits of the E-UTRAN <M-TMSI> starting at bit 29 and down to bit 24
     * are mapped into bit 29 and down to bit 24 of the GERAN/UTRAN <P-TMSI>;
     * - 16 bits of the E-UTRAN <M-TMSI> starting at bit 15 and down to bit 0
     * are mapped into bit 15 and down to bit 0 of the GERAN/UTRAN <P-TMSI>;
     * - and the remaining 8 bits of the E-UTRAN <M-TMSI> are
     * mapped into the 8 Most Significant Bits of the <P-TMSI signature> field.
     *
     * The UE shall fill the remaining 2 octets of the <P-TMSI signature>
     * according to clauses 9.1.1, 9.4.1, 10.2.1, or 10.5.1
     * of 3GPP TS.33.401 [89] , as appropriate, for RAU/Attach procedures
     */

    ogs_assert(*m_tmsi <= 0x003fffff);

    *m_tmsi = ((*m_tmsi & 0xffff) | ((*m_tmsi & 0x003f0000) << 8));
    *m_tmsi |= 0xc0000000;

    return m_tmsi;
}

int mme_m_tmsi_free(mme_m_tmsi_t *m_tmsi)
{
    ogs_assert(m_tmsi);

    /* Restore M-TMSI by Issue #2307 */
    *m_tmsi &= 0x3fffffff;
    *m_tmsi = ((*m_tmsi & 0xffff) | ((*m_tmsi & 0x3f000000) >> 8));
    ogs_pool_free(&m_tmsi_pool, m_tmsi);

    return OGS_OK;
}

/*
 * EPS Bearer ID (EBI) management
 *
 * In EPC, valid EBIs are in range [5..15].
 * Each UE can have at most 11 bearers.
 *
 * We track EBI usage with a bitmap rather than ogs_pool nodes,
 * because bearer contexts may migrate between MME-UE objects
 * during UE context relocation (OLD UE -> NEW UE).
 *
 * Bitmap-based tracking avoids ownership issues with pool-internal
 * pointers (ebi_node) and supports safe EBI reservation.
 */
/* [EBI-TRACK] instrumentation ------------------------------------------
 *
 * Debug aid for the 2026-07-19 production MME crash:
 *   ERROR: No available EBI (range 5-15)
 *   ERROR: Bearer add failed: EBI pool exhausted
 *   FATAL: mme_s11_handle_create_bearer_request: Assertion `bearer' failed.
 *
 * Shortly before the crash, the same UE retained bearer contexts
 * (EBI 10..15) outside ESM-ACTIVE state ("No active EPS bearer [n]").
 * Those contexts, or their corresponding EBI bitmap reservations,
 * were apparently not released before subsequent Create Bearer
 * Requests exhausted the per-UE EBI range.  These helpers surface
 * every EBI state change and dump all bearer contexts of a UE so
 * the leak path can be identified, not to prove a presumed cause.
 */
const char *mme_ebi_track_esm_state_name(mme_bearer_t *bearer)
{
    ogs_assert(bearer);

    if (OGS_FSM_CHECK(&bearer->sm, esm_state_active))
        return "ACTIVE";
    if (OGS_FSM_CHECK(&bearer->sm, esm_state_inactive))
        return "INACTIVE";
    if (OGS_FSM_CHECK(&bearer->sm, esm_state_pdn_will_disconnect))
        return "PDN-WILL-DISCONNECT";
    if (OGS_FSM_CHECK(&bearer->sm, esm_state_pdn_did_disconnect))
        return "PDN-DID-DISCONNECT";
    if (OGS_FSM_CHECK(&bearer->sm, esm_state_bearer_deactivated))
        return "BEARER-DEACTIVATED";
    if (OGS_FSM_CHECK(&bearer->sm, esm_state_exception))
        return "EXCEPTION";

    return "UNKNOWN";
}

void mme_ebi_track_dump(mme_ue_t *mme_ue, const char *reason)
{
    mme_sess_t *sess = NULL;
    mme_bearer_t *bearer = NULL;
    ogs_time_t now = ogs_time_now();
    int num_bearer = 0;
    uint8_t ebi;
    uint16_t ebi_mask = 0;
    uint16_t bearer_bitmap = 0, duplicate_bitmap = 0;
    uint16_t bitmap_only, bearer_only;

    ogs_assert(mme_ue);

    for (ebi = MIN_EPS_BEARER_ID; ebi <= MAX_EPS_BEARER_ID; ebi++)
        ebi_mask |= (1U << ebi);

    ogs_error("[EBI-TRACK] ===== EBI DUMP (%s) ue_id[%d] IMSI[%s] "
            "bitmap[0x%04x] =====",
            reason ? reason : "-",
            mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);

    ogs_list_for_each(&mme_ue->sess_list, sess) {
        ogs_list_for_each(&sess->bearer_list, bearer) {
            num_bearer++;
            if (bearer->ebi >= MIN_EPS_BEARER_ID &&
                bearer->ebi <= MAX_EPS_BEARER_ID) {
                uint16_t ebi_bit = (uint16_t)(1U << bearer->ebi);

                if (bearer_bitmap & ebi_bit)
                    duplicate_bitmap |= ebi_bit;
                bearer_bitmap |= ebi_bit;
            } else {
                /* Diagnostic code must not crash on a corrupted
                 * context: guard the shift below against out-of-range
                 * EBI values instead of computing (1U << ebi) blindly. */
                ogs_error("[EBI-TRACK]   INVALID EBI[%d] "
                        "outside range[%d-%d]",
                        bearer->ebi,
                        MIN_EPS_BEARER_ID, MAX_EPS_BEARER_ID);
            }
            ogs_error("[EBI-TRACK]   EBI[%d] APN[%s] ESM[%s] AGE[%lldms] "
                    "ENB_S1U_TEID[0x%x] SGW_S1U_TEID[0x%x]",
                    bearer->ebi,
                    (sess->session && sess->session->name) ?
                        sess->session->name : "-",
                    mme_ebi_track_esm_state_name(bearer),
                    bearer->trace_created ? (long long)
                        ogs_time_to_msec(now - bearer->trace_created) : -1LL,
                    bearer->enb_s1u_teid, bearer->sgw_s1u_teid);
        }
    }

    /* Reconcile the EBI bitmap against the actual bearer contexts:
     *   bitmap_only  != 0 : EBI bit set but no bearer context
     *                       (missing mme_ebi_free() or migration bug)
     *   bearer_only  != 0 : bearer context exists but EBI bit clear
     *                       (freed while the context survived)
     *   duplicate    != 0 : two bearer contexts share the same EBI
     *   all zero + full   : genuine bearer context accumulation */
    bitmap_only = (mme_ue->ebi_bitmap & ebi_mask) & ~bearer_bitmap;
    bearer_only = bearer_bitmap & ~(mme_ue->ebi_bitmap & ebi_mask);

    ogs_error("[EBI-TRACK] SUMMARY bitmap[0x%04x] bearer_bitmap[0x%04x] "
            "bitmap_only[0x%04x] bearer_only[0x%04x] duplicate[0x%04x]",
            mme_ue->ebi_bitmap, bearer_bitmap,
            bitmap_only, bearer_only, duplicate_bitmap);

    ogs_error("[EBI-TRACK] ===== END DUMP: %d bearer context(s) =====",
            num_bearer);
}
/* --------------------------------------------------------------------- */

uint8_t mme_ebi_alloc(mme_ue_t *mme_ue)
{
    uint8_t ebi;

    ogs_assert(mme_ue);

    for (ebi = MIN_EPS_BEARER_ID; ebi <= MAX_EPS_BEARER_ID; ebi++) {

        if (!(mme_ue->ebi_bitmap & (1 << ebi))) {
            mme_ue->ebi_bitmap |= (1U << ebi);
            ogs_info("[EBI-TRACK] EBI allocated [%d] ue_id[%d] IMSI[%s] "
                    "bitmap[0x%04x]",
                    ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);
            return ebi;
        }
    }

    ogs_error("No available EBI (range %d-%d)",
            MIN_EPS_BEARER_ID, MAX_EPS_BEARER_ID);
    mme_ebi_track_dump(mme_ue, "ALLOC-FAIL");

    return INVALID_EPS_BEARER_ID; /* no available EBI */
}

int mme_ebi_free(mme_ue_t *mme_ue, int ebi)
{
    ogs_assert(mme_ue);

    if (ebi < MIN_EPS_BEARER_ID || ebi > MAX_EPS_BEARER_ID) {
        ogs_error("Invalid EBI to free [%d]", ebi);
        return OGS_ERROR;
    }

    if (!(mme_ue->ebi_bitmap & (1U << ebi))) {
        /* Not necessarily a double free: a missed bitmap migration or
         * an ownership change after a failed reservation also lands
         * here.  Either way this must not happen in normal operation,
         * so dump the full context. */
        ogs_error("[EBI-TRACK] FREE-UNRESERVED EBI[%d] not marked "
                "allocated ue_id[%d] IMSI[%s] bitmap[0x%04x]",
                ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);
        mme_ebi_track_dump(mme_ue, "FREE-UNRESERVED");
    }

    mme_ue->ebi_bitmap &= ~(1U << ebi);

    ogs_info("[EBI-TRACK] EBI freed [%d] ue_id[%d] IMSI[%s] bitmap[0x%04x]",
            ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);

    return OGS_OK;
}

int mme_ebi_reserve(mme_ue_t *mme_ue, int ebi)
{
    ogs_assert(mme_ue);

    if (ebi < MIN_EPS_BEARER_ID || ebi > MAX_EPS_BEARER_ID) {
        ogs_error("Invalid EBI to reserve [%d]", ebi);
        return OGS_ERROR;
    }

    if (mme_ue->ebi_bitmap & (1U << ebi)) {
        /* No mme_ebi_track_dump() here: the only caller is the
         * Phase-1 UE migration loop, where the target UE's sess_list
         * is still empty while its bitmap already holds legitimately
         * migrated reservations -- a dump SUMMARY at this point would
         * misreport those pending bits as bitmap_only. */
        ogs_error("[EBI-TRACK] RESERVE-COLLISION EBI[%d] already reserved "
                "ue_id[%d] IMSI[%s] bitmap[0x%04x]",
                ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);
        return OGS_ERROR;
    }

    mme_ue->ebi_bitmap |= (1U << ebi);
    ogs_info("[EBI-TRACK] EBI reserved [%d] ue_id[%d] IMSI[%s] "
            "bitmap[0x%04x]",
            ebi, mme_ue->id, mme_ue->imsi_bcd, mme_ue->ebi_bitmap);
    return OGS_OK;
}

uint8_t mme_selected_int_algorithm(mme_ue_t *mme_ue)
{
    int i;

    ogs_assert(mme_ue);

    for (i = 0; i < mme_self()->num_of_integrity_order; i++) {
        if (mme_ue->ue_network_capability.eia &
                (0x80 >> mme_self()->integrity_order[i])) {
            return mme_self()->integrity_order[i];
        }
    }

    return 0;
}

uint8_t mme_selected_enc_algorithm(mme_ue_t *mme_ue)
{
    int i;

    ogs_assert(mme_ue);

    for (i = 0; i < mme_self()->num_of_ciphering_order; i++) {
        if (mme_ue->ue_network_capability.eea &
                (0x80 >> mme_self()->ciphering_order[i])) {
            return mme_self()->ciphering_order[i];
        }
    }

    return 0;
}

/*
 * Save the sensitive (partial) context fields
 * from the UE context into the memento
 */
void mme_ue_save_memento(mme_ue_t *mme_ue, mme_ue_memento_t *memento)
{
    ogs_assert(mme_ue);
    ogs_assert(memento);

    memento->ue_ksi = mme_ue->nas_eps.ue.ksi;
    memento->ue_tsc = mme_ue->nas_eps.ue.tsc;
    memento->mme_ksi = mme_ue->nas_eps.mme.ksi;
    memento->mme_tsc = mme_ue->nas_eps.mme.tsc;

    memcpy(&memento->ue_network_capability,
            &mme_ue->ue_network_capability,
            sizeof(memento->ue_network_capability));
    memcpy(&memento->ms_network_capability,
            &mme_ue->ms_network_capability,
            sizeof(memento->ms_network_capability));
    memcpy(&memento->ue_additional_security_capability,
            &mme_ue->ue_additional_security_capability,
            sizeof(memento->ue_additional_security_capability));
    memcpy(memento->xres, mme_ue->xres, OGS_MAX_RES_LEN);
    memento->xres_len = mme_ue->xres_len;
    memcpy(memento->kasme, mme_ue->kasme, OGS_SHA256_DIGEST_SIZE);
    memcpy(memento->rand, mme_ue->rand, OGS_RAND_LEN);
    memcpy(memento->autn, mme_ue->autn, OGS_AUTN_LEN);
    memcpy(memento->knas_int, mme_ue->knas_int,
           OGS_SHA256_DIGEST_SIZE / 2);
    memcpy(memento->knas_enc, mme_ue->knas_enc,
           OGS_SHA256_DIGEST_SIZE / 2);
    memento->dl_count = mme_ue->dl_count;
    memento->ul_count = mme_ue->ul_count.i32;
    memento->ul_count_accepted = mme_ue->ul_count_accepted;
    memcpy(memento->kenb, mme_ue->kenb, OGS_SHA256_DIGEST_SIZE);
    memcpy(memento->hash_mme, mme_ue->hash_mme, OGS_HASH_MME_LEN);
    memento->nonceue = mme_ue->nonceue;
    memento->noncemme = mme_ue->noncemme;
    memento->gprs_ciphering_key_sequence_number =
        mme_ue->gprs_ciphering_key_sequence_number;
    memcpy(memento->nh, mme_ue->nh, OGS_SHA256_DIGEST_SIZE);
    memento->selected_enc_algorithm = mme_ue->selected_enc_algorithm;
    memento->selected_int_algorithm = mme_ue->selected_int_algorithm;
}

/* Restore the sensitive context fields into the UE context */
void mme_ue_restore_memento(mme_ue_t *mme_ue, const mme_ue_memento_t *memento)
{
    ogs_assert(mme_ue);
    ogs_assert(memento);

    mme_ue->nas_eps.ue.ksi = memento->ue_ksi;
    mme_ue->nas_eps.ue.tsc = memento->ue_tsc;
    mme_ue->nas_eps.mme.ksi = memento->mme_ksi;
    mme_ue->nas_eps.mme.tsc = memento->mme_tsc;

    memcpy(&mme_ue->ue_network_capability,
            &memento->ue_network_capability,
            sizeof(mme_ue->ue_network_capability));
    memcpy(&mme_ue->ms_network_capability,
            &memento->ms_network_capability,
            sizeof(mme_ue->ms_network_capability));
    memcpy(&mme_ue->ue_additional_security_capability,
            &memento->ue_additional_security_capability,
            sizeof(mme_ue->ue_additional_security_capability));
    memcpy(mme_ue->xres, memento->xres, OGS_MAX_RES_LEN);
    mme_ue->xres_len = memento->xres_len;
    memcpy(mme_ue->kasme, memento->kasme, OGS_SHA256_DIGEST_SIZE);
    memcpy(mme_ue->rand, memento->rand, OGS_RAND_LEN);
    memcpy(mme_ue->autn, memento->autn, OGS_AUTN_LEN);
    /* TS 24.301 4.4.3.1: keys that were not replaced keep their NAS COUNT */
    if (memcmp(mme_ue->knas_int, memento->knas_int,
            OGS_SHA256_DIGEST_SIZE / 2))
        mme_ue->dl_count = memento->dl_count;
    memcpy(mme_ue->knas_int, memento->knas_int,
           OGS_SHA256_DIGEST_SIZE / 2);
    memcpy(mme_ue->knas_enc, memento->knas_enc,
           OGS_SHA256_DIGEST_SIZE / 2);
    mme_ue->ul_count.i32 = memento->ul_count;
    mme_ue->ul_count_accepted = memento->ul_count_accepted;
    memcpy(mme_ue->kenb, memento->kenb, OGS_SHA256_DIGEST_SIZE);
    memcpy(mme_ue->hash_mme, memento->hash_mme, OGS_HASH_MME_LEN);
    mme_ue->nonceue = memento->nonceue;
    mme_ue->noncemme = memento->noncemme;
    mme_ue->gprs_ciphering_key_sequence_number =
        memento->gprs_ciphering_key_sequence_number;
    memcpy(mme_ue->nh, memento->nh, OGS_SHA256_DIGEST_SIZE);
    mme_ue->selected_enc_algorithm = memento->selected_enc_algorithm;
    mme_ue->selected_int_algorithm = memento->selected_int_algorithm;
}

static void stats_add_enb_ue(void)
{
    mme_metrics_inst_global_inc(MME_METR_GLOB_GAUGE_ENB_UE);
    num_of_enb_ue = num_of_enb_ue + 1;
    ogs_info("[Added] Number of eNB-UEs is now %d", num_of_enb_ue);
}

static void stats_remove_enb_ue(void)
{
    mme_metrics_inst_global_dec(MME_METR_GLOB_GAUGE_ENB_UE);
    num_of_enb_ue = num_of_enb_ue - 1;
    ogs_info("[Removed] Number of eNB-UEs is now %d", num_of_enb_ue);
}

static void stats_add_mme_session(void)
{
    mme_metrics_inst_global_inc(MME_METR_GLOB_GAUGE_MME_SESS);
    num_of_mme_sess = num_of_mme_sess + 1;
    ogs_info("[Added] Number of MME-Sessions is now %d", num_of_mme_sess);
}

static void stats_remove_mme_session(void)
{
    mme_metrics_inst_global_dec(MME_METR_GLOB_GAUGE_MME_SESS);
    num_of_mme_sess = num_of_mme_sess - 1;
    ogs_info("[Removed] Number of MME-Sessions is now %d", num_of_mme_sess);
}

/*--------------------------------------------------------------
 *  Emergency Number (EMERG) Management Functions
 *-------------------------------------------------------------*/
mme_emerg_t *mme_emerg_add(uint8_t categories, const char *digits)
{
    mme_emerg_t *emerg = NULL;

    ogs_pool_id_calloc(&mme_emerg_pool, &emerg);

    /* Try to allocate an emergency entry from the pool */
    if (!emerg) {
        ogs_error("Failed to allocate mme_emerg_t from mme_emerg_pool");
        return NULL;
    }

    /* Set attributes */
    emerg->categories = categories;
    emerg->digits = digits;

    /* Add to the golbal emergency list */
    ogs_list_add(&self.emerg_list, emerg);

    ogs_debug("Added Emergency Number %s (categories 0x%02x)",
            digits, categories);

    return emerg;
}

void mme_emerg_remove(mme_emerg_t *emerg)
{
    if (!emerg)
        return;

    /* Remove from the list */
    ogs_list_remove(&self.emerg_list, emerg);

    /* Release object back to the pool */
    ogs_pool_id_free(&mme_emerg_pool, emerg);

    ogs_debug("Emergency number entry removed");
}

void mme_emerg_remove_all(void)
{
    mme_emerg_t *emerg, *tmp;

    /* Iterate safely and free all entries */
    ogs_list_for_each_safe(&self.emerg_list, tmp, emerg)
        ogs_pool_id_free(&mme_emerg_pool, emerg);

    ogs_debug("All emergency number entries removed");
}

/*--------------------------------------------------------------
 * SBc-AP Context Functions for Cell Broadcast (CMAS/PWS)
 *-------------------------------------------------------------*/

mme_sbcap_t *mme_sbcap_add(ogs_sock_t *sock, ogs_sockaddr_t *addr)
{
    mme_sbcap_t *sbc = NULL;
    mme_event_t e;

    ogs_assert(sock);
    ogs_assert(addr);

    ogs_pool_alloc(&mme_sbc_pool, &sbc);
    ogs_assert(sbc);
    memset(sbc, 0, sizeof *sbc);

    sbc->sctp.sock = sock;
    sbc->sctp.addr = addr;
    sbc->sctp.type = mme_sbcap_sock_type(sbc->sctp.sock);

    if (sbc->sctp.type == SOCK_STREAM) {
        sbc->sctp.poll.read = ogs_pollset_add(ogs_app()->pollset,
            OGS_POLLIN, sock->fd, sbcap_recv_upcall, sock);
        ogs_assert(sbc->sctp.poll.read);

        ogs_list_init(&sbc->sctp.write_queue);
    }

    sbc->max_num_of_ostreams = 0;
    sbc->ostream_id = 0;

    ogs_hash_set(self.sbcap_addr_hash,
            sbc->sctp.addr, sizeof(ogs_sockaddr_t), sbc);

    memset(&e, 0, sizeof(e));
    e.sbc = sbc;
    ogs_fsm_init(&sbc->sm, sbcap_state_initial, sbcap_state_final, &e);

    ogs_list_add(&self.sbcap_list, sbc);

    ogs_info("[Added] Number of SBC/CBC is now %d",
            ogs_list_count(&self.sbcap_list));

    return sbc;
}

int mme_sbc_remove(mme_sbcap_t *sbc)
{
    mme_event_t e;

    ogs_assert(sbc);

    ogs_list_remove(&self.sbcap_list, sbc);

    memset(&e, 0, sizeof(e));
    e.sbc = sbc;
    ogs_fsm_fini(&sbc->sm, &e);

    ogs_hash_set(self.sbcap_addr_hash,
            sbc->sctp.addr, sizeof(ogs_sockaddr_t), NULL);

    /*
     * Same teardown as mme_enb_remove(): ogs_sctp_flush_and_destroy() already
     * removes poll.read/poll.write, destroys the socket and frees the address.
     * Removing poll.read here and destroying the socket again crashed the MME
     * (epoll_remove assertion) whenever a CBC closed its association.
     */
    ogs_sctp_flush_and_destroy(&sbc->sctp);

    ogs_pool_free(&mme_sbc_pool, sbc);

    ogs_info("[Removed] Number of SBC/CBC is now %d",
            ogs_list_count(&self.sbcap_list));

    return OGS_OK;
}

int mme_sbc_remove_all(void)
{
    mme_sbcap_t *sbc = NULL, *next_sbc = NULL;

    ogs_list_for_each_safe(&self.sbcap_list, next_sbc, sbc)
        mme_sbc_remove(sbc);

    return OGS_OK;
}

mme_sbcap_t *mme_sbcap_find_by_addr(ogs_sockaddr_t *addr)
{
    ogs_assert(addr);
    return (mme_sbcap_t *)ogs_hash_get(self.sbcap_addr_hash,
            addr, sizeof(ogs_sockaddr_t));
}

int mme_sbcap_sock_type(ogs_sock_t *sock)
{
    ogs_socknode_t *snode = NULL;

    ogs_assert(sock);

    ogs_list_for_each(&mme_self()->sbcap_list, snode) {
        if (snode->sock == sock) return SOCK_SEQPACKET;
    }

    return SOCK_STREAM;
}
