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

#include "ogs-pfcp.h"
#include "core/abts.h"

#if HAVE_NETINET_IP_H
#include <netinet/ip.h>
#endif

#if HAVE_NETINET_IP6_H
#include <netinet/ip6.h>
#endif

static void set_pdr_teid(ogs_pfcp_pdr_t *pdr, uint32_t teid)
{
    pdr->f_teid.teid = teid;
    pdr->f_teid_len = sizeof(pdr->f_teid);
}

static void test_clear_since_mark(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_sess_mark_t mark;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    ogs_pfcp_qer_t *qer = NULL;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);

    pdr = ogs_pfcp_pdr_add(&sess);
    far = ogs_pfcp_far_add(&sess);
    urr = ogs_pfcp_urr_add(&sess);
    qer = ogs_pfcp_qer_add(&sess);
    ogs_pfcp_pdr_associate_far(pdr, far);
    ogs_pfcp_pdr_associate_urr(pdr, urr);
    ogs_pfcp_pdr_associate_qer(pdr, qer);
    ogs_pfcp_sess_mark(&sess, &mark);

    ogs_pfcp_pdr_add(&sess);
    ogs_pfcp_far_add(&sess);
    ogs_pfcp_urr_add(&sess);
    ogs_pfcp_qer_add(&sess);
    ogs_pfcp_bar_new(&sess);

    /* Rolling back newly created rules emits expected diagnostics. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ogs_pfcp_sess_clear_since_mark(&sess, &mark);
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);

    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.pdr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.far_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.urr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.qer_list));
    ABTS_PTR_EQUAL(tc, pdr, ogs_list_first(&sess.pdr_list));
    ABTS_PTR_EQUAL(tc, far, ogs_list_first(&sess.far_list));
    ABTS_PTR_EQUAL(tc, urr, ogs_list_first(&sess.urr_list));
    ABTS_PTR_EQUAL(tc, qer, ogs_list_first(&sess.qer_list));
    ABTS_PTR_EQUAL(tc, NULL, sess.bar);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/* A rejected request must not leave an End Marker for the next request. */
