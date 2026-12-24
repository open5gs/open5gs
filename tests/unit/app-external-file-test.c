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

#include <unistd.h>

#include "ogs-app.h"
#include "ogs-dbi.h"
#include "core/abts.h"

#define PATH_TEMPLATE "/tmp/open5gs-app-unit-XXXXXX"

/*
 * subscriber_file and policy_file in the main configuration file name
 * other YAML files, which are read when a daemon starts. A daemon must not
 * start with a file that it cannot use.
 */
typedef struct external_file_case_s {
    const char *key;        /* Key in the main configuration file */
    const char *content;    /* Content of the external file */
    bool ok;
} external_file_case_t;

static const external_file_case_t cases[] = {
    { "subscriber_file", "subscriber:\n  - supi: \"999700000000001\"\n", true },
    { "policy_file", "policy:\n  - slice: []\n", true },
    { "policy_file", "qos_profiles: []\npolicy: []\n", true },

    /* An empty list is allowed */
    { "subscriber_file", "subscriber: []\n", true },

    /* The file is empty, is not YAML, or is not a mapping */
    { "subscriber_file", "", false },
    { "subscriber_file", "subscriber: [\n", false },
    { "subscriber_file", "- subscriber\n", false },

    /* An alias without its anchor, and an anchor defined twice.
     * These errors used to abort the daemon. */
    { "subscriber_file", "subscriber: *missing\n", false },
    { "policy_file", "policy: &a []\nqos_profiles: &a []\n", false },

    /* The value is not a list of mappings */
    { "subscriber_file", "subscriber:\n", false },
    { "subscriber_file", "subscriber:\n  supi: \"999700000000001\"\n", false },
    { "subscriber_file", "subscriber:\n  - \"999700000000001\"\n", false },
    { "policy_file", "policy: []\nqos_profiles: 1\n", false },

    /* The required key is missing */
    { "policy_file", "qos_profiles: []\n", false },

    /* Unknown, misplaced and repeated keys, and a key that is not a scalar */
    { "subscriber_file", "subscriber: []\nsubscribers: []\n", false },
    { "subscriber_file", "subscriber: []\nqos_profiles: []\n", false },
    { "policy_file", "policy: []\npolicy: []\n", false },
    { "policy_file", "policy: []\n[a]: []\n", false },
};

/* Create a file and store its name in path, which holds PATH_TEMPLATE */
static bool write_file(char *path, const char *content)
{
    FILE *file = NULL;
    bool ok;
    int fd;

    fd = mkstemp(path);
    if (fd < 0) return false;

    file = fdopen(fd, "w");
    if (!file) {
        close(fd);
        return false;
    }

    ok = fputs(content, file) != EOF;
    if (fclose(file) != 0) ok = false;

    return ok;
}

/* Start with the configuration file, as a daemon does */
static int app_start(char *config_path, bool expect_ok)
{
    const char *argv[] = { "app-unit", "-c", config_path, NULL };
    int rv;

    /* Silence only the errors that a rejected file is expected to log */
    ogs_core()->log.level = expect_ok ? OGS_LOG_ERROR : OGS_LOG_NONE;

    rv = ogs_app_initialize(NULL, NULL, argv);
    if (rv == OGS_OK)
        ogs_log_install_domain(
                &__ogs_dbi_domain, "dbi", ogs_core()->log.level);

    return rv;
}

static void app_stop(int rv)
{
    if (rv == OGS_OK) {
        ogs_app_terminate();
        return;
    }

    /* A rejected file stops ogs_app_initialize() before it creates the
     * default packet buffer pool, so ogs_app_terminate() cannot be used. */
    ogs_app_config_final();
    ogs_app_context_final();
    ogs_core_terminate();
}

