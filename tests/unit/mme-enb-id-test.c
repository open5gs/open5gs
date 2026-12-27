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

#include "mme/mme-context.h"
#include "core/abts.h"

#define MACRO S1AP_ENB_ID_PR_macroENB_ID
#define HOME S1AP_ENB_ID_PR_homeENB_ID

/* Two distinct PLMNs */
static const uint8_t plmn_a_octets[3] = { 0x00, 0xf1, 0x10 };
static const uint8_t plmn_c_octets[3] = { 0x99, 0xf9, 0x07 };
static ogs_plmn_id_t plmn_a, plmn_c;

static void plmn_init(void)
{
    memcpy(&plmn_a, plmn_a_octets, sizeof(plmn_a));
    memcpy(&plmn_c, plmn_c_octets, sizeof(plmn_c));
}

/*
 * Mirror of the private key in src/mme/mme-context.c. Keep in sync with
 * mme_enb_key_t.
 */
typedef struct {
    ogs_plmn_id_t plmn_id;
    uint8_t enb_id_type;
    uint32_t enb_id;
} test_enb_key_t;

/* The hash must hold its own copy of the complete key, not just the ID. */
static void check_key(abts_case *tc, ogs_hash_index_t *hi,
        const ogs_plmn_id_t *plmn, S1AP_ENB_ID_PR type, uint32_t id)
{
    test_enb_key_t expected;

    memset(&expected, 0, sizeof(expected));
    memcpy(&expected.plmn_id, plmn, sizeof(expected.plmn_id));
    expected.enb_id_type = type;
    expected.enb_id = id;

    ABTS_INT_EQUAL(tc, sizeof(expected), ogs_hash_this_key_len(hi));
    if (ogs_hash_this_key_len(hi) != sizeof(expected))
        return;

    ABTS_TRUE(tc, memcmp(ogs_hash_this_key(hi),
                &expected, sizeof(expected)) == 0);
}

/*
 * Exercise the production ID setter without sockets, UE pools or NF startup.
 * Two contexts model old and new associations with overlapping lifetimes.
 */
static void replacement_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = mme_self()->enb_id_hash;
    ogs_hash_index_t *hi;
    mme_enb_t *enb = ogs_calloc(2, sizeof(*enb));

    ogs_assert(enb);
    mme_self()->enb_id_hash = ogs_hash_make();
    ogs_assert(mme_self()->enb_id_hash);

    mme_enb_set_enb_id(&enb[0], &plmn_a, MACRO, id);
    mme_enb_set_enb_id(&enb[1], &plmn_a, MACRO, id);
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(mme_self()->enb_id_hash));
    ABTS_PTR_EQUAL(tc, &enb[1],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id));

    /* The hash indexes its own copy of the key, not either context's. */
    hi = ogs_hash_first(mme_self()->enb_id_hash);
    ABTS_PTR_NOTNULL(tc, hi);
    if (hi)
        check_key(tc, hi, &plmn_a, MACRO, id);

    /* Reuse of either context's storage must not break the lookup. */
    enb[0].enb_id = id ^ 1;
    enb[1].enb_id = id ^ 2;
    memset(&enb[0].plmn_id, 0xff, sizeof(enb[0].plmn_id));
    memset(&enb[1].plmn_id, 0xff, sizeof(enb[1].plmn_id));
    enb[1].enb_id_type = HOME;
    ABTS_PTR_EQUAL(tc, &enb[1],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id));
    hi = ogs_hash_first(mme_self()->enb_id_hash);
    ABTS_PTR_NOTNULL(tc, hi);
    if (hi)
        check_key(tc, hi, &plmn_a, MACRO, id);

    ogs_hash_destroy(mme_self()->enb_id_hash);
    mme_self()->enb_id_hash = saved_hash;
    ogs_free(enb);
}

