/*
 * Copyright (C) 2019-2023 by Sukchan Lee <acetcom@gmail.com>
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

#include <unistd.h>

#include "ogs-runtime.h"
#include "core/abts.h"

typedef struct pool_case_s {
    const char *config;
    uint64_t ue;
    uint64_t peer;
    uint64_t gtp_node;
} pool_case_t;

static const pool_case_t pool_cases[] = {
    /* The default values are used without global.max */
    { "logger: {}\n", 1024, 64, 64 },
    { "global: { max: { ue: 100, peer: 10 } }\n", 100, 10, 10 },
    { "global: { max: { ue: 100, peer: 10, gtp_peer: 20 } }\n", 100, 10, 20 },
};

/* Start with a configuration file that has this content, as a daemon does */
static bool start(abts_case *tc, const char *config)
{
    static char path[] = "/tmp/open5gs-runtime-unit-XXXXXX";
    const char *argv[] = { "runtime-unit", "-c", path, NULL };
    FILE *file = NULL;
    bool written = false;
    int fd, rv;

    ogs_cpystrn(path, "/tmp/open5gs-runtime-unit-XXXXXX", sizeof(path));

    fd = mkstemp(path);
    ABTS_TRUE(tc, fd >= 0);
    if (fd < 0)
        return false;

    file = fdopen(fd, "w");
    if (file) {
        written = fputs(config, file) != EOF;
        if (fclose(file) != 0)
            written = false;
    } else {
        close(fd);
    }
    ABTS_TRUE(tc, written);
    if (!written) {
        unlink(path);
        return false;
    }

    ogs_core()->log.level = OGS_LOG_ERROR;
    rv = ogs_runtime_initialize(NULL, NULL, argv);
    unlink(path);

    /* The configurations of these tests are valid. After a failure, the
     * libraries cannot be initialized again. */
    ogs_assert(rv == OGS_OK);

    return true;
}

static void pool_test(abts_case *tc, void *data)
{
    const pool_case_t *test = data;

    if (!start(tc, test->config))
        return;

    ABTS_TRUE(tc, ogs_runtime()->pool.sess == test->ue * OGS_MAX_NUM_OF_SESS);
    ABTS_TRUE(tc, ogs_runtime()->pool.timer == test->ue * 16);
    ABTS_TRUE(tc, ogs_runtime()->pool.message == test->ue * 32);
    ABTS_TRUE(tc, ogs_runtime()->pool.nf == test->peer);
    ABTS_TRUE(tc, ogs_runtime()->pool.nf_service == test->peer * 16);
    ABTS_TRUE(tc, ogs_runtime()->pool.gtp_node == test->gtp_node);

    ogs_runtime_terminate();
}

/* `app` in logger.domain selects both the config and runtime domains */
static void app_log_domain_test(abts_case *tc, void *data)
{
    int core;

    if (!start(tc, "logger: { level: fatal, domain: \"sbi, app\" }\n"))
        return;

    core = ogs_log_get_domain_id("core");
    ABTS_INT_EQUAL(tc, OGS_LOG_ERROR, ogs_log_get_domain_level(core));
    ABTS_INT_EQUAL(tc, OGS_LOG_FATAL,
            ogs_log_get_domain_level(__ogs_config_domain));
    ABTS_INT_EQUAL(tc, OGS_LOG_FATAL,
            ogs_log_get_domain_level(__ogs_runtime_domain));

    ogs_runtime_terminate();
}

/* A name that only contains `app` is another domain */
static void other_log_domain_test(abts_case *tc, void *data)
{
    if (!start(tc, "logger: { level: fatal, domain: \"myapp,apps\" }\n"))
        return;

    ABTS_INT_EQUAL(tc, OGS_LOG_ERROR,
            ogs_log_get_domain_level(__ogs_config_domain));
    ABTS_INT_EQUAL(tc, OGS_LOG_ERROR,
            ogs_log_get_domain_level(__ogs_runtime_domain));

    ogs_runtime_terminate();
}

abts_suite *test_runtime_init(abts_suite *suite)
{
    int i;

    suite = ADD_SUITE(suite)

    for (i = 0; i < OGS_ARRAY_SIZE(pool_cases); i++)
        abts_run_test(suite, pool_test, (void *)&pool_cases[i]);
    abts_run_test(suite, app_log_domain_test, NULL);
    abts_run_test(suite, other_log_domain_test, NULL);

    return suite;
}