static void external_file_test(abts_case *tc, void *data)
{
    const external_file_case_t *test = data;
    char external_path[] = PATH_TEMPLATE;
    char config_path[] = PATH_TEMPLATE;
    char config[256];
    bool external_written, config_written = false;
    int rv;

    external_written = write_file(external_path, test->content);
    if (external_written) {
        ogs_snprintf(config, sizeof(config), "%s: %s\n",
                test->key, external_path);
        config_written = write_file(config_path, config);
    }
    ABTS_TRUE(tc, external_written);
    ABTS_TRUE(tc, config_written);

    if (config_written) {
        rv = app_start(config_path, test->ok);
        ABTS_INT_EQUAL(tc, test->ok ? OGS_OK : OGS_ERROR, rv);

        if (rv == OGS_OK) {
            /* Only the configured file is loaded */
            bool subscriber = !strcmp(test->key, "subscriber_file");

            ABTS_TRUE(tc,
                    (ogs_app()->subscriber_document != NULL) == subscriber);
            ABTS_TRUE(tc,
                    (ogs_app()->policy_document != NULL) == !subscriber);
        }
        app_stop(rv);
    }

    unlink(external_path);
    unlink(config_path);
}

/* The path is empty, is not a scalar, names a missing file, or is an alias
 * without its anchor */
static void invalid_path_test(abts_case *tc, void *data)
{
    const char *config = data;
    char config_path[] = PATH_TEMPLATE;
    bool config_written;
    int rv;

    config_written = write_file(config_path, config);
    ABTS_TRUE(tc, config_written);

    if (config_written) {
        rv = app_start(config_path, false);
        ABTS_INT_EQUAL(tc, OGS_ERROR, rv);
        app_stop(rv);
    }

    unlink(config_path);
}

/* Without the options, nothing changes */
static void no_external_file_test(abts_case *tc, void *data)
{
    char config_path[] = PATH_TEMPLATE;
    bool config_written;
    int rv;

    config_written = write_file(config_path,
            "db_uri: mongodb://localhost/open5gs\n");
    ABTS_TRUE(tc, config_written);

    if (config_written) {
        rv = app_start(config_path, true);
        ABTS_INT_EQUAL(tc, OGS_OK, rv);
        ABTS_PTR_EQUAL(tc, NULL, ogs_app()->subscriber_document);
        ABTS_PTR_EQUAL(tc, NULL, ogs_app()->policy_document);

        rv = ogs_dbi_parse_policy_file();
        ABTS_INT_EQUAL(tc, OGS_OK, rv);
        ABTS_INT_EQUAL(tc, 0, ogs_list_count(&ogs_local_conf()->policy_list));

        app_stop(OGS_OK);
    }

    unlink(config_path);
}

/* A slice with one session. The tests find it by its 5QI/QCI. */
#define SLICE(sst, default_indicator, qos_index) \
    "      - sst: " sst "\n" \
    "        default_indicator: " default_indicator "\n" \
    "        session:\n" \
    "          - name: internet\n" \
    "            type: 3\n" \
    "            ambr:\n" \
    "              downlink: { value: 1, unit: 3 }\n" \
    "              uplink: { value: 1, unit: 3 }\n" \
    "            qos:\n" \
    "              index: " qos_index "\n" \
    "              arp:\n" \
    "                priority_level: 8\n" \
    "                pre_emption_vulnerability: 1\n" \
    "                pre_emption_capability: 1\n"

#define SUPI_RANGE \
    "  - supi_range: \"999700000000001-999700000000010\"\n"

#define SUPI_RANGE_LIST_4 \
    "      - \"1-2\"\n" \
    "      - \"1-2\"\n" \
    "      - \"1-2\"\n" \
    "      - \"1-2\"\n"

/* Start with policy_file set to a new file with this content. The caller
 * calls app_stop() if this returns true. */
static bool start_with_policy_file(
        abts_case *tc, const char *content, bool expect_ok)
{
    static char config_path[sizeof(PATH_TEMPLATE)]; /* ogs_app()->file */
    char policy_path[] = PATH_TEMPLATE;
    char config[256];
    bool written;
    int rv = OGS_ERROR;

    ogs_cpystrn(config_path, PATH_TEMPLATE, sizeof(config_path));

    written = write_file(policy_path, content);
    if (written) {
        ogs_snprintf(config, sizeof(config),
                "policy_file: %s\n", policy_path);
        written = write_file(config_path, config);
    }
    ABTS_TRUE(tc, written);

    if (written) {
        rv = app_start(config_path, expect_ok);
        ABTS_INT_EQUAL(tc, OGS_OK, rv);
        if (rv != OGS_OK)
            app_stop(rv);
    }

    /* Both files have been read */
    unlink(policy_path);
    unlink(config_path);

    return rv == OGS_OK;
}

