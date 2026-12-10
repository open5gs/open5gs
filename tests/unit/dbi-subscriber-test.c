/* SPDX-License-Identifier: AGPL-3.0-or-later */

#include "ogs-dbi.h"
#include "ogs-sbi.h"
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
                "nai-user@example.org", NULL, "internet", &session_data));
}

#define TEST_PCC_RULE_SUPI "imsi-999700000005284"
/* A database of its own, so the test leaves the subscribers of the
 * "open5gs" database alone. */
#define TEST_PCC_RULE_DB_URI "mongodb://localhost/open5gs-unit-test"

#define TEST_PCC_RULE_ARP(__cAP, __vULN) \
    "arp", "{", \
        "priority_level", BCON_INT32(2), \
        "pre_emption_capability", BCON_INT32(__cAP), \
        "pre_emption_vulnerability", BCON_INT32(__vULN), \
    "}"

static void drop_pcc_rule_db(abts_case *tc)
{
    bson_error_t error;

    /* Logged as well, since ABTS reports only the first failure of a test */
    if (!mongoc_database_drop(ogs_mongoc()->database, &error)) {
        ogs_error("Cannot drop the test database: %s", error.message);
        ABTS_FAIL(tc, "Cannot drop the test database");
    }
}

/*
 * #5284: a PCC rule whose flow has no description, or whose ARP
 * pre-emption values are missing or unknown, made the PCF assert while
 * building the SM policy decision. The policy reader drops them instead.
 * Needs a running MongoDB, like the other test suites; reported as not
 * implemented without one.
 */
