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

#include "upf/context.h"
#include "upf/rule-match.h"
#include "upf/arp-nd.h"
#include "core/abts.h"

/* How many of the index's stored keys are the klen bytes at key. */
static int count_key(ogs_hash_t *hash, const void *key, int klen)
{
    ogs_hash_index_t *hi;
    int n = 0;

    for (hi = ogs_hash_first(hash); hi; hi = ogs_hash_next(hi))
        if (ogs_hash_this_key_len(hi) == klen &&
            !memcmp(ogs_hash_this_key(hi), key, klen))
            n++;

    return n;
}

static void set_ue_ipv4(abts_case *tc, upf_sess_t *sess,
        ogs_pfcp_pdr_t *pdr, uint32_t addr)
{
    memset(&pdr->ue_ip_addr, 0, sizeof(pdr->ue_ip_addr));
    pdr->ue_ip_addr.ipv4 = 1;
    pdr->ue_ip_addr.addr = addr;
    pdr->ue_ip_addr_len = OGS_IPV4_LEN + 1;
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED,
            upf_sess_set_ue_ip(sess, OGS_PDU_SESSION_TYPE_IPV4, pdr));
}

/*
 * A session of the same PFCP node may take over a UE address. When the
 * previous session moves away, the address must still find the new owner.
 */
static void test_ue_ip_takeover(abts_case *tc, void *data)
{
    ogs_pfcp_node_t node;
    upf_sess_t *a = NULL, *b = NULL;
    ogs_pfcp_pdr_t *pdr_a = NULL, *pdr_b = NULL;
    uint32_t x = htobe32(0x0a2d0010), y = htobe32(0x0a2d0020);

    memset(&node, 0, sizeof(node));
    a = ogs_calloc(1, sizeof(*a));
    b = ogs_calloc(1, sizeof(*b));
    ogs_assert(a && b);
    ogs_pfcp_pool_init(&a->pfcp);
    ogs_pfcp_pool_init(&b->pfcp);
    a->pfcp_node = b->pfcp_node = &node;
    pdr_a = ogs_pfcp_pdr_add(&a->pfcp);
    pdr_b = ogs_pfcp_pdr_add(&b->pfcp);

    set_ue_ipv4(tc, a, pdr_a, x);
    set_ue_ipv4(tc, b, pdr_b, x);
    ABTS_PTR_EQUAL(tc, b, upf_sess_find_by_ipv4(x));

    /* The index holds the address itself: its contents and length. */
    ABTS_INT_EQUAL(tc, 1, count_key(upf_self()->ipv4_hash, &x, OGS_IPV4_LEN));

    /* a moves to another address and frees the one it held. */
    set_ue_ipv4(tc, a, pdr_a, y);
    ABTS_PTR_EQUAL(tc, a, upf_sess_find_by_ipv4(y));
    ABTS_PTR_EQUAL(tc, b, upf_sess_find_by_ipv4(x));
    ABTS_INT_EQUAL(tc, 1, count_key(upf_self()->ipv4_hash, &x, OGS_IPV4_LEN));
    ABTS_INT_EQUAL(tc, 1, count_key(upf_self()->ipv4_hash, &y, OGS_IPV4_LEN));

    ogs_hash_set(upf_self()->ipv4_hash, &x, OGS_IPV4_LEN, NULL);
    ogs_hash_set(upf_self()->ipv4_hash, &y, OGS_IPV4_LEN, NULL);
    ogs_pfcp_ue_ip_free(a->ipv4);
    ogs_pfcp_ue_ip_free(b->ipv4);

    ogs_pfcp_sess_clear(&a->pfcp);
    ogs_pfcp_sess_clear(&b->pfcp);
    ogs_pfcp_pool_final(&a->pfcp);
    ogs_pfcp_pool_final(&b->pfcp);
    ogs_free(a);
    ogs_free(b);
}

/*
 * The buffers of the packet pool are reused, so the bytes past a packet
 * are the tail of an earlier one. A packet too short to hold a
 * destination address must not be matched against them.
 */
