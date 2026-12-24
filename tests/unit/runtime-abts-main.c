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

#include "ogs-core.h"
#include "core/abts.h"

abts_suite *test_runtime_init(abts_suite *suite);
abts_suite *test_runtime_external_file(abts_suite *suite);

const struct testlist {
    abts_suite *(*func)(abts_suite *suite);
} alltests[] = {
    {test_runtime_init},
    {test_runtime_external_file},
    {NULL},
};

/* Each test case initializes and terminates the core library through
 * ogs_runtime_initialize(), so main() must not do it. */
int main(int argc, const char *const argv[])
{
    int rv, i;
    const char *argv_out[argc+3]; /* '-e error' is always added */
    abts_suite *suite = NULL;

    rv = abts_main(argc, argv, argv_out);
    if (rv != OGS_OK) return rv;

    for (i = 0; alltests[i].func; i++)
        suite = alltests[i].func(suite);

    return abts_report(suite);
}