/* Return the 5QI/QCI of the session that is found, or 0 if there is none */
static int find_qos_index(const char *supi,
        const ogs_plmn_id_t *plmn_id, const ogs_s_nssai_t *s_nssai)
{
    ogs_session_data_t session_data;
    int qos_index = 0;

    if (!ogs_app_policy_conf_find(supi, plmn_id))
        return 0;

    memset(&session_data, 0, sizeof(session_data));
    if (ogs_app_config_session_data(
                supi, plmn_id, s_nssai, "internet", &session_data) == OGS_OK)
        qos_index = session_data.session.qos.index;
    OGS_SESSION_DATA_FREE(&session_data);

    return qos_index;
}

static void policy_lookup_test(abts_case *tc, void *data)
{
    static const char *content =
        "policy:\n"
        "  - plmn_id: { mcc: 001, mnc: 01 }\n"
        "    slice:\n"
        SLICE("1", "true", "5")
        SUPI_RANGE
        "    slice:\n"
        SLICE("1", "false", "8")
        SLICE("2", "true", "9");
    const char *supi = "imsi-999700000000001";
    ogs_plmn_id_t plmn_id;
    ogs_s_nssai_t s_nssai;
    int rv;

    if (!start_with_policy_file(tc, content, true))
        return;

    rv = ogs_dbi_parse_policy_file();
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&ogs_local_conf()->policy_list));

    /* The PCRF has neither a PLMN nor an S-NSSAI. The policy for one PLMN is
     * skipped, and the default slice is used although it is not the first. */
    ABTS_INT_EQUAL(tc, 9, find_qos_index(supi, NULL, NULL));

    /* The PCF selects the slice */
    s_nssai.sst = 1;
    s_nssai.sd.v = OGS_S_NSSAI_NO_SD_VALUE;
    ABTS_INT_EQUAL(tc, 8, find_qos_index(supi, NULL, &s_nssai));

    /* The policy for this PLMN comes first in the file */
    ogs_plmn_id_build(&plmn_id, 1, 1, 2);
    ABTS_INT_EQUAL(tc, 5, find_qos_index(supi, &plmn_id, &s_nssai));

    /* Neither the PLMN nor the SUPI matches */
    ogs_plmn_id_build(&plmn_id, 315, 10, 3);
    ABTS_INT_EQUAL(tc, 0,
            find_qos_index("imsi-999700000000011", &plmn_id, &s_nssai));

    app_stop(OGS_OK);
}

static void invalid_policy_test(abts_case *tc, void *data)
{
    const char *content = data;
    int rv;

    if (!start_with_policy_file(tc, content, false))
        return;

    rv = ogs_dbi_parse_policy_file();
    ABTS_INT_EQUAL(tc, OGS_ERROR, rv);

    app_stop(OGS_OK);
}

/* An NF that already has a policy of its own must reject policy_file, also if
 * its own list is empty. The key can also be repeated in the configuration of
 * the NF. Reading policy_file twice gives the same state. */
static void policy_conflict_test(abts_case *tc, void *data)
{
    const char *content = data;
    ogs_yaml_iter_t iter;
    int num_of_policy;

    if (!start_with_policy_file(tc, content, false))
        return;

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_parse_policy_file());
    num_of_policy = ogs_list_count(&ogs_local_conf()->policy_list);

    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_policy_file());

    ogs_yaml_iter_init(&iter, ogs_app()->policy_document);
    ABTS_TRUE(tc, ogs_yaml_iter_next(&iter));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_policy_conf(&iter));

    ABTS_INT_EQUAL(tc, num_of_policy,
            ogs_list_count(&ogs_local_conf()->policy_list));

    app_stop(OGS_OK);
}