static void test_find_by_ue_ip_short_packet(abts_case *tc, void *data)
{
    ogs_pfcp_node_t node;
    upf_sess_t *sess = NULL;
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pkbuf_t *pkbuf = NULL;
    uint32_t addr = htobe32(0x0a2d0030); /* 10.45.0.48 */
    uint8_t *p = NULL;
    ogs_log_level_e upf_level = ogs_log_get_domain_level(__upf_log_domain);

    memset(&node, 0, sizeof(node));
    sess = ogs_calloc(1, sizeof(*sess));
    ogs_assert(sess);
    ogs_pfcp_pool_init(&sess->pfcp);
    sess->pfcp_node = &node;
    pdr = ogs_pfcp_pdr_add(&sess->pfcp);
    set_ue_ipv4(tc, sess, pdr, addr);

    pkbuf = ogs_pkbuf_alloc(NULL, 20);
    ogs_assert(pkbuf);
    pkbuf->len = 20;
    p = (uint8_t *)pkbuf->data;
    memset(p, 0, 20);
    p[0] = 0x45; /* IPv4, five-word header */
    memcpy(p + 16, &addr, sizeof(addr)); /* Destination Address */

    /* A whole header: the destination address finds its session. */
    ABTS_PTR_EQUAL(tc, sess, upf_sess_find_by_ue_ip_address(pkbuf));

    /* One byte cannot carry a destination address. */
    ogs_log_set_domain_level(__upf_log_domain, OGS_LOG_FATAL);
    pkbuf->len = 1;
    ABTS_PTR_EQUAL(tc, NULL, upf_sess_find_by_ue_ip_address(pkbuf));
    ogs_log_set_domain_level(__upf_log_domain, upf_level);

    ogs_pkbuf_free(pkbuf);

    ogs_hash_set(upf_self()->ipv4_hash, &addr, OGS_IPV4_LEN, NULL);
    ogs_pfcp_ue_ip_free(sess->ipv4);
    ogs_pfcp_sess_clear(&sess->pfcp);
    ogs_pfcp_pool_final(&sess->pfcp);
    ogs_free(sess);
}

static void set_cp_f_seid(ogs_pfcp_session_establishment_request_t *req,
        uint8_t *buf, uint8_t flags, uint64_t seid, int len)
{
    uint64_t be = htobe64(seid);
    uint32_t addr = htobe32(0x7f000005); /* 127.0.0.5 */

    buf[0] = flags;
    memcpy(buf + 1, &be, sizeof(be));
    memcpy(buf + 1 + sizeof(be), &addr, sizeof(addr));
    req->cp_f_seid.presence = 1;
    req->cp_f_seid.data = buf;
    req->cp_f_seid.len = len;
}

/*
 * TS 29.244 8.2.1, 7.6: when no session can be used, the cause tells why.
 * A missing CP F-SEID is "Mandatory IE missing", a malformed one is
 * "Mandatory IE incorrect", and a full session pool is "No resources
 * available".
 */
static void test_sess_add_cause(abts_case *tc, void *data)
{
    ogs_pfcp_message_t message;
    ogs_pfcp_session_establishment_request_t *req =
        &message.pfcp_session_establishment_request;
    uint8_t buf[1 + 8 + OGS_IPV4_LEN];
    upf_sess_t *sess[9];
    bool created = true;
    uint8_t cause = 0;
    int i, n;
    ogs_log_level_e pfcp_level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_log_level_e upf_level = ogs_log_get_domain_level(__upf_log_domain);

    /* Every rejection below deliberately logs an error. */
    ogs_log_set_domain_level(__ogs_pfcp_domain, OGS_LOG_FATAL);
    ogs_log_set_domain_level(__upf_log_domain, OGS_LOG_FATAL);

    memset(&message, 0, sizeof(message));

    /* No CP F-SEID */
    ABTS_PTR_EQUAL(tc, NULL,
            upf_sess_add_by_message(&message, &created, &cause));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_MISSING, cause);
    ABTS_INT_EQUAL(tc, false, created);

    /* Neither V4 nor V6 */
    set_cp_f_seid(req, buf, 0x00, 1, 9);
    ABTS_PTR_EQUAL(tc, NULL,
            upf_sess_add_by_message(&message, &created, &cause));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT, cause);

    /* V4 without the address */
    set_cp_f_seid(req, buf, 0x02, 1, 9);
    ABTS_PTR_EQUAL(tc, NULL,
            upf_sess_add_by_message(&message, &created, &cause));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT, cause);

    /* Fill the pool (ogs_runtime()->pool.sess = 8) */
    for (n = 0; n < (int)OGS_ARRAY_SIZE(sess); n++) {
        set_cp_f_seid(req, buf, 0x02, n + 1, sizeof(buf));
        sess[n] = upf_sess_add_by_message(&message, &created, &cause);
        if (!sess[n])
            break;
        ABTS_INT_EQUAL(tc, true, created);
        ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);
    }
    ABTS_INT_EQUAL(tc, 8, n);
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE, cause);
    ABTS_INT_EQUAL(tc, false, created);

    /* A known CP F-SEID still finds its session while the pool is full */
    set_cp_f_seid(req, buf, 0x02, 1, sizeof(buf));
    ABTS_PTR_EQUAL(tc, sess[0],
            upf_sess_add_by_message(&message, &created, &cause));
    ABTS_INT_EQUAL(tc, OGS_PFCP_CAUSE_REQUEST_ACCEPTED, cause);
    ABTS_INT_EQUAL(tc, false, created);

    for (i = 0; i < n; i++)
        upf_sess_remove(sess[i]);

    ogs_log_set_domain_level(__upf_log_domain, upf_level);
    ogs_log_set_domain_level(__ogs_pfcp_domain, pfcp_level);
}

