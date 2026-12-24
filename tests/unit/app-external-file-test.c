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

    /* Silence only the errors that a rejected file is expected to log */
    ogs_core()->log.level = expect_ok ? OGS_LOG_ERROR : OGS_LOG_NONE;

    return ogs_app_initialize(NULL, NULL, argv);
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
        app_stop(rv);
    }

    unlink(config_path);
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
    unsigned int i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, no_external_file_test, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++)
        abts_run_test(suite, external_file_test, (void *)&cases[i]);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_paths); i++)
        abts_run_test(suite, invalid_path_test, (void *)invalid_paths[i]);

    return suite;
}