static void test_clear_since_mark_far_flags(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_sess_mark_t mark;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL, *new_far = NULL;
    ogs_pfcp_tlv_update_far_t update_far;
    ogs_pfcp_smreq_flags_t flags;
    uint32_t new_far_id;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    pdr = ogs_pfcp_pdr_add(&sess);
    far = ogs_pfcp_far_add(&sess);
    ogs_pfcp_pdr_associate_far(pdr, far);
    far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
    far->outer_header_creation.teid = 0x1234;
    ogs_pfcp_sess_mark(&sess, &mark);

    new_far = ogs_pfcp_far_add(&sess);
    new_far_id = new_far->id;

    memset(&flags, 0, sizeof(flags));
    flags.send_end_marker_packets = 1;
    memset(&update_far, 0, sizeof(update_far));
    update_far.presence = update_far.far_id.presence = 1;
    update_far.far_id.u32 = far->id;
    update_far.update_forwarding_parameters.presence = 1;
    update_far.update_forwarding_parameters.pfcpsmreq_flags.presence = 1;
    update_far.update_forwarding_parameters.pfcpsmreq_flags.u8 = flags.value;
    ABTS_PTR_EQUAL(tc, far, ogs_pfcp_handle_update_far_flags(
                &sess, &update_far, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 1, far->smreq_flags.send_end_marker_packets);

    /* A later Update FAR fails before the normal End Marker/clear pass. */
    update_far.far_id.u32 = 0x100;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_handle_update_far_flags(
                &sess, &update_far, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT, cause);
    ABTS_INT_EQUAL(tc, OGS_PFCP_FAR_ID_TYPE, offending_ie);

    /* Rolling back newly created rules emits expected diagnostics. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ogs_pfcp_sess_clear_since_mark(&sess, &mark);
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);

    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.pdr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.far_list));
    ABTS_PTR_EQUAL(tc, pdr, ogs_list_first(&sess.pdr_list));
    ABTS_PTR_EQUAL(tc, far, pdr->far);
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_far_find(&sess, new_far_id));
    ABTS_INT_EQUAL(tc, OGS_PFCP_APPLY_ACTION_FORW, far->apply_action);
    ABTS_INT_EQUAL(tc, 0x1234, far->outer_header_creation.teid);
    ABTS_INT_EQUAL(tc, 0, far->smreq_flags.value);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_create_rules(abts_case *tc, void *data)
{
    ogs_pfcp_sess_t sess;
    ogs_pfcp_tlv_create_pdr_t create_pdr;
    ogs_pfcp_tlv_create_far_t create_far;
    ogs_pfcp_tlv_create_urr_t create_urr;
    ogs_pfcp_tlv_create_qer_t create_qer;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);

    /* Rules may arrive before any PDR refers to them. */
    memset(&create_far, 0, sizeof(create_far));
    create_far.presence = create_far.far_id.presence = 1;
    create_far.far_id.u32 = 1;
    create_far.apply_action.presence = 1;
    create_far.apply_action.u16 = OGS_PFCP_APPLY_ACTION_FORW;
    create_far.forwarding_parameters.presence = 1;
    create_far.forwarding_parameters.destination_interface.presence = 1;
    create_far.forwarding_parameters.destination_interface.u8 =
        OGS_PFCP_INTERFACE_CORE;
    create_far.forwarding_parameters.destination_interface_type.presence = 1;
    create_far.forwarding_parameters.destination_interface_type.u8 =
        OGS_PFCP_3GPP_INTERFACE_TYPE_N6;
    far = ogs_pfcp_handle_create_far(&sess, &create_far, &cause, &offending_ie);
    ABTS_PTR_NOTNULL(tc, far);
    if (far) {
        ABTS_INT_EQUAL(tc, OGS_PFCP_INTERFACE_CORE, far->dst_if);
        ABTS_TRUE(tc, far->dst_if_type_presence);
        ABTS_INT_EQUAL(tc, OGS_PFCP_3GPP_INTERFACE_TYPE_N6, far->dst_if_type);
    }

    memset(&create_urr, 0, sizeof(create_urr));
    create_urr.presence = create_urr.urr_id.presence = 1;
    create_urr.urr_id.u32 = 1;
    create_urr.measurement_method.presence = 1;
    create_urr.measurement_method.u8 = OGS_PFCP_MEASUREMENT_METHOD_DURATION;
    create_urr.reporting_triggers.presence = 1;
    ABTS_PTR_NOTNULL(tc, ogs_pfcp_handle_create_urr(
                &sess, &create_urr, &cause, &offending_ie));

    memset(&create_qer, 0, sizeof(create_qer));
    create_qer.presence = create_qer.qer_id.presence = 1;
    create_qer.qer_id.u32 = 1;
    create_qer.gate_status.presence = 1;
    ABTS_PTR_NOTNULL(tc, ogs_pfcp_handle_create_qer(
                &sess, &create_qer, &cause, &offending_ie));

    /* If the PDR arrives first, its references must remain valid. */
    memset(&create_pdr, 0, sizeof(create_pdr));
    create_pdr.presence = create_pdr.pdr_id.presence = 1;
    create_pdr.pdr_id.u16 = 1;
    create_pdr.pdi.presence = create_pdr.pdi.source_interface.presence = 1;
    create_pdr.far_id.presence = 1;
    create_pdr.far_id.u32 = create_far.far_id.u32 = 2;
    create_pdr.urr_id[0].presence = 1;
    create_pdr.urr_id[0].u32 = create_urr.urr_id.u32 = 2;
    create_pdr.qer_id.presence = 1;
    create_pdr.qer_id.u32 = create_qer.qer_id.u32 = 2;
    pdr = ogs_pfcp_handle_create_pdr(
            &sess, &create_pdr, NULL, &cause, &offending_ie);
    ABTS_PTR_NOTNULL(tc, pdr);
    if (!pdr)
        goto cleanup;

    ABTS_PTR_NOTNULL(tc, pdr->far);
    ABTS_PTR_NOTNULL(tc, pdr->urr[0]);
    ABTS_PTR_NOTNULL(tc, pdr->qer);
    if (!pdr->far || !pdr->urr[0] || !pdr->qer)
        goto cleanup;

    /* Omitted optional fields must not survive reuse. */
    create_far.apply_action.u16 = OGS_PFCP_APPLY_ACTION_DROP;
    create_far.forwarding_parameters.presence = 0;
    pdr->far->dnn = ogs_strdup("internet");
    pdr->far->dst_if_type_presence = true;
    pdr->far->outer_header_creation_len = 10;
    pdr->urr[0]->vol_quota.flags = 1;
    pdr->urr[0]->time_quota = 60;
    create_urr.time_threshold.presence = 1;
    create_urr.time_threshold.u32 = 30;
    pdr->qer->qfi = 9;
    ABTS_PTR_EQUAL(tc, pdr->far, ogs_pfcp_handle_create_far(
                &sess, &create_far, &cause, &offending_ie));
    ABTS_PTR_EQUAL(tc, pdr->urr[0], ogs_pfcp_handle_create_urr(
                &sess, &create_urr, &cause, &offending_ie));
    ABTS_PTR_EQUAL(tc, pdr->qer, ogs_pfcp_handle_create_qer(
                &sess, &create_qer, &cause, &offending_ie));
    ABTS_PTR_EQUAL(tc, NULL, pdr->far->dnn);
    ABTS_INT_EQUAL(tc, 0, pdr->far->dst_if);
    ABTS_TRUE(tc, !pdr->far->dst_if_type_presence);
    ABTS_INT_EQUAL(tc, 0, pdr->far->outer_header_creation_len);
    ABTS_INT_EQUAL(tc, 0, pdr->urr[0]->vol_quota.flags);
    ABTS_INT_EQUAL(tc, 0, pdr->urr[0]->time_quota);
    ABTS_INT_EQUAL(tc, 30, pdr->urr[0]->time_threshold);
    ABTS_INT_EQUAL(tc, 0, pdr->qer->qfi);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);
    ABTS_INT_EQUAL(tc, 0, offending_ie);

cleanup:
    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_clear_failed_create(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_sess_mark_t mark;
    ogs_pfcp_tlv_create_far_t create_far;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    ogs_pfcp_sess_mark(&sess, &mark);

    memset(&create_far, 0, sizeof(create_far));
    create_far.presence = 1;
    create_far.far_id.presence = 1;
    create_far.far_id.u32 = 0x100;

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_pfcp_handle_create_far(
                &sess, &create_far, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_PTR_NOTNULL(tc, ogs_pfcp_far_find(&sess, create_far.far_id.u32));

    /* Rolling back newly created rules emits expected diagnostics. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ogs_pfcp_sess_clear_since_mark(&sess, &mark);
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_pfcp_far_find(&sess, create_far.far_id.u32));

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_validate_create_rules(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    ogs_pfcp_qer_t *qer = NULL;
    ogs_pfcp_session_modification_request_t req;
    uint8_t rule_type = 0;
    uint32_t rule_id = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    pdr = ogs_pfcp_pdr_add(&sess);
    far = ogs_pfcp_far_add(&sess);
    urr = ogs_pfcp_urr_add(&sess);
    qer = ogs_pfcp_qer_add(&sess);

    memset(&req, 0, sizeof(req));
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));

    req.create_pdr[0].presence = 1;
    req.create_pdr[0].pdr_id.presence = 1;
    req.create_pdr[0].pdr_id.u16 = pdr->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_PDR, rule_type);
    ABTS_INT_EQUAL(tc, pdr->id, rule_id);

    req.create_pdr[0].pdr_id.u16 = 0x1234;
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    req.create_pdr[1] = req.create_pdr[0];
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_PDR, rule_type);
    ABTS_INT_EQUAL(tc, 0x1234, rule_id);

    memset(&req, 0, sizeof(req));
    req.create_far[0].presence = 1;
    req.create_far[0].far_id.presence = 1;
    req.create_far[0].far_id.u32 = far->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_FAR, rule_type);
    ABTS_INT_EQUAL(tc, far->id, rule_id);

    req.create_far[0].far_id.u32 = 0x12345678;
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    req.create_far[1] = req.create_far[0];
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_FAR, rule_type);
    ABTS_INT_EQUAL(tc, 0x12345678, rule_id);

    memset(&req, 0, sizeof(req));
    req.create_urr[0].presence = 1;
    req.create_urr[0].urr_id.presence = 1;
    req.create_urr[0].urr_id.u32 = urr->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_URR, rule_type);
    ABTS_INT_EQUAL(tc, urr->id, rule_id);

    req.create_urr[0].urr_id.u32 = 0x12345678;
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    req.create_urr[1] = req.create_urr[0];
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_URR, rule_type);
    ABTS_INT_EQUAL(tc, 0x12345678, rule_id);

    memset(&req, 0, sizeof(req));
    req.create_qer[0].presence = 1;
    req.create_qer[0].qer_id.presence = 1;
    req.create_qer[0].qer_id.u32 = qer->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_QER, rule_type);
    ABTS_INT_EQUAL(tc, qer->id, rule_id);

    req.create_qer[0].qer_id.u32 = 0x12345678;
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    req.create_qer[1] = req.create_qer[0];
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_RULE_TYPE_QER, rule_type);
    ABTS_INT_EQUAL(tc, 0x12345678, rule_id);

    /* A missing Rule ID is left to the ordinary Create IE validation. */
    req.create_qer[1].qer_id.presence = 0;
    ABTS_TRUE(tc, ogs_pfcp_validate_create_rules(
                &sess, &req, &rule_type, &rule_id));

    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.pdr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.far_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.urr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.qer_list));

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_handle_created_pdrs(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess = { 0 };
    ogs_pfcp_tlv_created_pdr_t created_pdr[OGS_MAX_NUM_OF_PDR] = { 0 };
    ogs_pfcp_f_teid_t f_teid = { 0 };
    ogs_pfcp_pdr_t *first, *second;

    ogs_pfcp_pool_init(&sess);
    first = ogs_pfcp_pdr_add(&sess);
    second = ogs_pfcp_pdr_add(&sess);
    set_pdr_teid(first, 0x1111);
    set_pdr_teid(second, 0x2222);

    f_teid.ipv4 = 1;
    f_teid.teid = htobe32(0x1234);
    f_teid.addr = htobe32(0x0a2d0001);
    created_pdr[0].presence = created_pdr[0].pdr_id.presence = 1;
    created_pdr[0].pdr_id.u16 = first->id;
    created_pdr[0].local_f_teid.presence = 1;
    created_pdr[0].local_f_teid.data = &f_teid;
    created_pdr[0].local_f_teid.len = 9; /* Flags, TEID and IPv4 address */
    created_pdr[1].presence = 1;

    /* A missing ID on the second entry leaves the first PDR untouched. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_MISSING,
            ogs_pfcp_handle_created_pdrs(&sess, created_pdr));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, 0x1111, first->f_teid.teid);
    ABTS_INT_EQUAL(tc, sizeof(first->f_teid), first->f_teid_len);

    /* Only the first entry supplies a new F-TEID. */
    created_pdr[1].pdr_id.presence = 1;
    created_pdr[1].pdr_id.u16 = second->id;
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
            ogs_pfcp_handle_created_pdrs(&sess, created_pdr));
    ABTS_INT_EQUAL(tc, 0x1234, first->f_teid.teid);
    ABTS_TRUE(tc, f_teid.addr == first->f_teid.addr);
    ABTS_INT_EQUAL(tc, 9, first->f_teid_len);
    ABTS_INT_EQUAL(tc, 0x2222, second->f_teid.teid);
    ABTS_INT_EQUAL(tc, sizeof(second->f_teid), second->f_teid_len);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_pdi_f_teid_length(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_tlv_create_pdr_t create_pdr;
    ogs_pfcp_tlv_update_pdr_t update_pdr;
    ogs_pfcp_f_teid_t f_teid;
    ogs_pfcp_pdr_t *pdr = NULL;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);

    memset(&f_teid, 0, sizeof(f_teid));
    f_teid.ipv4 = 1;
    f_teid.teid = htobe32(0x1234);
    f_teid.addr = htobe32(0x0a2d0001);

    /* An F-TEID IE with no value must not be decoded. */
    memset(&create_pdr, 0, sizeof(create_pdr));
    create_pdr.presence = create_pdr.pdr_id.presence = 1;
    create_pdr.pdr_id.u16 = 1;
    create_pdr.far_id.presence = 1;
    create_pdr.far_id.u32 = 1;
    create_pdr.pdi.presence = create_pdr.pdi.source_interface.presence = 1;
    create_pdr.pdi.local_f_teid.presence = 1;
    create_pdr.pdi.local_f_teid.data = &f_teid;
    create_pdr.pdi.local_f_teid.len = 0;

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_handle_create_pdr(
                &sess, &create_pdr, NULL, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_INVALID_LENGTH, cause);
    ABTS_INT_EQUAL(tc, OGS_PFCP_F_TEID_TYPE, offending_ie);
    ABTS_INT_EQUAL(tc, 0, ogs_list_count(&sess.pdr_list));

    /* Flags, TEID and an IPv4 address still decode. */
    cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    offending_ie = 0;
    create_pdr.pdi.local_f_teid.len = 9;
    pdr = ogs_pfcp_handle_create_pdr(
            &sess, &create_pdr, NULL, &cause, &offending_ie);
    ABTS_PTR_NOTNULL(tc, pdr);
    if (!pdr)
        goto cleanup;
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);
    ABTS_INT_EQUAL(tc, 0x1234, pdr->f_teid.teid);

    /* Update PDR reads the same IE and has to reject it the same way. */
    memset(&update_pdr, 0, sizeof(update_pdr));
    update_pdr.presence = update_pdr.pdr_id.presence = 1;
    update_pdr.pdr_id.u16 = pdr->id;
    update_pdr.pdi.presence = update_pdr.pdi.source_interface.presence = 1;
    update_pdr.pdi.local_f_teid.presence = 1;
    update_pdr.pdi.local_f_teid.data = &f_teid;
    update_pdr.pdi.local_f_teid.len = 0;

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_handle_update_pdr(
                OGS_PFCP_OBJ_SESS_TYPE, &sess, &update_pdr,
                &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_INVALID_LENGTH, cause);
    ABTS_INT_EQUAL(tc, OGS_PFCP_F_TEID_TYPE, offending_ie);
    ABTS_INT_EQUAL(tc, 0x1234, pdr->f_teid.teid);