static void session_data_drops_incomplete_pcc_rules(abts_case *tc, void *data)
{
    ogs_session_data_t session_data;
    bson_t *doc = NULL;
    bson_error_t error;
    int i, rv;

    rv = ogs_dbi_init(TEST_PCC_RULE_DB_URI);
    if (rv != OGS_OK) {
        ogs_dbi_final();
        ABTS_NOT_IMPL(tc, "MongoDB is not running");
        return;
    }

    /* An earlier run that was interrupted leaves its subscriber behind */
    drop_pcc_rule_db(tc);

    doc = BCON_NEW(
        "imsi", BCON_UTF8("999700000005284"),
        "slice", "[", "{",
            "sst", BCON_INT32(1),
            "session", "[", "{",
                "name", BCON_UTF8("internet"),
                "pcc_rule", "[",
                    /* kept: the two flows without a description go */
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(2, 2), "}",
                        "flow", "[",
                            "{", "direction", BCON_INT32(1),
                                "description", BCON_UTF8("permit out ip from any to assigned"), "}",
                            "{", "direction", BCON_INT32(2), "}",
                            "{", "direction", BCON_INT32(1),
                                "description", BCON_INT32(7), "}",
                            "{", "direction", BCON_INT32(2),
                                "description", BCON_UTF8("permit out udp from any to assigned"), "}",
                        "]",
                    "}",
                    /* dropped: no pre_emption_vulnerability */
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            "arp", "{",
                                "priority_level", BCON_INT32(2),
                                "pre_emption_capability", BCON_INT32(1),
                            "}",
                        "}",
                        "flow", "[",
                            "{", "direction", BCON_INT32(1),
                                "description", BCON_UTF8("permit out tcp from any to assigned"), "}",
                        "]",
                    "}",
                    /* dropped: no qos at all */
                    "{",
                        "flow", "[",
                            "{", "direction", BCON_INT32(1),
                                "description", BCON_UTF8("permit out tcp from any to assigned"), "}",
                        "]",
                    "}",
                    /* dropped: zero or unknown pre-emption values; 258 is
                     * 2 once narrowed to uint8_t */
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(0, 1), "}",
                    "}",
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(1, 3), "}",
                    "}",
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(258, 1), "}",
                    "}",
                    /* dropped: a pre-emption value that is not an int32 */
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            "arp", "{",
                                "priority_level", BCON_INT32(2),
                                "pre_emption_capability", BCON_DOUBLE(1),
                                "pre_emption_vulnerability", BCON_INT32(1),
                            "}",
                        "}",
                    "}",
                    /* kept: a rule with only invalid flows has none, and
                     * its flows may come before its qos */
                    "{",
                        "flow", "[",
                            "{", "direction", BCON_INT32(2), "}",
                        "]",
                        "qos", "{", "index", BCON_INT32(5),
                            TEST_PCC_RULE_ARP(1, 1), "}",
                    "}",
                "]",
            "}", "]",
        "}", "]");
    ABTS_PTR_NOTNULL(tc, doc);

    memset(&session_data, 0, sizeof(session_data));

    if (!mongoc_collection_insert_one(
                ogs_mongoc()->collection.subscriber, doc, NULL, NULL, &error)) {
        ogs_error("Cannot insert the test subscriber: %s", error.message);
        ABTS_FAIL(tc, "Cannot insert the test subscriber");
        goto cleanup;
    }

    rv = ogs_dbi_session_data(
            TEST_PCC_RULE_SUPI, NULL, "internet", &session_data);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);

    ABTS_INT_EQUAL(tc, 2, session_data.num_of_pcc_rule);

    ABTS_INT_EQUAL(tc, 1, session_data.pcc_rule[0].qos.index);
    ABTS_INT_EQUAL(tc, OGS_5GC_PRE_EMPTION_ENABLED,
            session_data.pcc_rule[0].qos.arp.pre_emption_capability);
    ABTS_INT_EQUAL(tc, OGS_5GC_PRE_EMPTION_ENABLED,
            session_data.pcc_rule[0].qos.arp.pre_emption_vulnerability);
    ABTS_INT_EQUAL(tc, 2, session_data.pcc_rule[0].num_of_flow);
    ABTS_STR_EQUAL(tc, "permit out ip from any to assigned",
            session_data.pcc_rule[0].flow[0].description);
    ABTS_INT_EQUAL(tc, 1, session_data.pcc_rule[0].flow[0].direction);
    ABTS_STR_EQUAL(tc, "permit out udp from any to assigned",
            session_data.pcc_rule[0].flow[1].description);
    ABTS_INT_EQUAL(tc, 2, session_data.pcc_rule[0].flow[1].direction);
    ABTS_STR_EQUAL(tc, "internet-n1", session_data.pcc_rule[0].id);
    ABTS_STR_EQUAL(tc, "internet-g1", session_data.pcc_rule[0].name);
    ABTS_INT_EQUAL(tc, 1, session_data.pcc_rule[0].precedence);

    ABTS_INT_EQUAL(tc, 5, session_data.pcc_rule[1].qos.index);
    ABTS_INT_EQUAL(tc, OGS_5GC_PRE_EMPTION_DISABLED,
            session_data.pcc_rule[1].qos.arp.pre_emption_capability);
    ABTS_INT_EQUAL(tc, OGS_5GC_PRE_EMPTION_DISABLED,
            session_data.pcc_rule[1].qos.arp.pre_emption_vulnerability);
    ABTS_INT_EQUAL(tc, 0, session_data.pcc_rule[1].num_of_flow);
    ABTS_STR_EQUAL(tc, "internet-n2", session_data.pcc_rule[1].id);
    ABTS_STR_EQUAL(tc, "internet-g2", session_data.pcc_rule[1].name);
    ABTS_INT_EQUAL(tc, 2, session_data.pcc_rule[1].precedence);

    /* What the PCF builds from them no longer asserts */
    for (i = 0; i < session_data.num_of_pcc_rule; i++) {
        OpenAPI_pcc_rule_t *PccRule = NULL;
        OpenAPI_qos_data_t *QosData = NULL;

        PccRule = ogs_sbi_build_pcc_rule(&session_data.pcc_rule[i], 1);
        ABTS_PTR_NOTNULL(tc, PccRule);
        ogs_sbi_free_pcc_rule(PccRule);

        QosData = ogs_sbi_build_qos_data(&session_data.pcc_rule[i]);
        ABTS_PTR_NOTNULL(tc, QosData);
        ogs_sbi_free_qos_data(QosData);
    }

cleanup:
    bson_destroy(doc);
    OGS_SESSION_DATA_FREE(&session_data);
    drop_pcc_rule_db(tc);
    ogs_dbi_final();
}

abts_suite *test_dbi_subscriber(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, subscriber_query, NULL);
    abts_run_test(suite, session_data_unsupported_supi, NULL);
    abts_run_test(suite, session_data_drops_incomplete_pcc_rules, NULL);

    return suite;
}
