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

static bson_t *new_session(const char *name, int capability, int vulnerability)
{
    return BCON_NEW(
        "name", BCON_UTF8(name),
        "type", BCON_INT32(3),
        "qos", "{",
            "index", BCON_INT32(9),
            "arp", "{",
                "priority_level", BCON_INT32(8),
                "pre_emption_capability", BCON_INT32(capability),
                "pre_emption_vulnerability", BCON_INT32(vulnerability),
            "}",
        "}",
        /* The WebUI stores an MBR that is left empty like this */
        "pcc_rule", "[", "{",
            "qos", "{",
                "index", BCON_INT32(5),
                "arp", "{",
                    "priority_level", BCON_INT32(2),
                    "pre_emption_capability", BCON_INT32(2),
                    "pre_emption_vulnerability", BCON_INT32(2),
                "}",
                "mbr", "{",
                    "downlink", "{", "unit", BCON_INT32(1), "}",
                    "uplink", "{", "unit", BCON_INT32(1), "}",
                "}",
            "}",
        "}", "]");
}

/* A subscriber as in MongoDB with two DNNs. The arguments are for the second
 * one. If op is NULL, it is stored as an empty string, which is the same as
 * no value. */
static bson_t *new_subscriber(const char *op, int capability, int vulnerability)
{
    bson_t *internet = new_session("internet", 1, 1);
    bson_t *ims = new_session("ims", capability, vulnerability);
    bson_t *subscriber = BCON_NEW(
        "_id", BCON_UTF8("not read"),
        "imsi", BCON_UTF8("001010123456789"),
        "mme_realm", "[", "]",
        "security", "{",
            "k", BCON_UTF8("465B5CE8 B199B49F AA5F0A2E E238A6BC"),
            "op", BCON_UTF8(op ? op : ""),
            "opc", BCON_UTF8("E8ED289D EBA952E4 283B54E8 8E6183CA"),
            "amf", BCON_UTF8("8000"),
        "}",
        "slice", "[", "{",
            "sst", BCON_INT32(1),
            "default_indicator", BCON_BOOL(true),
            "session", "[",
                BCON_DOCUMENT(internet), BCON_DOCUMENT(ims),
            "]",
        "}", "]");

    bson_destroy(internet);
    bson_destroy(ims);

    return subscriber;
}

/* Check a subscriber, and free it. Return the new document. */
static bson_t *check_subscriber(bson_t *source, bool valid)
{
    bson_t *document = NULL;
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_dbi_domain);

    /* Silence only the errors that an invalid subscriber is expected to log */
    if (!valid) {
        ogs_log_set_domain_level(core, OGS_LOG_NONE);
        ogs_log_set_domain_level(__ogs_dbi_domain, OGS_LOG_NONE);
    }
    document = ogs_dbi_subscriber_from_mongodb(source);
    ogs_log_set_domain_level(core, core_level);
    ogs_log_set_domain_level(__ogs_dbi_domain, level);

    bson_destroy(source);

    return document;
}

static bool has_key(const bson_t *document, const char *key)
{
    bson_iter_t iter, value;

    return bson_iter_init(&iter, document) &&
        bson_iter_find_descendant(&iter, key, &value);
}

/* Return -1 if there is no such int32 */
static int int32_of(const bson_t *document, const char *key)
{
    bson_iter_t iter, value;

    if (!bson_iter_init(&iter, document) ||
        !bson_iter_find_descendant(&iter, key, &value) ||
        !BSON_ITER_HOLDS_INT32(&value))
        return -1;

    return bson_iter_int32(&value);
}

/* Return an empty string if there is no such string */
static const char *string_of(const bson_t *document, const char *key)
{
    bson_iter_t iter, value;

    if (!bson_iter_init(&iter, document) ||
        !bson_iter_find_descendant(&iter, key, &value) ||
        !BSON_ITER_HOLDS_UTF8(&value))
        return "";

    return bson_iter_utf8(&value, NULL);
}

#define IMS_ARP "slice.0.session.1.qos.arp."

