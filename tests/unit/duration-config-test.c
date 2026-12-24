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

#include "ogs-runtime.h"
#include "core/abts.h"

/*
 * time.message.duration and time.handover.duration are milliseconds.
 * They were read with atoll(), which took "100ms" as 100, "-1" as a
 * negative duration and "abc" as 0 (Issues #5343).
 */
typedef struct duration_case_s {
    const char *value;
    uint64_t min_msec;
    uint64_t max_msec;
    bool ok;
    ogs_time_t expected;
} duration_case_t;

static const duration_case_t cases[] = {
    /* The bounds used for time.message.duration */
    { "1", 1, INT32_MAX - 1000, true, 1000 },
    { "10000", 1, INT32_MAX - 1000, true, 10000000 },
    { "2147482647", 1, INT32_MAX - 1000, true, 2147482647LL * 1000 },
    { "0", 1, INT32_MAX - 1000, false, 0 },
    { "2147482648", 1, INT32_MAX - 1000, false, 0 },

    /* The bounds used for time.handover.duration: zero means no delay */
    { "0", 0, INT32_MAX, true, 0 },
    { "300", 0, INT32_MAX, true, 300000 },
    { "2147483647", 0, INT32_MAX, true, 2147483647LL * 1000 },
    { "2147483648", 0, INT32_MAX, false, 0 },

    /* Anything but a whole decimal number is rejected */
    { NULL, 0, INT32_MAX, false, 0 },
    { "", 0, INT32_MAX, false, 0 },
    { "100ms", 0, INT32_MAX, false, 0 },
    { "-1", 0, INT32_MAX, false, 0 },
    { "+1", 0, INT32_MAX, false, 0 },
    { " 1", 0, INT32_MAX, false, 0 },
    { "0x10", 0, INT32_MAX, false, 0 },
    { "18446744073709551616", 0, INT32_MAX, false, 0 },
};

static void duration_config_test(abts_case *tc, void *data)
{
    const duration_case_t *test = data;
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e config_level =
        ogs_log_get_domain_level(__ogs_config_domain);
    ogs_time_t duration = 42;
    int rv;

    /* Silence only the errors that a rejected value is expected to log */
    if (test->ok == false) {
        ogs_log_set_domain_level(core, OGS_LOG_FATAL);
        ogs_log_set_domain_level(__ogs_config_domain, OGS_LOG_FATAL);
    }
    rv = ogs_config_parse_duration_msec(&duration, "test", "duration",
            test->value, test->min_msec, test->max_msec);
    ogs_log_set_domain_level(__ogs_config_domain, config_level);
    ogs_log_set_domain_level(core, core_level);

    if (test->ok) {
        ABTS_INT_EQUAL(tc, OGS_OK, rv);
        ABTS_TRUE(tc, duration == test->expected);
    } else {
        /* A rejected value must not replace the previous duration */
        ABTS_INT_EQUAL(tc, OGS_ERROR, rv);
        ABTS_TRUE(tc, duration == 42);
    }
}

abts_suite *test_duration_config(abts_suite *suite)
{
    unsigned int i;

    suite = ADD_SUITE(suite)

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++)
        abts_run_test(suite, duration_config_test, (void *)&cases[i]);

    return suite;
}
