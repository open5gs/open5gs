/*
 * Copyright (C) 2019-2025 by Sukchan Lee <acetcom@gmail.com>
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

#include "test-app.h"

/*
 * These tests remove a subscriber while the network functions are running.
 * This is only possible in MongoDB, because subscriber_file is read only when
 * they start.
 */
abts_suite *test_mongodb_attach(abts_suite *suite);
abts_suite *test_mongodb_registration(abts_suite *suite);

const struct testlist {
    abts_suite *(*func)(abts_suite *suite);
} alltests[] = {
    {test_mongodb_attach},
    {test_mongodb_registration},
    {NULL},
};

static void terminate(void)
{
    ogs_msleep(50);

    test_child_terminate();
    app_terminate();

    test_app_final();
    ogs_runtime_terminate();
}

static void initialize(const char *const argv[])
{
    int rv;

    rv = ogs_runtime_initialize(NULL, NULL, argv);
    ogs_assert(rv == OGS_OK);

    /* A subscriber in subscriber_file cannot be removed. Without this check,
     * the tests would go on with the subscriber and fail later. */
    ogs_assert(ogs_config()->db_uri);
    ogs_assert(!ogs_config()->subscriber_file);

    test_app_init();

    rv = app_initialize(argv);
    ogs_assert(rv == OGS_OK);
}

int main(int argc, const char *const argv[])
{
    int i;
    abts_suite *suite = NULL;

    atexit(terminate);
    test_app_run(argc, argv, "sample.yaml", initialize);

    for (i = 0; alltests[i].func; i++)
        suite = alltests[i].func(suite);

    return abts_report(suite);
}
