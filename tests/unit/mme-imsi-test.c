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

#include "mme/mme-context.h"
#include "core/abts.h"

#define IMSI_1 "999700000000001"
#define IMSI_2 "999700000000002"

/*
 * Exercise the production IMSI setter without UE pools or MME startup.
 * The EPS counterpart of amf-supi-test.c.
 */
static ogs_hash_t *saved_hash;
static mme_ue_t *ue;

static void fixture_init(void)
{
    ue = ogs_calloc(2, sizeof(*ue));
    ogs_assert(ue);
    ue[0].id = 1;
    ue[1].id = 2;

    saved_hash = mme_self()->imsi_ue_hash;
    mme_self()->imsi_ue_hash = ogs_hash_make();
    ogs_assert(mme_self()->imsi_ue_hash);
}

static void fixture_final(void)
{
    ogs_hash_destroy(mme_self()->imsi_ue_hash);
    mme_self()->imsi_ue_hash = saved_hash;
    ogs_free(ue);
}

/* The interval between Attach Request and Security Mode Complete */
static void confirm_after_attach_request(abts_case *tc, void *data)
{
    fixture_init();

    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[0], (char *)IMSI_1));
    ABTS_PTR_EQUAL(tc, &ue[0], mme_ue_find_by_imsi_bcd(IMSI_1));

    /* The same IMSI on a new connection. The old UE stays in use, and the
     * new one has to be authenticated. */
    ue[1].security_context_available = 1;
    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[1], (char *)IMSI_1));
    ABTS_STR_EQUAL(tc, IMSI_1, ue[1].imsi_bcd);
    ABTS_INT_EQUAL(tc, 0, ue[1].security_context_available);
    ABTS_PTR_EQUAL(tc, &ue[0], mme_ue_find_by_imsi_bcd(IMSI_1));

    /* The old UE attaching again keeps its own security context. */
    ue[0].security_context_available = 1;
    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[0], (char *)IMSI_1));
    ABTS_INT_EQUAL(tc, 1, ue[0].security_context_available);
    ABTS_PTR_EQUAL(tc, &ue[0], mme_ue_find_by_imsi_bcd(IMSI_1));

    /* The old UE is removed before the new connection is confirmed. */
    ogs_hash_unset_if_owner(mme_self()->imsi_ue_hash,
            ue[0].imsi, ue[0].imsi_len, &ue[0]);
    ABTS_PTR_EQUAL(tc, NULL, mme_ue_find_by_imsi_bcd(IMSI_1));

    mme_ue_confirm_imsi(&ue[1]);
    ABTS_PTR_EQUAL(tc, &ue[1], mme_ue_find_by_imsi_bcd(IMSI_1));
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(mme_self()->imsi_ue_hash));

    /* Confirming again changes nothing. */
    mme_ue_confirm_imsi(&ue[1]);
    ABTS_PTR_EQUAL(tc, &ue[1], mme_ue_find_by_imsi_bcd(IMSI_1));
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(mme_self()->imsi_ue_hash));

    fixture_final();
}

/* A UE takes an IMSI that another UE context still holds. */
static void reassignment(abts_case *tc, void *data)
{
    mme_sess_t *sess = ogs_calloc(1, sizeof(*sess));
    ogs_log_level_e level = ogs_log_get_domain_level(__mme_log_domain);

    ogs_assert(sess);
    fixture_init();

    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[0], (char *)IMSI_1));
    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[1], (char *)IMSI_2));
    ABTS_INT_EQUAL(tc, 2, ogs_hash_count(mme_self()->imsi_ue_hash));

    /* The key of the previous IMSI is removed (#4357). */
    ABTS_INT_EQUAL(tc, OGS_OK, mme_ue_set_imsi(&ue[1], (char *)IMSI_1));
    ABTS_PTR_EQUAL(tc, NULL, mme_ue_find_by_imsi_bcd(IMSI_2));
    ABTS_PTR_EQUAL(tc, &ue[0], mme_ue_find_by_imsi_bcd(IMSI_1));

    /* ue[1] has its own session, so ue[0] is not merged into it. */
    ogs_list_add(&ue[1].sess_list, sess);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__mme_log_domain, OGS_LOG_FATAL);
    mme_ue_confirm_imsi(&ue[1]);
    ogs_log_set_domain_level(__mme_log_domain, level);
    ABTS_PTR_EQUAL(tc, &ue[1], mme_ue_find_by_imsi_bcd(IMSI_1));
    ABTS_INT_EQUAL(tc, 1, ogs_hash_count(mme_self()->imsi_ue_hash));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&ue[1].sess_list));

    fixture_final();
    ogs_free(sess);
}

abts_suite *test_mme_imsi(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, confirm_after_attach_request, NULL);
    abts_run_test(suite, reassignment, NULL);

    return suite;
}