cleanup:
    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_pdr_teid_owner(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess, other_sess;
    ogs_pfcp_pdr_t *first = NULL, *second = NULL, *other = NULL;
    uint32_t teid = 0x1234;

    memset(&sess, 0, sizeof(sess));
    memset(&other_sess, 0, sizeof(other_sess));
    ogs_pfcp_pool_init(&sess);
    ogs_pfcp_pool_init(&other_sess);

    first = ogs_pfcp_pdr_add(&sess);
    second = ogs_pfcp_pdr_add(&sess);
    other = ogs_pfcp_pdr_add(&other_sess);
    set_pdr_teid(first, teid);
    set_pdr_teid(second, teid);
    set_pdr_teid(other, teid);

    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
            ogs_pfcp_object_teid_hash_set(
                OGS_PFCP_OBJ_PDR_TYPE, first));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
            ogs_pfcp_object_teid_hash_set(
                OGS_PFCP_OBJ_PDR_TYPE, second));
    ABTS_TRUE(tc, first->hash.teid.registered);
    ABTS_TRUE(tc, !second->hash.teid.registered);
    ABTS_PTR_EQUAL(tc, first, ogs_pfcp_object_find_by_teid(teid));

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_REJECTED,
            ogs_pfcp_object_teid_hash_set(
                OGS_PFCP_OBJ_PDR_TYPE, other));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_TRUE(tc, !other->hash.teid.registered);

    ogs_pfcp_pdr_remove(first);
    ABTS_TRUE(tc, second->hash.teid.registered);
    ABTS_PTR_EQUAL(tc, second, ogs_pfcp_object_find_by_teid(teid));

    set_pdr_teid(second, teid + 1);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
            ogs_pfcp_object_teid_hash_set(
                OGS_PFCP_OBJ_PDR_TYPE, second));
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_object_find_by_teid(teid));
    ABTS_PTR_EQUAL(tc, second, ogs_pfcp_object_find_by_teid(teid + 1));

    ogs_pfcp_sess_clear(&other_sess);
    ogs_pfcp_sess_clear(&sess);
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_object_find_by_teid(teid));
    ABTS_PTR_EQUAL(tc, NULL, ogs_pfcp_object_find_by_teid(teid + 1));
    ogs_pfcp_pool_final(&other_sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_removed_pdr_owner(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_sess_mark_t mark;
    ogs_pfcp_pdr_t *pdr = NULL, *new_pdr = NULL;
    ogs_pfcp_object_type_e type[] = {
        OGS_PFCP_OBJ_SESS_TYPE,
        OGS_PFCP_OBJ_PDR_TYPE,
    };
    uint32_t teid = 0x2345;
    void *expected = NULL;
    int i;

    for (i = 0; i < OGS_ARRAY_SIZE(type); i++) {
        memset(&sess, 0, sizeof(sess));
        ogs_pfcp_pool_init(&sess);
        pdr = ogs_pfcp_pdr_add(&sess);
        pdr->id = 1;
        set_pdr_teid(pdr, teid + i);
        ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
                ogs_pfcp_object_teid_hash_set(type[i], pdr));
        ogs_pfcp_sess_mark(&sess, &mark);

        new_pdr = ogs_pfcp_pdr_add(&sess);
        new_pdr->id = 2;
        set_pdr_teid(new_pdr, teid + i);
        ogs_pfcp_pdr_remove(pdr);
        ABTS_TRUE(tc, new_pdr->hash.teid.registered);
        expected = type[i] == OGS_PFCP_OBJ_PDR_TYPE ?
            (void *)new_pdr : (void *)&sess;
        ABTS_PTR_EQUAL(tc, expected,
                ogs_pfcp_object_find_by_teid(teid + i));

        /* Rolling back newly created rules emits expected diagnostics. */
        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
        ogs_pfcp_sess_clear_since_mark(&sess, &mark);
        ogs_log_set_domain_level(__ogs_pfcp_domain, level);
        ABTS_PTR_EQUAL(tc, NULL,
                ogs_pfcp_object_find_by_teid(teid + i));
        ogs_pfcp_pool_final(&sess);
    }
}

static void test_far_f_teid_owner(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_sess_mark_t mark;
    ogs_pfcp_far_t *first = NULL, *second = NULL;
    ogs_pfcp_far_hash_f_teid_t key;
    ogs_gtp_node_t gnode;
    int len;

    memset(&sess, 0, sizeof(sess));
    memset(&gnode, 0, sizeof(gnode));
    ogs_pfcp_pool_init(&sess);
    if (*(int *)data == AF_INET) {
        gnode.addr.sin.sin_family = AF_INET;
        gnode.addr.sin.sin_addr.s_addr = htobe32(0x7f000001);
    } else {
        gnode.addr.sin6.sin6_family = AF_INET6;
        gnode.addr.sin6.sin6_addr.s6_addr[15] = 1;
    }

    first = ogs_pfcp_far_add(&sess);
    first->id = 1;
    first->gnode = &gnode;
    first->outer_header_creation.teid = 0x3456;
    ogs_pfcp_far_f_teid_hash_set(first);
    key = first->hash.f_teid.key;
    len = first->hash.f_teid.len;
    ABTS_TRUE(tc, len != 0);
    ogs_pfcp_sess_mark(&sess, &mark);

    second = ogs_pfcp_far_add(&sess);
    second->id = 2;
    second->gnode = &gnode;
    second->outer_header_creation.teid = first->outer_header_creation.teid;
    ogs_pfcp_far_f_teid_hash_set(second);
    ABTS_INT_EQUAL(tc, 0, second->hash.f_teid.len);
    ogs_pfcp_far_f_teid_hash_set(second);
    ABTS_INT_EQUAL(tc, 0, second->hash.f_teid.len);
    ABTS_PTR_EQUAL(tc, first,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &key, len));

    /* Rejection must not erase the marked FAR's Error Indication entry. */
    second->gnode = NULL;
    /* Rolling back newly created rules emits expected diagnostics. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ogs_pfcp_sess_clear_since_mark(&sess, &mark);
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_PTR_EQUAL(tc, first,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &key, len));

    second = ogs_pfcp_far_add(&sess);
    second->gnode = &gnode;
    second->outer_header_creation.teid = first->outer_header_creation.teid;
    ogs_pfcp_far_f_teid_hash_set(second);

    /* Removing the registered FAR ends the mapping; there is no handoff. */
    first->gnode = NULL;
    ogs_pfcp_far_remove(first);
    ABTS_INT_EQUAL(tc, 0, second->hash.f_teid.len);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &key, len));

    second->gnode = NULL;
    ogs_pfcp_far_remove(second);
    ogs_pfcp_pool_final(&sess);
}