/* What the WebUI, open5gs-dbctl and the HSS store must be accepted */
static void valid_mongodb_subscriber(abts_case *tc, void *data)
{
    bson_t *source = new_subscriber(NULL, 2, 1);
    bson_t *document = NULL;

    /* Old versions of open5gs-dbctl stored a double */
    ABTS_TRUE(tc, BSON_APPEND_DOUBLE(source, "access_restriction_data", 32.0));
    ABTS_TRUE(tc, BSON_APPEND_UTF8(source, "mme_host", "mme.localdomain"));

    document = check_subscriber(source, true);
    ABTS_PTR_NOTNULL(tc, document);
    if (!document)
        return;

    ABTS_TRUE(tc, !has_key(document, "_id"));
    ABTS_TRUE(tc, !has_key(document, "security.op"));
    ABTS_STR_EQUAL(tc, "465B5CE8B199B49FAA5F0A2EE238A6BC",
            string_of(document, "security.k"));
    ABTS_STR_EQUAL(tc, "mme.localdomain", string_of(document, "mme_host"));
    ABTS_INT_EQUAL(tc, 32, int32_of(document, "access_restriction_data"));
    ABTS_INT_EQUAL(tc, 2, int32_of(document, IMS_ARP "pre_emption_capability"));

    bson_destroy(document);

    /* EPC has default values for these, so they can be 0. Both op and opc are
     * kept, and ogs_dbi_auth_info() uses opc. */
    document = check_subscriber(
            new_subscriber("E8ED289DEBA952E4283B54E88E6183CA", 0, 0), true);
    ABTS_PTR_NOTNULL(tc, document);
    if (!document)
        return;

    ABTS_TRUE(tc, has_key(document, "security.op"));
    ABTS_TRUE(tc, has_key(document, "security.opc"));
    ABTS_TRUE(tc, !has_key(document, IMS_ARP "pre_emption_capability"));
    ABTS_TRUE(tc, !has_key(document, IMS_ARP "pre_emption_vulnerability"));

    bson_destroy(document);
}

static void invalid_mongodb_subscriber(abts_case *tc, void *data)
{
    bson_t *source = NULL;

    /* One invalid DNN rejects the subscriber, although the other is valid.
     * 258 must not become 2 in a uint8_t. */
    ABTS_PTR_EQUAL(tc, NULL,
            check_subscriber(new_subscriber(NULL, 3, 1), false));
    ABTS_PTR_EQUAL(tc, NULL,
            check_subscriber(new_subscriber(NULL, 1, 258), false));

    /* Not a whole number, and another type */
    source = new_subscriber(NULL, 1, 1);
    ABTS_TRUE(tc, BSON_APPEND_DOUBLE(source, "subscriber_status", 1.5));
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(source, false));

    source = new_subscriber(NULL, 1, 1);
    ABTS_TRUE(tc, BSON_APPEND_BOOL(source, "msisdn", true));
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(source, false));

    /* A slice without a DNN, and no security */
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(BCON_NEW(
                "imsi", BCON_UTF8("001010123456789"),
                "security", "{",
                    "k", BCON_UTF8("465B5CE8B199B49FAA5F0A2EE238A6BC"),
                    "opc", BCON_UTF8("E8ED289DEBA952E4283B54E88E6183CA"),
                    "amf", BCON_UTF8("8000"),
                "}",
                "slice", "[", "{",
                    "sst", BCON_INT32(1), "session", "[", "]",
                "}", "]"), false));
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(
                BCON_NEW("imsi", BCON_UTF8("001010123456789")), false));
}

static bson_t *new_subscriber_with_sessions(int num_of_session)
{
    bson_t slice_list, slice, session_list;
    int i;
    bson_t *subscriber = BCON_NEW(
        "imsi", BCON_UTF8("001010123456789"),
        "security", "{",
            "k", BCON_UTF8("465B5CE8B199B49FAA5F0A2EE238A6BC"),
            "opc", BCON_UTF8("E8ED289DEBA952E4283B54E88E6183CA"),
            "amf", BCON_UTF8("8000"),
        "}");

    BSON_APPEND_ARRAY_BEGIN(subscriber, "slice", &slice_list);
    BSON_APPEND_DOCUMENT_BEGIN(&slice_list, "0", &slice);
    BSON_APPEND_INT32(&slice, "sst", 1);
    BSON_APPEND_ARRAY_BEGIN(&slice, "session", &session_list);

    for (i = 0; i < num_of_session; i++) {
        char key[16], name[16];
        bson_t *session = NULL;

        ogs_snprintf(key, sizeof(key), "%d", i);
        ogs_snprintf(name, sizeof(name), "dnn%d", i);

        session = new_session(name, 1, 1);
        BSON_APPEND_DOCUMENT(&session_list, key, session);
        bson_destroy(session);
    }

    bson_append_array_end(&slice, &session_list);
    bson_append_document_end(&slice_list, &slice);
    bson_append_array_end(subscriber, &slice_list);

    return subscriber;
}