static void test_malformed_arp_nd_packet(abts_case *tc, void *data)
{
    uint8_t arp[15];
    uint8_t v6[60];
    uint8_t reply[256];
    const uint8_t mac[6] = { 0x02, 0x00, 0x00, 0x00, 0x00, 0x01 };

    /* A 15-octet Ethernet frame with an ARP EtherType has no ARP header.
     * The UPF TAP path accepts frames longer than the Ethernet header. */
    memset(arp, 0, sizeof(arp));
    arp[12] = 0x08;
    arp[13] = 0x06;
    ABTS_TRUE(tc, !is_arp_req(arp, sizeof(arp)));
    ABTS_INT_EQUAL(tc, 0, arp_parse_target_addr(arp, sizeof(arp)));
    ABTS_INT_EQUAL(tc, 0,
            arp_reply(reply, arp, sizeof(arp), mac));

    /* A standard minimum-size Ethernet frame carrying an IPv6 header whose
     * ICMPv6 payload is shorter than the ICMPv6 header. */
    memset(v6, 0, sizeof(v6));
    v6[12] = 0x86;
    v6[13] = 0xdd;
    v6[14] = 0x60; /* IPv6 version */
    v6[18] = 0x00;
    v6[19] = 0x06; /* payload length 6 */
    v6[20] = 58;   /* next header: ICMPv6 */
    v6[21] = 255;  /* hop limit */
    v6[54] = 135;  /* neighbour solicitation, but only 6 octets */
    ABTS_TRUE(tc, !is_nd_req(v6, sizeof(v6)));
    ABTS_INT_EQUAL(tc, 0, nd_reply(reply, v6, sizeof(v6), mac));
}

abts_suite *test_upf_context(abts_suite *suite)
{
    ogs_log_level_e pfcp_level = ogs_log_get_domain_level(__ogs_pfcp_domain);
    ogs_log_level_e upf_level = ogs_log_get_domain_level(__upf_log_domain);

    ogs_runtime_context_init();
    ogs_config()->metrics.max_specs = 512;
    upf_metrics_init();
    ogs_runtime()->pool.nf = 8;
    ogs_runtime()->pool.sess = 8;
    ogs_runtime()->timer_mgr = ogs_timer_mgr_create(16);
    ogs_pfcp_context_init();
    ogs_log_set_domain_level(__ogs_pfcp_domain, pfcp_level);
    upf_context_init();
    ogs_log_set_domain_level(__upf_log_domain, upf_level);
    ogs_assert(ogs_pfcp_subnet_add(
                "10.45.0.0", "16", "10.45.0.1", NULL, "ogstun"));
    ogs_assert(OGS_OK == ogs_pfcp_ue_pool_generate());

    suite = ADD_SUITE(suite)

    abts_run_test(suite, test_ue_ip_takeover, NULL);
    abts_run_test(suite, test_find_by_ue_ip_short_packet, NULL);
    abts_run_test(suite, test_sess_add_cause, NULL);
    abts_run_test(suite, test_malformed_arp_nd_packet, NULL);

    upf_context_final();
    ogs_pfcp_context_final();
    ogs_timer_mgr_destroy(ogs_runtime()->timer_mgr);
    ogs_runtime()->timer_mgr = NULL;
    upf_metrics_final();
    ogs_runtime_context_final();

    return suite;
}