static void test_outer_header_creation(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_ip_t ip = {0};
    ogs_pfcp_outer_header_creation_t header = {0}, saved;
    int rv, len = 0, saved_len;

    ip.ipv6 = 1;
    ogs_ipv6addr_from_string(ip.addr6, "2001:db8::1");
    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_pfcp_ip_to_outer_header_creation(&ip, &header, &len));
    ABTS_TRUE(tc, header.gtpu6 && !header.gtpu4);
    ABTS_INT_EQUAL(tc, 0, memcmp(header.addr6, ip.addr6, OGS_IPV6_LEN));
    header.teid = 0x1234;
    saved = header;
    saved_len = len;

    /* A failed update must preserve the existing forwarding tunnel. */
    memset(&ip, 0, sizeof(ip));
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    rv = ogs_pfcp_ip_to_outer_header_creation(&ip, &header, &len);
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);

    ABTS_INT_EQUAL(tc, OGS_ERROR, rv);
    ABTS_INT_EQUAL(tc, saved_len, len);
    ABTS_INT_EQUAL(tc, 0, memcmp(&saved, &header, sizeof(header)));
}

static void test_far_find_by_remote_f_teid(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess = {0};
    ogs_pfcp_far_t *ipv4_far, *dual_stack_far;
    ogs_pfcp_tlv_error_indication_report_t report = {0};
    ogs_pfcp_f_teid_t f_teid = {0};
    ogs_ip_t peer = {0};

    ogs_pfcp_pool_init(&sess);
    ipv4_far = ogs_pfcp_far_add(&sess);
    dual_stack_far = ogs_pfcp_far_add(&sess);

    /* Two peers independently assigned the same TEID. */
    peer.ipv4 = 1;
    peer.addr = htobe32(0xc0000201);
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_pfcp_ip_to_outer_header_creation(&peer,
            &ipv4_far->outer_header_creation,
            &ipv4_far->outer_header_creation_len));
    ipv4_far->outer_header_creation.teid = 0x1234;

    peer.addr = htobe32(0xc0000202);
    peer.ipv6 = 1;
    ogs_ipv6addr_from_string(peer.addr6, "2001:db8::2");
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_pfcp_ip_to_outer_header_creation(&peer,
            &dual_stack_far->outer_header_creation,
            &dual_stack_far->outer_header_creation_len));
    dual_stack_far->outer_header_creation.teid = 0x1234;

    report.presence = report.remote_f_teid.presence = 1;
    report.remote_f_teid.data = &f_teid;
    report.remote_f_teid.len = 5 + OGS_IPV4_LEN;
    f_teid.teid = htobe32(0x1234);
    f_teid.ipv4 = 1;
    f_teid.addr = peer.addr;
    ABTS_PTR_EQUAL(tc, dual_stack_far,
            ogs_pfcp_far_find_by_pfcp_session_report(&sess, &report));

    report.remote_f_teid.len = 5 + OGS_IPV6_LEN;
    f_teid.ipv4 = 0;
    f_teid.ipv6 = 1;
    memcpy(f_teid.addr6, peer.addr6, OGS_IPV6_LEN);
    ABTS_PTR_EQUAL(tc, dual_stack_far,
            ogs_pfcp_far_find_by_pfcp_session_report(&sess, &report));

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    f_teid.teid = htobe32(0x1235);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_pfcp_far_find_by_pfcp_session_report(&sess, &report));
    f_teid.teid = htobe32(0x1234);
    f_teid.addr6[15]++;
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_pfcp_far_find_by_pfcp_session_report(&sess, &report));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

static void test_far_rekey_collision(abts_case *tc, void *data)
{
    ogs_pfcp_sess_t sess, other_sess;
    ogs_pfcp_far_t *far = NULL, *other = NULL;
    ogs_pfcp_far_hash_f_teid_t old_key, new_key;
    ogs_gtp_node_t gnode;
    int len;

    memset(&sess, 0, sizeof(sess));
    memset(&other_sess, 0, sizeof(other_sess));
    memset(&gnode, 0, sizeof(gnode));
    ogs_pfcp_pool_init(&sess);
    ogs_pfcp_pool_init(&other_sess);
    gnode.addr.sin.sin_family = AF_INET;
    gnode.addr.sin.sin_addr.s_addr = htobe32(0x7f000001);

    far = ogs_pfcp_far_add(&sess);
    other = ogs_pfcp_far_add(&other_sess);
    far->gnode = other->gnode = &gnode;
    far->outer_header_creation.teid = 0x4567;
    other->outer_header_creation.teid = 0x4568;
    ogs_pfcp_far_f_teid_hash_set(far);
    ogs_pfcp_far_f_teid_hash_set(other);
    old_key = far->hash.f_teid.key;
    new_key = other->hash.f_teid.key;
    len = far->hash.f_teid.len;

    /* A collision at the new tunnel must still release the old mapping. */
    far->outer_header_creation.teid = other->outer_header_creation.teid;
    ogs_pfcp_far_f_teid_hash_set(far);
    ABTS_INT_EQUAL(tc, 0, far->hash.f_teid.len);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &old_key, len));
    ABTS_PTR_EQUAL(tc, other,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &new_key, len));

    far->gnode = NULL;
    ogs_pfcp_far_remove(far);
    ABTS_PTR_EQUAL(tc, other,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &new_key, len));
    other->gnode = NULL;
    ogs_pfcp_far_remove(other);
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_hash_get(ogs_pfcp_self()->far_f_teid_hash, &new_key, len));
    ogs_pfcp_pool_final(&sess);
    ogs_pfcp_pool_final(&other_sess);
}

