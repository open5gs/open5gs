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
#define TEST_PCC_RULE_DB_URI "mongodb://localhost/open5gs"

#define TEST_PCC_RULE_ARP(__cAP, __vULN) \
    "arp", "{", \
        "priority_level", BCON_INT32(2), \
        "pre_emption_capability", BCON_INT32(__cAP), \
        "pre_emption_vulnerability", BCON_INT32(__vULN), \
    "}"

static void delete_pcc_rule_subscriber(void)
{
    bson_t *query = ogs_dbi_subscriber_query(TEST_PCC_RULE_SUPI);

    ogs_assert(query);
    mongoc_collection_delete_many(
            ogs_mongoc()->collection.subscriber, query, NULL, NULL, NULL);
    bson_destroy(query);
}

/*
 * #5284: a PCC rule whose flow has no description, or whose ARP
 * pre-emption values are missing or zero, made the PCF assert while
 * building the SM policy decision. The policy reader drops them instead.
 * Needs the MongoDB the other tests use; skipped when it is not running.
 */
static void session_data_drops_incomplete_pcc_rules(abts_case *tc, void *data)
{
    ogs_session_data_t session_data;
    bson_t *doc = NULL;
    bson_error_t error;
    int i, rv;

    rv = ogs_dbi_init(TEST_PCC_RULE_DB_URI);
    if (rv != OGS_OK) {
        ogs_warn("MongoDB is not running; skip %s", OGS_FUNC);
        ogs_dbi_final();
        return;
    }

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
                    /* dropped: zero or unknown pre-emption values */
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(0, 1), "}",
                    "}",
                    "{",
                        "qos", "{", "index", BCON_INT32(1),
                            TEST_PCC_RULE_ARP(1, 3), "}",
                    "}",
                    /* kept: a rule with only invalid flows has none */
                    "{",
                        "qos", "{", "index", BCON_INT32(5),
                            TEST_PCC_RULE_ARP(1, 1), "}",
                        "flow", "[",
                            "{", "direction", BCON_INT32(2), "}",
                        "]",
                    "}",
                "]",
            "}", "]",
        "}", "]");
    ABTS_PTR_NOTNULL(tc, doc);

    delete_pcc_rule_subscriber();
    ABTS_TRUE(tc, mongoc_collection_insert_one(
                ogs_mongoc()->collection.subscriber, doc, NULL, NULL, &error));
    bson_destroy(doc);

    memset(&session_data, 0, sizeof(session_data));
    rv = ogs_dbi_session_data(
            TEST_PCC_RULE_SUPI, NULL, "internet", &session_data);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);

    ABTS_INT_EQUAL(tc, 2, session_data.num_of_pcc_rule);

    ABTS_INT_EQUAL(tc, 1, session_data.pcc_rule[0].qos.index);
    ABTS_INT_EQUAL(tc, 2, session_data.pcc_rule[0].num_of_flow);
    ABTS_STR_EQUAL(tc, "permit out ip from any to assigned",
            session_data.pcc_rule[0].flow[0].description);
    ABTS_INT_EQUAL(tc, 1, session_data.pcc_rule[0].flow[0].direction);
    ABTS_STR_EQUAL(tc, "permit out udp from any to assigned",
            session_data.pcc_rule[0].flow[1].description);
    ABTS_INT_EQUAL(tc, 2, session_data.pcc_rule[0].flow[1].direction);
    ABTS_STR_EQUAL(tc, "internet-n1", session_data.pcc_rule[0].id);

    ABTS_INT_EQUAL(tc, 5, session_data.pcc_rule[1].qos.index);
    ABTS_INT_EQUAL(tc, 0, session_data.pcc_rule[1].num_of_flow);
    ABTS_STR_EQUAL(tc, "internet-n2", session_data.pcc_rule[1].id);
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

    OGS_SESSION_DATA_FREE(&session_data);
    delete_pcc_rule_subscriber();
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