/* Without qos_profiles, each media type has a default mapping */
static void default_qos_candidates_test(abts_case *tc, void *data)
{
    uint8_t qos_index[OGS_APP_MAX_NUM_OF_QOS_CANDIDATE];

    if (!start_with_policy_file(tc, "policy: []\n", true))
        return;

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_parse_policy_file());

    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_AUDIO, qos_index));
    ABTS_INT_EQUAL(tc, 1, qos_index[0]);
    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_VIDEO, qos_index));
    ABTS_INT_EQUAL(tc, 2, qos_index[0]);
    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_CONTROL, qos_index));
    ABTS_INT_EQUAL(tc, 5, qos_index[0]);
    ABTS_INT_EQUAL(tc, 2, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_APPLICATION, qos_index));
    ABTS_INT_EQUAL(tc, 2, qos_index[0]);
    ABTS_INT_EQUAL(tc, 1, qos_index[1]);

    app_stop(OGS_OK);
}

static void qos_profiles_test(abts_case *tc, void *data)
{
    static const char *content =
        "policy: []\n"
        "qos_profiles:\n"
        "  - { reference: voice, media_type: audio, qos_index: 65 }\n"
        "  - { reference: data, qos_index: 9 }\n"
        "  - { media_type: application, qos_index: 69 }\n"
        /* Each of these entries is ignored */
        "  - { qos_index: 3 }\n"
        "  - { reference: unknown, media_type: text, qos_index: 3 }\n"
        "  - { reference: missing }\n"
        "  - { reference: range, qos_index: 256 }\n"
        "  - { reference: data, qos_index: 3 }\n"
        "  - { reference: repeated, media_type: audio, qos_index: 3 }\n";
    const ogs_app_qos_profile_t *qos_profile = NULL;
    uint8_t qos_index[OGS_APP_MAX_NUM_OF_QOS_CANDIDATE];

    if (!start_with_policy_file(tc, content, true))
        return;

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_parse_policy_file());
    ABTS_INT_EQUAL(tc, 3, ogs_local_conf()->num_of_qos_profile);

    qos_profile = ogs_app_qos_profile_find_by_reference("voice");
    ABTS_TRUE(tc, qos_profile && qos_profile->qos_index == 65);
    qos_profile = ogs_app_qos_profile_find_by_reference("data");
    ABTS_TRUE(tc, qos_profile && qos_profile->qos_index == 9);
    ABTS_TRUE(tc, !ogs_app_qos_profile_find_by_reference("repeated"));

    /* A profile replaces the default, including both for APPLICATION */
    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_AUDIO, qos_index));
    ABTS_INT_EQUAL(tc, 65, qos_index[0]);
    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_APPLICATION, qos_index));
    ABTS_INT_EQUAL(tc, 69, qos_index[0]);

    /* A media type without a profile keeps its default */
    ABTS_INT_EQUAL(tc, 1, ogs_app_qos_candidates_from_media_type(
                OGS_APP_MEDIA_TYPE_VIDEO, qos_index));
    ABTS_INT_EQUAL(tc, 2, qos_index[0]);

    app_stop(OGS_OK);
}

/* An NF that already has qos_profiles of its own must reject the ones in
 * policy_file. The policies are valid, so only qos_profiles can fail. */
static void qos_profiles_conflict_test(abts_case *tc, void *data)
{
    ogs_yaml_iter_t iter;
    const char *key = NULL;

    if (!start_with_policy_file(tc,
                "qos_profiles:\n"
                "  - { reference: data, qos_index: 9 }\n"
                "policy: []\n", false))
        return;

    /* Use the same profiles as the ones of the NF */
    ogs_yaml_iter_init(&iter, ogs_app()->policy_document);
    ABTS_TRUE(tc, ogs_yaml_iter_next(&iter));
    key = ogs_yaml_iter_key(&iter);
    ABTS_TRUE(tc, key && !strcmp(key, "qos_profiles"));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_app_parse_qos_profiles_conf(&iter));
    ABTS_INT_EQUAL(tc, 1, ogs_local_conf()->num_of_qos_profile);

    ABTS_TRUE(tc, !ogs_local_conf()->policy_presence);
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_policy_file());
    ABTS_INT_EQUAL(tc, 1, ogs_local_conf()->num_of_qos_profile);

    app_stop(OGS_OK);
}