static void test_remove_referenced_rules(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_pfcp_sess_t sess;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    ogs_pfcp_qer_t *qer = NULL;
    ogs_pfcp_tlv_remove_pdr_t remove_pdr;
    ogs_pfcp_tlv_remove_far_t remove_far;
    ogs_pfcp_tlv_remove_urr_t remove_urr;
    ogs_pfcp_tlv_remove_qer_t remove_qer;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;
    int i;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    pdr = ogs_pfcp_pdr_add(&sess);
    far = ogs_pfcp_far_add(&sess);
    urr = ogs_pfcp_urr_add(&sess);
    qer = ogs_pfcp_qer_add(&sess);
    ogs_pfcp_pdr_associate_far(pdr, far);
    ogs_pfcp_pdr_associate_urr(pdr, urr);
    ogs_pfcp_pdr_associate_qer(pdr, qer);

    memset(&remove_far, 0, sizeof(remove_far));
    remove_far.presence = remove_far.far_id.presence = 1;
    remove_far.far_id.u32 = far->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_handle_remove_far(
                &sess, &remove_far, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_REJECTED, cause);
    ABTS_INT_EQUAL(tc, 0, offending_ie);

    cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    memset(&remove_urr, 0, sizeof(remove_urr));
    remove_urr.presence = remove_urr.urr_id.presence = 1;
    remove_urr.urr_id.u32 = urr->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_handle_remove_urr(
                &sess, &remove_urr, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_REJECTED, cause);
    ABTS_INT_EQUAL(tc, 0, offending_ie);

    cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    memset(&remove_qer, 0, sizeof(remove_qer));
    remove_qer.presence = remove_qer.qer_id.presence = 1;
    remove_qer.qer_id.u32 = qer->id;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_handle_remove_qer(
                &sess, &remove_qer, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_REJECTED, cause);
    ABTS_INT_EQUAL(tc, 0, offending_ie);

    memset(&remove_pdr, 0, sizeof(remove_pdr));
    remove_pdr.presence = remove_pdr.pdr_id.presence = 1;
    remove_pdr.pdr_id.u16 = pdr->id;
    cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;

    /* Removing an already absent rule must allow processing to continue. */
    for (i = 0; i < 2; i++) {
        /* Only the repeated requests are expected to log warnings. */
        if (i && level >= OGS_LOG_WARN && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_ERROR);
        ABTS_TRUE(tc, ogs_pfcp_handle_remove_pdr(
                    &sess, &remove_pdr, &cause, &offending_ie));
        ABTS_TRUE(tc, ogs_pfcp_handle_remove_far(
                    &sess, &remove_far, &cause, &offending_ie));
        ABTS_TRUE(tc, ogs_pfcp_handle_remove_urr(
                    &sess, &remove_urr, &cause, &offending_ie));
        ABTS_TRUE(tc, ogs_pfcp_handle_remove_qer(
                    &sess, &remove_qer, &cause, &offending_ie));
        ogs_log_set_domain_level(__ogs_pfcp_domain, level);
        ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);
        ABTS_INT_EQUAL(tc, 0, offending_ie);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&sess.pdr_list));
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&sess.far_list));
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&sess.urr_list));
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&sess.qer_list));
    }

    /* A missing mandatory ID must still fail. */
    remove_pdr.pdr_id.presence = 0;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_pfcp_handle_remove_pdr(
                &sess, &remove_pdr, &cause, &offending_ie));
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_MISSING, cause);
    ABTS_INT_EQUAL(tc, OGS_PFCP_PDR_ID_TYPE, offending_ie);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/*
 * TS 29.244 5.6.3: A URR ID or QER ID with length 0 in Update PDR removes the
 * association with this PDR only. The other changes in the same request must
 * still be decoded.
 */
static void test_update_pdr_null_length(abts_case *tc, void *data)
{
    static const uint8_t encoded[] = {
        0, OGS_PFCP_UPDATE_PDR_TYPE, 0, 14,
            0, OGS_PFCP_PDR_ID_TYPE, 0, 2, 0, 1,
            0, OGS_PFCP_URR_ID_TYPE, 0, 0,
            0, OGS_PFCP_QER_ID_TYPE, 0, 0,
        0, OGS_PFCP_UPDATE_FAR_TYPE, 0, 8,
            0, OGS_PFCP_FAR_ID_TYPE, 0, 4, 0, 0, 0, 2,
    };
    ogs_pfcp_session_modification_request_t *req = NULL;
    ogs_pfcp_tlv_update_pdr_t update_pdr;
    ogs_pfcp_sess_t sess;
    ogs_pfcp_pdr_t *pdr = NULL, *other_pdr = NULL;
    ogs_pfcp_urr_t *urr1 = NULL, *urr2 = NULL;
    ogs_pfcp_qer_t *qer = NULL;
    ogs_pkbuf_t *pkbuf = NULL;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    pkbuf = ogs_pkbuf_alloc(NULL, sizeof(encoded));
    ogs_assert(pkbuf);
    ogs_pkbuf_put_data(pkbuf, encoded, sizeof(encoded));

    /* The decoded message is too large for the stack. */
    req = ogs_calloc(1, sizeof(*req));
    ogs_assert(req);
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_tlv_parse_msg(req,
                &ogs_pfcp_msg_desc_pfcp_session_modification_request,
                pkbuf, OGS_TLV_MODE_T2_L2));
    ogs_pkbuf_free(pkbuf);

    ABTS_INT_EQUAL(tc, 1, req->update_pdr[0].urr_id.presence);
    ABTS_TRUE(tc, req->update_pdr[0].urr_id.null_length);
    ABTS_INT_EQUAL(tc, 1, req->update_pdr[0].qer_id.presence);
    ABTS_TRUE(tc, req->update_pdr[0].qer_id.null_length);
    ABTS_INT_EQUAL(tc, 1, req->update_far[0].presence);
    ABTS_INT_EQUAL(tc, 2, req->update_far[0].far_id.u32);
    ogs_free(req);

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    pdr = ogs_pfcp_pdr_add(&sess);
    other_pdr = ogs_pfcp_pdr_add(&sess);
    urr1 = ogs_pfcp_urr_add(&sess);
    urr2 = ogs_pfcp_urr_add(&sess);
    qer = ogs_pfcp_qer_add(&sess);
    ogs_pfcp_pdr_associate_urr(pdr, urr1);
    ogs_pfcp_pdr_associate_urr(pdr, urr2);
    ogs_pfcp_pdr_associate_qer(pdr, qer);
    ogs_pfcp_pdr_associate_urr(other_pdr, urr1);
    ogs_pfcp_pdr_associate_qer(other_pdr, qer);

    /* Without these IEs, the associations are kept. */
    memset(&update_pdr, 0, sizeof(update_pdr));
    update_pdr.presence = update_pdr.pdr_id.presence = 1;
    update_pdr.pdr_id.u16 = pdr->id;
    ABTS_PTR_EQUAL(tc, pdr, ogs_pfcp_handle_update_pdr(OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 2, pdr->num_of_urr);
    ABTS_PTR_EQUAL(tc, qer, pdr->qer);

    /* One URR ID with length 0 removes all URRs, but not the QER. */
    update_pdr.urr_id.presence = 1;
    update_pdr.urr_id.null_length = true;
    ABTS_PTR_EQUAL(tc, pdr, ogs_pfcp_handle_update_pdr(OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 0, pdr->num_of_urr);
    ABTS_PTR_EQUAL(tc, qer, pdr->qer);

    memset(&update_pdr.urr_id, 0, sizeof(update_pdr.urr_id));
    update_pdr.qer_id.presence = 1;
    update_pdr.qer_id.null_length = true;
    ABTS_PTR_EQUAL(tc, pdr, ogs_pfcp_handle_update_pdr(OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_PTR_EQUAL(tc, NULL, pdr->qer);

    /* The rules and their associations with the other PDR are kept. */
    ABTS_INT_EQUAL(tc, 1, other_pdr->num_of_urr);
    ABTS_PTR_EQUAL(tc, urr1, other_pdr->urr[0]);
    ABTS_PTR_EQUAL(tc, qer, other_pdr->qer);
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&sess.urr_list));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&sess.qer_list));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/*
 * TS 29.244 5.2.1: The packet lookup starts with the PDR of the highest
 * precedence, which has the lowest value. Update PDR can change this order.
 */