/* The maximum number of DNNs is valid. One more rejects the subscriber, and
 * the last DNN is not left out silently. */
static void mongodb_too_many_sessions(abts_case *tc, void *data)
{
    int last = OGS_MAX_NUM_OF_SESS - 1;
    char key[64], name[16];
    bson_t *document = NULL;

    ogs_snprintf(key, sizeof(key), "slice.0.session.%d.name", last);
    ogs_snprintf(name, sizeof(name), "dnn%d", last);

    document = check_subscriber(
            new_subscriber_with_sessions(OGS_MAX_NUM_OF_SESS), true);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_STR_EQUAL(tc, name, string_of(document, key));
        bson_destroy(document);
    }

    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(
            new_subscriber_with_sessions(OGS_MAX_NUM_OF_SESS + 1), false));
}

/* One IFC with a service point trigger. The arguments are the choices in it. */
static bson_t *new_ifc(const char *method, const char *request_uri)
{
    bson_t *spt = bson_new();

    if (method)
        BSON_APPEND_UTF8(spt, "method", method);
    if (request_uri)
        BSON_APPEND_UTF8(spt, "request_uri", request_uri);

    bson_t *result = BCON_NEW(
        "priority", BCON_INT32(0),
        "trigger_point", "{",
            "condition_type_cnf", BCON_INT32(1),
            "spt", "[", BCON_DOCUMENT(spt), "]",
        "}",
        "application_server", "{",
            "server_name", BCON_UTF8("sip:as.localdomain"),
        "}");

    /* BCON_DOCUMENT copies it */
    bson_destroy(spt);

    return result;
}

static bson_t *new_subscriber_with_ifc(bson_t *ifc)
{
    bson_t *source = new_subscriber(NULL, 1, 1);
    bson_t array;

    BSON_APPEND_ARRAY_BEGIN(source, "ifc", &array);
    BSON_APPEND_DOCUMENT(&array, "0", ifc);
    bson_append_array_end(source, &array);
    bson_destroy(ifc);

    return source;
}

/* Only op and opc can be used together. A trigger needs exactly one. */
static void mongodb_choices(abts_case *tc, void *data)
{
    /* One condition is valid */
    bson_t *document = check_subscriber(
            new_subscriber_with_ifc(new_ifc("INVITE", NULL)), true);

    ABTS_PTR_NOTNULL(tc, document);
    if (document)
        bson_destroy(document);

    /* Two conditions, and none */
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(
            new_subscriber_with_ifc(new_ifc("INVITE", "sip:a@b")), false));
    ABTS_PTR_EQUAL(tc, NULL, check_subscriber(
            new_subscriber_with_ifc(new_ifc(NULL, NULL)), false));
}