abts_suite *test_app_external_file(abts_suite *suite)
{
    static const char *const invalid_paths[] = {
        "subscriber_file:\n",
        "policy_file: \"\"\n",
        "subscriber_file: [a.yaml]\n",
        "policy_file: /nonexistent/policy.yaml\n",
        "subscriber_file: *missing\n",
    };
    static const char *const invalid_policies[] = {
        /* Neither supi_range nor plmn_id */
        "policy:\n  - slice:\n" SLICE("1", "true", "9"),
        /* plmn_id without mnc, with an empty mnc, and without a value.
         * The policy must not fall back to supi_range alone. */
        "policy:\n" SUPI_RANGE
            "    plmn_id: { mcc: 001 }\n"
            "    slice:\n" SLICE("1", "true", "9"),
        "policy:\n" SUPI_RANGE
            "    plmn_id: { mcc: 001, mnc: \"\" }\n"
            "    slice:\n" SLICE("1", "true", "9"),
        "policy:\n" SUPI_RANGE
            "    plmn_id:\n"
            "    slice:\n" SLICE("1", "true", "9"),
        /* 17 ranges, one more than OGS_MAX_NUM_OF_SUPI_RANGE */
        "policy:\n  - supi_range:\n"
            SUPI_RANGE_LIST_4 SUPI_RANGE_LIST_4
            SUPI_RANGE_LIST_4 SUPI_RANGE_LIST_4
            "      - \"1-2\"\n"
            "    slice:\n" SLICE("1", "true", "9"),
        /* No slice, no default slice, and a slice without a session */
        "policy:\n" SUPI_RANGE,
        "policy:\n" SUPI_RANGE "    slice:\n" SLICE("1", "false", "9"),
        "policy:\n" SUPI_RANGE
            "    slice:\n      - sst: 1\n        default_indicator: true\n",
        /* A range that ends before it starts */
        "policy:\n  - supi_range: 999700000000010-999700000000001\n"
            "    slice:\n" SLICE("1", "true", "9"),
        /* An empty supi_range, which must not match every SUPI */
        "policy:\n  - supi_range: []\n"
            "    plmn_id: { mcc: 001, mnc: 01 }\n"
            "    slice:\n" SLICE("1", "true", "9"),
        /* An unknown key in the policy, and one in the slice */
        "policy:\n" SUPI_RANGE
            "    unknown: 1\n"
            "    slice:\n" SLICE("1", "true", "9"),
        "policy:\n" SUPI_RANGE
            "    slice:\n" SLICE("1", "true", "9")
            "        unknown: 1\n",
        /* A key that only a session in subscriber_file can have */
        "policy:\n" SUPI_RANGE
            "    slice:\n" SLICE("1", "true", "9")
            "            ue: { ipv4: 10.45.0.5 }\n",
        /* A repeated key, and a 5QI/QCI that is not supported */
        "policy:\n" SUPI_RANGE
            "    slice:\n" SLICE("1", "true", "9")
            "    slice:\n" SLICE("1", "true", "9"),
        "policy:\n" SUPI_RANGE "    slice:\n" SLICE("1", "true", "10"),
        /* The format of pcrf.policy, without slices */
        "policy:\n" SUPI_RANGE "    session:\n      - name: internet\n",
    };
    unsigned int i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, no_external_file_test, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++)
        abts_run_test(suite, external_file_test, (void *)&cases[i]);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_paths); i++)
        abts_run_test(suite, invalid_path_test, (void *)invalid_paths[i]);

    abts_run_test(suite, policy_lookup_test, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_policies); i++)
        abts_run_test(suite,
                invalid_policy_test, (void *)invalid_policies[i]);
    abts_run_test(suite, policy_conflict_test, (void *)
            "policy:\n" SUPI_RANGE "    slice:\n" SLICE("1", "true", "9"));
    abts_run_test(suite, policy_conflict_test, (void *)"policy: []\n");

    abts_run_test(suite, default_qos_candidates_test, NULL);
    abts_run_test(suite, qos_profiles_test, NULL);
    abts_run_test(suite, qos_profiles_conflict_test, NULL);

    return suite;
}