static void test_update_pdr_precedence(abts_case *tc, void *data)
{
    ogs_pfcp_tlv_update_pdr_t update_pdr;
    ogs_pfcp_sess_t sess;
    ogs_pfcp_pdr_t *pdr1 = NULL, *pdr2 = NULL;
    uint8_t cause = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie = 0;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);
    pdr1 = ogs_pfcp_pdr_add(&sess);
    pdr2 = ogs_pfcp_pdr_add(&sess);
    ogs_pfcp_pdr_reorder_by_precedence(pdr1, 200);
    ogs_pfcp_pdr_reorder_by_precedence(pdr2, 300);
    ABTS_PTR_EQUAL(tc, pdr1, ogs_list_first(&sess.pdr_list));

    /* Without this IE, the order is kept. */
    memset(&update_pdr, 0, sizeof(update_pdr));
    update_pdr.presence = update_pdr.pdr_id.presence = 1;
    update_pdr.pdr_id.u16 = pdr2->id;
    ABTS_PTR_EQUAL(tc, pdr2, ogs_pfcp_handle_update_pdr(
                OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 300, pdr2->precedence);
    ABTS_PTR_EQUAL(tc, pdr1, ogs_list_first(&sess.pdr_list));

    update_pdr.precedence.presence = 1;
    update_pdr.precedence.u32 = 50;
    ABTS_PTR_EQUAL(tc, pdr2, ogs_pfcp_handle_update_pdr(
                OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 50, pdr2->precedence);
    ABTS_PTR_EQUAL(tc, pdr2, ogs_list_first(&sess.pdr_list));
    ABTS_PTR_EQUAL(tc, pdr1, ogs_list_next(pdr2));

    /* The same value again keeps the order of PDRs with equal precedence. */
    ogs_pfcp_pdr_reorder_by_precedence(pdr1, 50);
    ABTS_PTR_EQUAL(tc, pdr2, ogs_list_first(&sess.pdr_list));
    ABTS_PTR_EQUAL(tc, pdr2, ogs_pfcp_handle_update_pdr(
                OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_PTR_EQUAL(tc, pdr2, ogs_list_first(&sess.pdr_list));
    ABTS_PTR_EQUAL(tc, pdr1, ogs_list_next(pdr2));

    /* The value 0 is the highest precedence, not a missing IE. */
    update_pdr.pdr_id.u16 = pdr1->id;
    update_pdr.precedence.u32 = 0;
    ABTS_PTR_EQUAL(tc, pdr1, ogs_pfcp_handle_update_pdr(
                OGS_PFCP_OBJ_SESS_TYPE,
                &sess, &update_pdr, &cause, &offending_ie));
    ABTS_INT_EQUAL(tc, 0, pdr1->precedence);
    ABTS_PTR_EQUAL(tc, pdr1, ogs_list_first(&sess.pdr_list));

    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&sess.pdr_list));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/* TS 29.244 8.2.31: DROBU drops the packets of every FAR in the session. */
static void test_drop_buffered_gtpu(abts_case *tc, void *data)
{
    ogs_pfcp_sess_t sess;
    ogs_pfcp_far_t *far[2];
    int i, j;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);

    for (i = 0; i < OGS_ARRAY_SIZE(far); i++) {
        far[i] = ogs_pfcp_far_add(&sess);
        for (j = 0; j < 3; j++) {
            far[i]->buffered_gtpu[j] = ogs_pkbuf_alloc(NULL, 1);
            ogs_assert(far[i]->buffered_gtpu[j]);
            far[i]->num_of_buffered_gtpu++;
        }
    }

    ogs_pfcp_drop_buffered_gtpu(&sess);

    /* The FARs stay in the session, and can buffer again. */
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&sess.far_list));
    for (i = 0; i < OGS_ARRAY_SIZE(far); i++)
        ABTS_INT_EQUAL(tc, 0, far[i]->num_of_buffered_gtpu);

    /* Without buffered packets, there is nothing to free. */
    ogs_pfcp_drop_buffered_gtpu(&sess);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/*
 * A Response goes to the port from which the Request came. The same Sequence
 * Number from another port is a new Request (TS 29.244 4.2.3 and 6.4).
 *
 * Our own Request goes to the port in the configuration file, or to 8805
 * (TS 29.244 4.2.2).
 */
static void test_xact_peer_addr(abts_case *tc, void *data)
{
    ogs_timer_mgr_t *saved_timer_mgr = ogs_runtime()->timer_mgr;
    uint64_t saved_pool_xact = ogs_runtime()->pool.xact;
    uint32_t saved_pfcp_port = ogs_pfcp_self()->pfcp_port;
    ogs_time_t saved_duration =
        ogs_local_conf()->time.message.pfcp.t1_holding_duration;
    ogs_sockaddr_t *addr = NULL, from[2];
    ogs_pfcp_node_t *node = NULL;
    ogs_pfcp_xact_t *xact[2] = { NULL, NULL }, *duplicated = NULL;
    ogs_pfcp_xact_t *request = NULL;
    ogs_pfcp_node_id_t node_id;
    const char *peer_ip[2] = { "127.0.0.1", "127.0.0.2" };
    char buf[OGS_ADDRSTRLEN];
    ogs_pfcp_header_t h;
    int i;

    ogs_runtime()->pool.xact = 8;
    /* Our own port is not the port of the peer. */
    ogs_pfcp_self()->pfcp_port = 9001;
    ogs_runtime()->timer_mgr = ogs_timer_mgr_create(32);
    ogs_assert(ogs_runtime()->timer_mgr);
    ogs_local_conf()->time.message.pfcp.t1_holding_duration =
        ogs_time_from_sec(10);
    ogs_pfcp_xact_init();

    ogs_assert(OGS_OK == ogs_getaddrinfo(
                &addr, AF_INET, "127.0.0.1", OGS_PFCP_UDP_PORT, 0));
    node = ogs_pfcp_node_new(addr);
    ogs_assert(node);

    memset(&h, 0, sizeof(h));
    h.type = OGS_PFCP_SESSION_DELETION_REQUEST_TYPE;
    h.sqn = OGS_PFCP_XID_TO_SQN(100);

    for (i = 0; i < OGS_ARRAY_SIZE(from); i++) {
        memcpy(&from[i], addr, sizeof(from[i]));
        from[i].next = NULL;
        from[i].hostname = NULL;
        from[i].ogs_sin_port = htobe16(i == 0 ? 56844 : OGS_PFCP_UDP_PORT);

        ABTS_INT_EQUAL(tc, OGS_OK,
                ogs_pfcp_xact_receive(node, &h, &from[i], &xact[i]));
        ABTS_PTR_NOTNULL(tc, xact[i]);
    }

    /* Each transaction keeps the port to which its response is sent. */
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&node->remote_list));
    for (i = 0; i < OGS_ARRAY_SIZE(from); i++) {
        if (xact[i])
            ABTS_TRUE(tc,
                ogs_sockaddr_is_equal(&xact[i]->peer_addr, &from[i]));

        ABTS_INT_EQUAL(tc, OGS_RETRY,
                ogs_pfcp_xact_receive(node, &h, &from[i], &duplicated));
        ABTS_PTR_EQUAL(tc, NULL, duplicated);
    }
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&node->remote_list));

    ogs_pfcp_node_free(node);

    /*
     * The peer is not in the configuration file, and it has two addresses.
     * Both were learned with port 56844. Our Requests take turns between the
     * addresses, but they always go to port 8805.
     */
    node = ogs_pfcp_node_new(NULL);
    ogs_assert(node);
    for (i = 0; i < OGS_ARRAY_SIZE(peer_ip); i++) {
        addr = NULL;
        ogs_assert(OGS_OK == ogs_getaddrinfo(
                    &addr, AF_INET, peer_ip[i], 56844, 0));
        ABTS_INT_EQUAL(tc, OGS_OK, ogs_pfcp_node_merge(node, NULL, addr));
        ogs_freeaddrinfo(addr);
    }
    for (i = 0; i < 3; i++) {
        request = ogs_pfcp_xact_local_create(node, NULL, NULL);
        ABTS_PTR_NOTNULL(tc, request);
        if (request) {
            ABTS_STR_EQUAL(tc, peer_ip[i % 2],
                    OGS_ADDR(&request->peer_addr, buf));
            ABTS_INT_EQUAL(tc, OGS_PFCP_UDP_PORT,
                    OGS_PORT(&request->peer_addr));
        }
    }
    ogs_pfcp_node_free(node);

    /*
     * The peer is in the configuration file with port 9000. The Node ID adds
     * the same address with port 8805, but our Requests still go to 9000.
     */
    addr = NULL;
    ogs_assert(OGS_OK == ogs_getaddrinfo(
                &addr, AF_INET, peer_ip[0], 9000, 0));
    node = ogs_pfcp_node_new(addr);
    ogs_assert(node);

    memset(&node_id, 0, sizeof(node_id));
    node_id.type = OGS_PFCP_NODE_ID_IPV4;
    node_id.addr = addr->sin.sin_addr.s_addr;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_pfcp_node_merge(node, &node_id, addr));
    for (i = 0; i < 2; i++) {
        request = ogs_pfcp_xact_local_create(node, NULL, NULL);
        ABTS_PTR_NOTNULL(tc, request);
        if (request)
            ABTS_INT_EQUAL(tc, 9000, OGS_PORT(&request->peer_addr));
    }

    ogs_pfcp_node_free(node);
    ogs_pfcp_xact_final();

    ogs_timer_mgr_destroy(ogs_runtime()->timer_mgr);
    ogs_runtime()->timer_mgr = saved_timer_mgr;
    ogs_runtime()->pool.xact = saved_pool_xact;
    ogs_pfcp_self()->pfcp_port = saved_pfcp_port;
    ogs_local_conf()->time.message.pfcp.t1_holding_duration = saved_duration;
}

