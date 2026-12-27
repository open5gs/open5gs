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
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "amf/context.h"
#include "core/abts.h"

/* Two distinct PLMNs, as in the connected gNBs of #5386. */
static const uint8_t plmn_a_octets[3] = { 0x00, 0xf1, 0x10 };
static const uint8_t plmn_c_octets[3] = { 0x99, 0xf9, 0x07 };
static ogs_plmn_id_t plmn_a, plmn_c;

static void plmn_init(void)
{
    memcpy(&plmn_a, plmn_a_octets, sizeof(plmn_a));
    memcpy(&plmn_c, plmn_c_octets, sizeof(plmn_c));
}

/*
 * Mirror of the private key in src/amf/context.c: PLMN identity, gNB ID
 * BIT STRING length, then gNB ID. Keep in sync with amf_gnb_key_t.
 */
typedef struct {
    ogs_plmn_id_t plmn_id;
    uint8_t gnb_id_length;
    uint32_t gnb_id;
} test_gnb_key_t;

/*
 * The hash must hold its own copy of the complete, padding-free key, and the
 * key must carry the PLMN, the length and the full 32-bit ID (including
 * leading zero bits), not just the ID value.
 */
static void check_key(abts_case *tc, ogs_hash_index_t *hi,
        const ogs_plmn_id_t *plmn, uint32_t id, uint8_t length)
{
    const uint8_t *key;
    test_gnb_key_t expected;

    memset(&expected, 0, sizeof(expected));
    memcpy(&expected.plmn_id, plmn, sizeof(expected.plmn_id));
    expected.gnb_id_length = length;
    expected.gnb_id = id;

    ABTS_INT_EQUAL(tc, sizeof(expected), ogs_hash_this_key_len(hi));
    if (ogs_hash_this_key_len(hi) != sizeof(expected))
        return;

    key = ogs_hash_this_key(hi);
    ABTS_TRUE(tc, memcmp(key + offsetof(test_gnb_key_t, plmn_id),
                plmn, sizeof(*plmn)) == 0);
    ABTS_INT_EQUAL(tc, length,
            key[offsetof(test_gnb_key_t, gnb_id_length)]);
    ABTS_TRUE(tc, memcmp(key + offsetof(test_gnb_key_t, gnb_id),
                &id, sizeof(id)) == 0);
    ABTS_TRUE(tc, memcmp(key, &expected, sizeof(expected)) == 0);
}

/*
 * Exercise the production ID setter without sockets, UE pools or NF startup.
 * Two contexts model old and new associations with overlapping lifetimes.
 */
static void replacement_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = amf_self()->gnb_id_hash;
    ogs_hash_index_t *hi;
    amf_gnb_t *gnb = ogs_calloc(2, sizeof(*gnb));

    ogs_assert(gnb);
    amf_self()->gnb_id_hash = ogs_hash_make();
    ogs_assert(amf_self()->gnb_id_hash);

    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[0], &plmn_a, id, 28));
    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[1], &plmn_a, id, 28));
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(amf_self()->gnb_id_hash));
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_a, id, 28));

    /* The hash indexes its own copy of the key, not either context's. */
    hi = ogs_hash_first(amf_self()->gnb_id_hash);
    ABTS_PTR_NOTNULL(tc, hi);
    if (hi)
        check_key(tc, hi, &plmn_a, id, 28);

    /* Reuse of either context's storage must not break the lookup. */
    gnb[0].gnb_id = id ^ 1;
    gnb[1].gnb_id = id ^ 2;
    memset(&gnb[0].plmn_id, 0xff, sizeof(gnb[0].plmn_id));
    memset(&gnb[1].plmn_id, 0xff, sizeof(gnb[1].plmn_id));
    gnb[1].gnb_id_length = 22;
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_a, id, 28));
    hi = ogs_hash_first(amf_self()->gnb_id_hash);
    ABTS_PTR_NOTNULL(tc, hi);
    if (hi)
        check_key(tc, hi, &plmn_a, id, 28);

    ogs_hash_destroy(amf_self()->gnb_id_hash);
    amf_self()->gnb_id_hash = saved_hash;
    ogs_free(gnb);
}

