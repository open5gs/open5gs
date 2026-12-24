/* SPDX-License-Identifier: AGPL-3.0-or-later */

#include "ogs-dbi.h"
#include "core/abts.h"

static void subscriber_query(abts_case *tc, void *data)
{
    bson_t *query = ogs_dbi_subscriber_query("imsi-001010123456789");

    ABTS_PTR_NOTNULL(tc, query);
    if (query) {
        bson_t *expected = BCON_NEW("imsi", BCON_UTF8("001010123456789"));

        ABTS_TRUE(tc, bson_equal(expected, query));
        bson_destroy(expected);
        bson_destroy(query);
    }

    ABTS_PTR_EQUAL(tc, NULL, ogs_dbi_subscriber_query("msisdn-123"));
    ABTS_PTR_EQUAL(tc, NULL, ogs_dbi_subscriber_query("imsi-12A"));
    ABTS_PTR_EQUAL(tc, NULL, ogs_dbi_subscriber_query("imsi-0010101234567890"));
}

static void session_data_unsupported_supi(abts_case *tc, void *data)
{
    ogs_session_data_t session_data;

    /* An unsupported SUPI must be rejected before opening a DB cursor. */
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_session_data(
                "nai-user@example.org", NULL, NULL, "internet", &session_data));
}

abts_suite *test_dbi_subscriber(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, subscriber_query, NULL);
    abts_run_test(suite, session_data_unsupported_supi, NULL);

    return suite;
}