static void test_find_by_packet_address_family(abts_case *tc, void *data)
{
    ogs_pfcp_sess_t sess;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_rule_t *rule = NULL;
    ogs_pkbuf_t *pkbuf = NULL;
    struct ip *ip4 = NULL;
    struct ip6_hdr *ip6 = NULL;
    uint8_t *p = NULL;

    memset(&sess, 0, sizeof(sess));
    ogs_pfcp_pool_init(&sess);

    pdr = ogs_pfcp_pdr_add(&sess);

    /*
     * The RS rule the SMF installs for every 5G session
     * (src/smf/npcf-handler.c): "permit out 58 from ff02::2/128 to assigned"
     */
    rule = ogs_pfcp_rule_add(pdr);
    rule->ipfw.proto = 58;
    rule->ipfw.ipv6_src = 1;
    /* ff02::2 in address order, as ogs-ipfw.c copies it */
    ((uint8_t *)&rule->ipfw.ip.src.addr[0])[0] = 0xff;
    ((uint8_t *)&rule->ipfw.ip.src.addr[0])[1] = 0x02;
    ((uint8_t *)&rule->ipfw.ip.src.addr[3])[3] = 0x02;
    rule->ipfw.ip.src.mask[0] = 0xffffffff;
    rule->ipfw.ip.src.mask[1] = 0xffffffff;
    rule->ipfw.ip.src.mask[2] = 0xffffffff;
    rule->ipfw.ip.src.mask[3] = 0xffffffff;

    /* An IPv4 packet whose first four source bytes equal ff02::2's must not match.
       ip_src.s_addr is already in network order, so the bytes are what is compared. */
    pkbuf = ogs_pkbuf_alloc(NULL, 20 + 8);
    ogs_assert(pkbuf);
    pkbuf->len = 20 + 8;
    ip4 = (struct ip *)pkbuf->data;
    memset(ip4, 0, 20 + 8);
    ip4->ip_v = 4;
    ip4->ip_hl = 5;
    ip4->ip_p = 58;
    ip4->ip_len = htons(20 + 8);
    ((uint8_t *)&ip4->ip_src.s_addr)[0] = 0xff;  /* 255.2.0.0 */
    ((uint8_t *)&ip4->ip_src.s_addr)[1] = 0x02;
    ((uint8_t *)&ip4->ip_dst.s_addr)[0] = 0x0a;
    ((uint8_t *)&ip4->ip_dst.s_addr)[1] = 0x2d;

    ABTS_PTR_EQUAL(tc,
            NULL, ogs_pfcp_pdr_rule_find_by_packet(pdr, pkbuf));
    ogs_pkbuf_free(pkbuf);

    /* An IPv6 packet from ff02::2 must match */
    pkbuf = ogs_pkbuf_alloc(NULL, 40 + 8);
    ogs_assert(pkbuf);
    pkbuf->len = 40 + 8;
    ip6 = (struct ip6_hdr *)pkbuf->data;
    memset(ip6, 0, 40 + 8);
    ip6->ip6_vfc = 0x60;
    ip6->ip6_nxt = 58;
    ip6->ip6_plen = htons(8);
    p = (uint8_t *)&ip6->ip6_src;
    p[0] = 0xff; p[1] = 0x02; p[15] = 0x02;

    ABTS_PTR_EQUAL(tc,
            rule, ogs_pfcp_pdr_rule_find_by_packet(pdr, pkbuf));
    ogs_pkbuf_free(pkbuf);

    ogs_pfcp_sess_clear(&sess);
    ogs_pfcp_pool_final(&sess);
}

/*
 * TS 29.244 8.2.37: the F-SEID IE carries the flags octet, the 8-octet
 * SEID and the addresses its own V4/V6 flags announce. A shorter IE must
 * be refused rather than read past its value, and the SEID must be
 * byte-swapped in the decoded copy, not in the message buffer.
 */
static void test_parse_f_seid(abts_case *tc, void *data)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    static const int short_len[] = { 0, 1, 8, 9, 12, 24, 28 };
    static const uint8_t tail[8] = {
        0xde, 0xad, 0xbe, 0xef, 0xde, 0xad, 0xbe, 0xef };
    ogs_pfcp_f_seid_t wire, f_seid;
    ogs_tlv_octet_t octet;
    uint8_t buf[sizeof(wire) + sizeof(tail)];
    size_t i;

    memset(&wire, 0, sizeof(wire));
    wire.ipv4 = 1;
    wire.ipv6 = 1;
    wire.seid = htobe64(0x0102030405060708ULL);
    wire.both.addr = htobe32(0x0a2d0001);
    wire.both.addr6[15] = 1;

    memset(&octet, 0, sizeof(octet));
    octet.presence = 1;
    octet.data = buf;

    /*
     * Each IE is followed by the octets of the IE that comes after it in
     * the same message buffer, which must come back unchanged.
     */
    for (i = 0; i < OGS_ARRAY_SIZE(short_len); i++) {
        memset(buf, 0, sizeof(buf));
        memcpy(buf, &wire, short_len[i]);
        memcpy(buf + short_len[i], tail, sizeof(tail));
        octet.len = short_len[i];

        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
        ABTS_INT_EQUAL(tc, 0, ogs_pfcp_parse_f_seid(&f_seid, &octet));
        ogs_log_set_domain_level(__ogs_pfcp_domain, level);
        ABTS_INT_EQUAL(tc, 0,
                memcmp(buf + short_len[i], tail, sizeof(tail)));
    }

    /* IPv4 only */
    memset(&wire, 0, sizeof(wire));
    wire.ipv4 = 1;
    wire.seid = htobe64(0x0102030405060708ULL);
    wire.addr = htobe32(0x0a2d0001);
    memset(buf, 0, sizeof(buf));
    memcpy(buf, &wire, 13);
    memcpy(buf + 13, tail, sizeof(tail));
    octet.len = 13;
    ABTS_INT_EQUAL(tc, 13, ogs_pfcp_parse_f_seid(&f_seid, &octet));
    ABTS_TRUE(tc, f_seid.seid == 0x0102030405060708ULL);
    ABTS_INT_EQUAL(tc, 1, f_seid.ipv4);
    ABTS_INT_EQUAL(tc, 0, f_seid.ipv6);
    ABTS_TRUE(tc, f_seid.addr == htobe32(0x0a2d0001));
    ABTS_INT_EQUAL(tc, 0, memcmp(buf, &wire, 13));
    ABTS_INT_EQUAL(tc, 0, memcmp(buf + 13, tail, sizeof(tail)));

    /* IPv4 and IPv6 */
    memset(&wire, 0, sizeof(wire));
    wire.ipv4 = 1;
    wire.ipv6 = 1;
    wire.seid = htobe64(0x1122334455667788ULL);
    wire.both.addr = htobe32(0x0a2d0002);
    wire.both.addr6[15] = 1;
    memset(buf, 0, sizeof(buf));
    memcpy(buf, &wire, 29);
    memcpy(buf + 29, tail, sizeof(buf) - 29);
    octet.len = 29;
    ABTS_INT_EQUAL(tc, 29, ogs_pfcp_parse_f_seid(&f_seid, &octet));
    ABTS_TRUE(tc, f_seid.seid == 0x1122334455667788ULL);
    ABTS_TRUE(tc, f_seid.both.addr == htobe32(0x0a2d0002));
    ABTS_INT_EQUAL(tc, 1, f_seid.both.addr6[15]);
    ABTS_INT_EQUAL(tc, 0, memcmp(buf, &wire, 29));
}