static void reassignment_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = mme_self()->enb_id_hash;
    mme_enb_t *enb = ogs_calloc(2, sizeof(*enb));

    ogs_assert(enb);
    mme_self()->enb_id_hash = ogs_hash_make();
    ogs_assert(mme_self()->enb_id_hash);

    mme_enb_set_enb_id(&enb[0], &plmn_a, MACRO, id);
    mme_enb_set_enb_id(&enb[1], &plmn_a, MACRO, id);

    /*
     * The displaced context changes its ID after the replacement is live.
     * The owner helper deliberately skips the old mapping (and logs it);
     * neither that mapping nor the new assignment may be lost.
     */
    mme_enb_set_enb_id(&enb[0], &plmn_a, MACRO, id ^ 1);
    ABTS_PTR_EQUAL(tc, &enb[1],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id));
    ABTS_PTR_EQUAL(tc, &enb[0],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id ^ 1));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(mme_self()->enb_id_hash));

    /* Repeated setup by the current owner remains valid. */
    mme_enb_set_enb_id(&enb[1], &plmn_a, MACRO, id);
    ABTS_PTR_EQUAL(tc, &enb[1],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(mme_self()->enb_id_hash));

    /* Changing the current owner's ID must still remove its previous ID. */
    mme_enb_set_enb_id(&enb[1], &plmn_a, MACRO, id ^ 2);
    ABTS_PTR_EQUAL(tc, NULL,
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id));
    ABTS_PTR_EQUAL(tc, &enb[1],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id ^ 2));
    ABTS_PTR_EQUAL(tc, &enb[0],
            mme_enb_find_by_enb_id(&plmn_a, MACRO, id ^ 1));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(mme_self()->enb_id_hash));

    ogs_hash_destroy(mme_self()->enb_id_hash);
    mme_self()->enb_id_hash = saved_hash;
    ogs_free(enb);
}

/* The same eNB ID with another PLMN or type is a different eNB. */
static void plmn_identity_func(abts_case *tc, void *data)
{
    uint32_t id = *(uint32_t *)data;
    ogs_hash_t *saved_hash = mme_self()->enb_id_hash;
    mme_enb_t *enb = ogs_calloc(3, sizeof(*enb));

    ogs_assert(enb);
    mme_self()->enb_id_hash = ogs_hash_make();
    ogs_assert(mme_self()->enb_id_hash);

    mme_enb_set_enb_id(&enb[0], &plmn_a, MACRO, id);
    mme_enb_set_enb_id(&enb[1], &plmn_c, MACRO, id);

    /* A home eNB that is not connected is unknown, not the macro eNB. */
    ABTS_PTR_EQUAL(tc, NULL, mme_enb_find_by_enb_id(&plmn_a, HOME, id));

    mme_enb_set_enb_id(&enb[2], &plmn_a, HOME, id);
    ABTS_INT_EQUAL(tc, 3, ogs_hash_count(mme_self()->enb_id_hash));
    ABTS_PTR_EQUAL(tc, &enb[0], mme_enb_find_by_enb_id(&plmn_a, MACRO, id));
    ABTS_PTR_EQUAL(tc, &enb[1], mme_enb_find_by_enb_id(&plmn_c, MACRO, id));
    ABTS_PTR_EQUAL(tc, &enb[2], mme_enb_find_by_enb_id(&plmn_a, HOME, id));

    /* A PLMN that is not connected is unknown, not the other PLMN's eNB. */
    ABTS_PTR_EQUAL(tc, NULL, mme_enb_find_by_enb_id(&plmn_c, HOME, id));

    /* A repeated S1 Setup with another PLMN moves the key. */
    mme_enb_set_enb_id(&enb[2], &plmn_c, HOME, id);
    ABTS_PTR_EQUAL(tc, NULL, mme_enb_find_by_enb_id(&plmn_a, HOME, id));
    ABTS_PTR_EQUAL(tc, &enb[2], mme_enb_find_by_enb_id(&plmn_c, HOME, id));
    ABTS_INT_EQUAL(tc, 3, ogs_hash_count(mme_self()->enb_id_hash));

    ogs_hash_destroy(mme_self()->enb_id_hash);
    mme_self()->enb_id_hash = saved_hash;
    ogs_free(enb);
}

abts_suite *test_mme_enb_id(abts_suite *suite)
{
    uint32_t id[] = { 0, 0x4001 };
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