/* mme_host, mme_realm and purge_flag are optional runtime metadata */
static void mongodb_runtime_metadata(abts_case *tc, void *data)
{
    bson_t *source = new_subscriber(NULL, 1, 1);
    bson_t *document = NULL;

    /* An empty list is the same as no value, as in new_subscriber(). Another
     * type is ignored, and the subscriber is still valid. */
    ABTS_TRUE(tc, BSON_APPEND_INT32(source, "mme_host", 1));
    ABTS_TRUE(tc, BSON_APPEND_BOOL(source, "purge_flag", true));

    document = check_subscriber(source, false);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_TRUE(tc, !has_key(document, "mme_host"));
        ABTS_TRUE(tc, !has_key(document, "mme_realm"));
        ABTS_TRUE(tc, has_key(document, "purge_flag"));
        bson_destroy(document);
    }

    /* A string for purge_flag is ignored, and a real string is kept */
    source = new_subscriber(NULL, 1, 1);
    ABTS_TRUE(tc, BSON_APPEND_UTF8(source, "purge_flag", "true"));
    ABTS_TRUE(tc, BSON_APPEND_UTF8(source, "mme_host", "mme.localdomain"));
    document = check_subscriber(source, false);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_TRUE(tc, !has_key(document, "purge_flag"));
        ABTS_STR_EQUAL(tc, "mme.localdomain", string_of(document, "mme_host"));
        bson_destroy(document);
    }

    /* A nonempty list of scalars of the right type is legacy data. It is
     * ignored without an error, and not promoted to a scalar. */
    source = new_subscriber(NULL, 1, 1);
    {
        bson_t array;

        ABTS_TRUE(tc, BSON_APPEND_ARRAY_BEGIN(source, "mme_host", &array));
        ABTS_TRUE(tc, BSON_APPEND_UTF8(&array, "0", "mme.localdomain"));
        ABTS_TRUE(tc, bson_append_array_end(source, &array));
        ABTS_TRUE(tc, BSON_APPEND_ARRAY_BEGIN(source, "purge_flag", &array));
        ABTS_TRUE(tc, BSON_APPEND_BOOL(&array, "0", true));
        ABTS_TRUE(tc, bson_append_array_end(source, &array));
    }
    /* valid is true, so the log is not silenced */
    document = check_subscriber(source, true);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_TRUE(tc, !has_key(document, "mme_host"));
        ABTS_TRUE(tc, !has_key(document, "purge_flag"));
        bson_destroy(document);
    }

    /* A list with an element of another type is ignored too, with an error
     * in the log. The subscriber is still valid. */
    source = new_subscriber(NULL, 1, 1);
    {
        bson_t array;

        ABTS_TRUE(tc, BSON_APPEND_ARRAY_BEGIN(source, "mme_host", &array));
        ABTS_TRUE(tc, BSON_APPEND_UTF8(&array, "0", "mme.localdomain"));
        ABTS_TRUE(tc, BSON_APPEND_INT32(&array, "1", 1));
        ABTS_TRUE(tc, bson_append_array_end(source, &array));
    }
    document = check_subscriber(source, false);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_TRUE(tc, !has_key(document, "mme_host"));
        bson_destroy(document);
    }
}

/* Each ARP value of the second DNN is checked by itself. An invalid one
 * rejects the subscriber although the first DNN is valid. A missing one is
 * left out, because EPC has a default. */
static void mongodb_arp_fields(abts_case *tc, void *data)
{
    bson_t *document = NULL;

    ABTS_PTR_EQUAL(tc, NULL,
            check_subscriber(new_subscriber(NULL, 3, 0), false));
    ABTS_PTR_EQUAL(tc, NULL,
            check_subscriber(new_subscriber(NULL, 0, 258), false));

    document = check_subscriber(new_subscriber(NULL, 0, 2), true);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_TRUE(tc, !has_key(document, IMS_ARP "pre_emption_capability"));
        ABTS_INT_EQUAL(tc, 2,
                int32_of(document, IMS_ARP "pre_emption_vulnerability"));
        bson_destroy(document);
    }

    document = check_subscriber(new_subscriber(NULL, 2, 0), true);
    ABTS_PTR_NOTNULL(tc, document);
    if (document) {
        ABTS_INT_EQUAL(tc, 2,
                int32_of(document, IMS_ARP "pre_emption_capability"));
        ABTS_TRUE(tc, !has_key(document, IMS_ARP "pre_emption_vulnerability"));
        bson_destroy(document);
    }
}

abts_suite *test_dbi_subscriber(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, subscriber_query, NULL);
    abts_run_test(suite, session_data_unsupported_supi, NULL);
    abts_run_test(suite, valid_mongodb_subscriber, NULL);
    abts_run_test(suite, invalid_mongodb_subscriber, NULL);
    abts_run_test(suite, mongodb_too_many_sessions, NULL);
    abts_run_test(suite, mongodb_choices, NULL);
    abts_run_test(suite, mongodb_runtime_metadata, NULL);
    abts_run_test(suite, mongodb_arp_fields, NULL);

    return suite;
}
