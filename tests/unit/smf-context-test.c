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

#include "smf/context.h"
#include "core/abts.h"

#define MAX_NUM_OF_TEST_UE      2
#define MAX_NUM_OF_TEST_SESS    2

extern ogs_hash_t *metrics_hash_gtp_node;    /* src/smf/metrics.c */

/* Handle a GTPv1 Create PDP Context Request. */
static smf_sess_t *add_by_gtp1(const char *imsi_bcd, const char *name)
{
    ogs_gtp1_message_t message;
    ogs_gtp1_create_pdp_context_request_t *req =
        &message.create_pdp_context_request;
    uint8_t imsi[OGS_MAX_IMSI_LEN];
    int imsi_len = 0;
    char apn[OGS_MAX_APN_LEN+1];

    memset(&message, 0, sizeof(message));

    ogs_bcd_to_buffer(imsi_bcd, imsi, &imsi_len);
    req->imsi.presence = 1;
    req->imsi.data = imsi;
    req->imsi.len = imsi_len;

    req->access_point_name.presence = 1;
    req->access_point_name.data = apn;
    req->access_point_name.len =
        ogs_fqdn_build(apn, sizeof(apn), name, strlen(name));

    req->rat_type.presence = 1;
    req->rat_type.u8 = OGS_GTP1_RAT_TYPE_EUTRAN;

    /* Only the presence of these IEs is checked here. */
    req->tunnel_endpoint_identifier_data_i.presence = 1;
    req->nsapi.presence = 1;
    req->sgsn_address_for_signalling.presence = 1;
    req->sgsn_address_for_user_traffic.presence = 1;
    req->quality_of_service_profile.presence = 1;

    return smf_sess_add_by_gtp1_message(&message);
}

/* Handle a GTPv2 Create Session Request. */
static smf_sess_t *add_by_gtp2(const char *imsi_bcd, const char *name)
{
    ogs_gtp2_message_t message;
    ogs_gtp2_create_session_request_t *req = &message.create_session_request;
    uint8_t imsi[OGS_MAX_IMSI_LEN];
    int imsi_len = 0;
    char apn[OGS_MAX_APN_LEN+1];

    memset(&message, 0, sizeof(message));

    ogs_bcd_to_buffer(imsi_bcd, imsi, &imsi_len);
    req->imsi.presence = 1;
    req->imsi.data = imsi;
    req->imsi.len = imsi_len;

    req->access_point_name.presence = 1;
    req->access_point_name.data = apn;
    req->access_point_name.len =
        ogs_fqdn_build(apn, sizeof(apn), name, strlen(name));

    req->rat_type.presence = 1;
    req->rat_type.u8 = OGS_GTP2_RAT_TYPE_EUTRAN;

    return smf_sess_add_by_gtp2_message(&message);
}

static smf_ue_t *find_ue(const char *imsi_bcd)
{
    uint8_t imsi[OGS_MAX_IMSI_LEN];
    int imsi_len = 0;

    ogs_bcd_to_buffer(imsi_bcd, imsi, &imsi_len);

    return smf_ue_find_by_imsi(imsi, imsi_len);
}

/*
 * [Issue #5393]
 *
 * A request that finds the session pool full must be rejected.
 * It must neither leave a UE without a session nor touch other sessions.
 */