/* The order of the entries shall not change the selected address. */
static void test_find_gtpu_resource(abts_case *tc, void *data)
{
#define ACCESS  OGS_PFCP_INTERFACE_ACCESS
#define CORE    OGS_PFCP_INTERFACE_CORE
#define CP      OGS_PFCP_INTERFACE_CP_FUNCTION
#define N3      OGS_PFCP_3GPP_INTERFACE_TYPE_N3_3GPP_ACCESS
#define N9      OGS_PFCP_3GPP_INTERFACE_TYPE_N9_FOR_ROAMING
    enum { ANY, N3_ONLY, N9_ONLY, N3_IMS, N9_IMS, IPV6, MAX_ENTRY };
    ogs_gtpu_resource_t entry[MAX_ENTRY];
    struct {
        int entry[3];       /* -1 : End of the list */
        const char *dnn;
        ogs_pfcp_interface_t interface;
        ogs_pfcp_3gpp_interface_type_t type;
        bool ipv4, ipv6;
        int expected;       /* -1 : Not found */
    } t[] = {
        /* Without `interface`, the address is used for both N3 and N9 */
        { { ANY, -1 }, "internet", ACCESS, N3, 1, 1, ANY },
        { { ANY, -1 }, "internet", CORE, N9, 1, 1, ANY },
        { { ANY, N9_ONLY, -1 }, "internet", ACCESS, N3, 1, 1, ANY },
        { { ANY, N9_ONLY, -1 }, "internet", CORE, N9, 1, 1, N9_ONLY },

        /* N9 is Core in the visited UPF, and Access in the home UPF */
        { { N3_ONLY, N9_ONLY, -1 }, "internet", ACCESS, N3, 1, 1, N3_ONLY },
        { { N3_ONLY, N9_ONLY, -1 }, "internet", CORE, N9, 1, 1, N9_ONLY },
        { { N3_ONLY, N9_ONLY, -1 }, "internet", ACCESS, N9, 1, 1, N9_ONLY },
        /* The interface type is optional */
        { { N3_ONLY, N9_ONLY, -1 }, "internet", ACCESS, 0, 1, 1, N3_ONLY },
        { { N3_ONLY, N9_ONLY, -1 }, "internet", CORE, 0, 1, 1, N9_ONLY },

        /* DNN */
        { { N3_ONLY, N3_IMS, N9_ONLY }, "IMS", ACCESS, N3, 1, 1, N3_IMS },
        { { N3_ONLY, N3_IMS, N9_ONLY }, "internet", ACCESS, N3, 1, 1,
            N3_ONLY },
        { { N3_ONLY, N3_IMS, N9_ONLY }, "ims", CORE, N9, 1, 1, N9_ONLY },

        /* Do not use an address of another interface or DNN */
        { { N3_ONLY, N9_IMS, -1 }, "internet", CORE, N9, 1, 1, -1 },
        { { N9_ONLY, -1 }, "internet", ACCESS, N3, 1, 1, -1 },

        /* Without a DNN, prefer the address for all DNNs */
        { { N9_IMS, N9_ONLY, -1 }, NULL, CORE, N9, 1, 1, N9_ONLY },
        { { N3_IMS, N3_ONLY, -1 }, NULL, CP, 0, 1, 1, N3_ONLY },
        { { ANY, N9_IMS, -1 }, NULL, CORE, N9, 1, 1, ANY },
        { { ANY, N3_IMS, -1 }, NULL, CP, 0, 1, 1, ANY },
        { { ANY, N9_IMS, -1 }, "ims", CORE, N9, 1, 1, N9_IMS },

        /* The tunnel to the SMF has no DNN */
        { { N3_ONLY, N9_ONLY, -1 }, NULL, CP, 0, 1, 1, N3_ONLY },
        { { N3_IMS, N9_ONLY, -1 }, NULL, CP, 0, 1, 1, N3_IMS },
        { { N9_ONLY, -1 }, NULL, CP, 0, 1, 1, N9_ONLY },

        /* IPv4 and IPv6 addresses in different entries */
        { { ANY, IPV6, -1 }, "internet", ACCESS, N3, 1, 0, ANY },
        { { ANY, IPV6, -1 }, "internet", ACCESS, N3, 0, 1, IPV6 },
        { { ANY, -1 }, "internet", ACCESS, N3, 0, 1, -1 },
    };
    size_t i;
    int j, reverse;

    memset(entry, 0, sizeof(entry));
    for (i = 0; i < MAX_ENTRY; i++)
        entry[i].info.v4 = 1;
    entry[N3_ONLY].interface = OGS_GTPU_INTERFACE_N3_S1U;
    entry[N9_ONLY].interface = OGS_GTPU_INTERFACE_N9_S5U;
    entry[N3_IMS].interface = OGS_GTPU_INTERFACE_N3_S1U;
    ogs_cpystrn(entry[N3_IMS].dnn, "ims", sizeof(entry[N3_IMS].dnn));
    entry[N9_IMS].interface = OGS_GTPU_INTERFACE_N9_S5U;
    ogs_cpystrn(entry[N9_IMS].dnn, "ims", sizeof(entry[N9_IMS].dnn));
    entry[IPV6].info.v4 = 0;
    entry[IPV6].info.v6 = 1;

    for (i = 0; i < OGS_ARRAY_SIZE(t); i++) {
        for (reverse = 0; reverse < 2; reverse++) {
            ogs_gtpu_resource_t *found = NULL;
            ogs_list_t list;

            ogs_list_init(&list);
            for (j = 0; j < 3 && t[i].entry[j] >= 0; j++) {
                if (reverse)
                    ogs_list_prepend(&list, &entry[t[i].entry[j]]);
                else
                    ogs_list_add(&list, &entry[t[i].entry[j]]);
            }

            found = ogs_pfcp_find_gtpu_resource(&list, t[i].dnn,
                    t[i].interface, t[i].type, t[i].ipv4, t[i].ipv6);
            ABTS_INT_EQUAL(tc, t[i].expected, found ? found - entry : -1);
        }
    }
#undef ACCESS
#undef CORE
#undef CP
#undef N3
#undef N9
}

abts_suite *test_pfcp_rule(abts_suite *suite)
{
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    int family[] = { AF_INET, AF_INET6 };
    size_t i;

    ogs_runtime_context_init();
    ogs_runtime()->pool.nf = 8;
    ogs_runtime()->pool.sess = 8;
    ogs_pfcp_context_init();
    /* Context initialization must preserve the configured test log level. */
    ogs_log_set_domain_level(__ogs_pfcp_domain, level);

    suite = ADD_SUITE(suite)

    abts_run_test(suite, test_clear_since_mark, NULL);
    abts_run_test(suite, test_clear_since_mark_far_flags, NULL);
    abts_run_test(suite, test_create_rules, NULL);
    abts_run_test(suite, test_clear_failed_create, NULL);
    abts_run_test(suite, test_validate_create_rules, NULL);
    abts_run_test(suite, test_handle_created_pdrs, NULL);
    abts_run_test(suite, test_pdi_f_teid_length, NULL);
    abts_run_test(suite, test_pdr_teid_owner, NULL);
    abts_run_test(suite, test_removed_pdr_owner, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(family); i++)
        abts_run_test(suite, test_far_f_teid_owner, &family[i]);
    abts_run_test(suite, test_outer_header_creation, NULL);
    abts_run_test(suite, test_far_find_by_remote_f_teid, NULL);
    abts_run_test(suite, test_far_rekey_collision, NULL);
    abts_run_test(suite, test_remove_referenced_rules, NULL);
    abts_run_test(suite, test_update_pdr_null_length, NULL);
    abts_run_test(suite, test_update_pdr_precedence, NULL);
    abts_run_test(suite, test_drop_buffered_gtpu, NULL);
    abts_run_test(suite, test_xact_peer_addr, NULL);
    abts_run_test(suite, test_find_by_packet_address_family, NULL);
    abts_run_test(suite, test_parse_f_seid, NULL);
    abts_run_test(suite, test_find_gtpu_resource, NULL);

    ogs_pfcp_context_final();
    ogs_runtime_context_final();

    return suite;
}