static void reassignment_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = amf_self()->gnb_id_hash;
    amf_gnb_t *gnb = ogs_calloc(2, sizeof(*gnb));

    ogs_assert(gnb);
    amf_self()->gnb_id_hash = ogs_hash_make();
    ogs_assert(amf_self()->gnb_id_hash);

    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[0], &plmn_a, id, 28));
    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[1], &plmn_a, id, 28));

    /*
     * The displaced context changes its ID after the replacement is live.
     * The owner helper deliberately skips the old mapping (and logs it);
     * neither that mapping nor the new assignment may be lost.
     */
    ABTS_INT_EQUAL(tc, OGS_OK,
            amf_gnb_set_gnb_id(&gnb[0], &plmn_a, id ^ 1, 22));
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_a, id, 28));
    ABTS_PTR_EQUAL(tc, &gnb[0], amf_gnb_find_by_gnb_id(&plmn_a, id ^ 1, 22));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(amf_self()->gnb_id_hash));

    /* Repeated setup by the current owner remains valid. */
    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[1], &plmn_a, id, 32));
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_a, id, 32));
    ABTS_PTR_EQUAL(tc, NULL, amf_gnb_find_by_gnb_id(&plmn_a, id, 28));
    ABTS_INT_EQUAL(tc, 32, gnb[1].gnb_id_length);
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(amf_self()->gnb_id_hash));

    /* Changing the current owner's ID must still remove its previous ID. */
    ABTS_INT_EQUAL(tc, OGS_OK,
            amf_gnb_set_gnb_id(&gnb[1], &plmn_a, id ^ 2, 28));
    ABTS_PTR_EQUAL(tc, NULL, amf_gnb_find_by_gnb_id(&plmn_a, id, 32));
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_a, id ^ 2, 28));
    ABTS_PTR_EQUAL(tc, &gnb[0], amf_gnb_find_by_gnb_id(&plmn_a, id ^ 1, 22));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(amf_self()->gnb_id_hash));

    ogs_hash_destroy(amf_self()->gnb_id_hash);
    amf_self()->gnb_id_hash = saved_hash;
    ogs_free(gnb);
}

/* #5386: the same gNB ID under different PLMNs is a different gNB. */
static void plmn_identity_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = amf_self()->gnb_id_hash;
    amf_gnb_t *gnb = ogs_calloc(2, sizeof(*gnb));

    ogs_assert(gnb);
    amf_self()->gnb_id_hash = ogs_hash_make();
    ogs_assert(amf_self()->gnb_id_hash);

    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[0], &plmn_a, id, 22));
    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[1], &plmn_c, id, 22));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(amf_self()->gnb_id_hash));
    ABTS_PTR_EQUAL(tc, &gnb[0], amf_gnb_find_by_gnb_id(&plmn_a, id, 22));
    ABTS_PTR_EQUAL(tc, &gnb[1], amf_gnb_find_by_gnb_id(&plmn_c, id, 22));

    /* A gNB ID of another length is not the same identity. */
    ABTS_PTR_EQUAL(tc, NULL, amf_gnb_find_by_gnb_id(&plmn_a, id, 24));

    /* A PLMN that is not connected is unknown, not the other PLMN's gNB. */
    {
        uint8_t octets[3];
        ogs_plmn_id_t other;

        memcpy(octets, plmn_a_octets, sizeof(octets));
        octets[0] ^= 1;
        memcpy(&other, octets, sizeof(other));
        ABTS_PTR_EQUAL(tc, NULL, amf_gnb_find_by_gnb_id(&other, id, 22));
    }

    /* Re-indexing with a new PLMN (RAN Configuration Update) moves the key. */
    ABTS_INT_EQUAL(tc, OGS_OK, amf_gnb_set_gnb_id(&gnb[0], &plmn_c, id, 22));
    ABTS_PTR_EQUAL(tc, &gnb[0], amf_gnb_find_by_gnb_id(&plmn_c, id, 22));
    ABTS_PTR_EQUAL(tc, NULL, amf_gnb_find_by_gnb_id(&plmn_a, id, 22));
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(amf_self()->gnb_id_hash));

    ogs_hash_destroy(amf_self()->gnb_id_hash);
    amf_self()->gnb_id_hash = saved_hash;
    ogs_free(gnb);
}

abts_suite *test_amf_gnb_id(abts_suite *suite)
{
    uint32_t id[] = { 0, 0x4001, 0x19b };
    size_t i;

    suite = ADD_SUITE(suite)

    plmn_init();

    for (i = 0; i < sizeof(id) / sizeof(id[0]); i++) {
        abts_run_test(suite, replacement_func, &id[i]);
        abts_run_test(suite, reassignment_func, &id[i]);
        abts_run_test(suite, plmn_identity_func, &id[i]);
    }

    return suite;
}