static void test_sess_pool_full(abts_case *tc,
        smf_sess_t *(*add)(const char *imsi_bcd, const char *name))
{
    const char *ue1 = "999700000000001";
    const char *ue2 = "999700000000002";
    smf_sess_t *internet = NULL, *ims = NULL;
    ogs_log_level_e level = ogs_log_get_domain_level(__smf_log_domain);

    /* The first UE uses all sessions of the pool. */
    internet = add(ue1, "internet");
    ABTS_PTR_NOTNULL(tc, internet);
    ims = add(ue1, "ims");
    ABTS_PTR_NOTNULL(tc, ims);
    if (!internet || !ims) {
        /* The failure is recorded above. The pool is not full, so stop here. */
        smf_ue_remove_all();
        return;
    }

    /* Both rejections below deliberately log an error. */
    ogs_log_set_domain_level(__smf_log_domain, OGS_LOG_FATAL);

    /* A new UE is rejected, and its context is removed again. */
    ABTS_PTR_EQUAL(tc, NULL, add(ue2, "internet"));
    ABTS_PTR_EQUAL(tc, NULL, find_ue(ue2));

    /* One more APN of the first UE is rejected, but the UE is kept. */
    ABTS_PTR_EQUAL(tc, NULL, add(ue1, "mms"));

    ogs_log_set_domain_level(__smf_log_domain, level);

    /* The sessions of the first UE are not affected. */
    ABTS_PTR_NOTNULL(tc, find_ue(ue1));
    ABTS_PTR_EQUAL(tc, internet, smf_sess_find_by_seid(internet->smf_n4_seid));
    ABTS_PTR_EQUAL(tc, ims, smf_sess_find_by_seid(ims->smf_n4_seid));

    /* The new UE is accepted when sessions are free again. */
    smf_ue_remove_all();
    ABTS_PTR_NOTNULL(tc, add(ue2, "internet"));
    ABTS_PTR_NOTNULL(tc, find_ue(ue2));

    smf_ue_remove_all();
}

static void test_gtp1_sess_pool_full(abts_case *tc, void *data)
{
    test_sess_pool_full(tc, add_by_gtp1);
}

static void test_gtp2_sess_pool_full(abts_case *tc, void *data)
{
    test_sess_pool_full(tc, add_by_gtp2);
}

/* All ports of a GTP-C peer share one metric for each type. */
static void test_gtp_node_metrics(abts_case *tc, void *data)
{
    ogs_gtp_node_t gnode;

    memset(&gnode, 0, sizeof(gnode));
    gnode.addr.sin.sin_family = AF_INET;
    gnode.addr.sin.sin_addr.s_addr = htobe32(0x7f000003);

    gnode.addr.sin.sin_port = htobe16(2123);
    smf_metrics_inst_gtp_node_inc(
            &gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_CREATESESSIONREQ);
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(metrics_hash_gtp_node));

    gnode.addr.sin.sin_port = htobe16(50000);
    smf_metrics_inst_gtp_node_inc(
            &gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_CREATESESSIONREQ);
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(metrics_hash_gtp_node));

    /* Another type and another peer have their own metric. */
    smf_metrics_inst_gtp_node_inc(
            &gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_DELETESESSIONREQ);
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(metrics_hash_gtp_node));

    gnode.addr.sin.sin_addr.s_addr = htobe32(0x7f000004);
    smf_metrics_inst_gtp_node_inc(
            &gnode, SMF_METR_GTP_NODE_CTR_S5C_RX_DELETESESSIONREQ);
    ABTS_INT_EQUAL(tc, 3, ogs_hash_count(metrics_hash_gtp_node));
}

abts_suite *test_smf_context(abts_suite *suite)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__smf_log_domain);

    ogs_runtime_context_init();
    ogs_config()->metrics.max_specs = 512;
    ogs_global_conf()->max.ue = MAX_NUM_OF_TEST_UE;
    ogs_runtime()->pool.nf = 8;
    ogs_runtime()->pool.sess = MAX_NUM_OF_TEST_SESS;
    ogs_runtime()->pool.bearer = 8;

    smf_metrics_init();
    ogs_pfcp_context_init();
    smf_context_init();
    /* smf_context_init() resets the level given on the command line. */
    ogs_log_set_domain_level(__smf_log_domain, level);

    suite = ADD_SUITE(suite)

    abts_run_test(suite, test_gtp1_sess_pool_full, NULL);
    abts_run_test(suite, test_gtp2_sess_pool_full, NULL);
    abts_run_test(suite, test_gtp_node_metrics, NULL);

    smf_context_final();
    ogs_pfcp_context_final();
    smf_metrics_final();
    ogs_runtime_context_final();

    return suite;
}
