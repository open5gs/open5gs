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

#include "ogs-dbi.h"
#include "core/abts.h"

#define PEI "imeisv-4901542032375186"
#define OTHER_PEI "imei-490154203237518"

/* Load an equipment file with this content. Return what
 * ogs_dbi_equipment_file_init() returns. On success, the caller calls
 * ogs_dbi_equipment_file_final(). */
static int load(abts_case *tc, const char *content, int expected)
{
    char path[] = "/tmp/open5gs-unit-XXXXXX";
    FILE *file = NULL;
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e config_level =
        ogs_log_get_domain_level(__ogs_config_domain);
    ogs_log_level_e dbi_level = ogs_log_get_domain_level(__ogs_dbi_domain);
    bool written;
    int fd, rv;

    fd = mkstemp(path);
    ABTS_TRUE(tc, fd >= 0);
    if (fd < 0)
        return OGS_ERROR;

    file = fdopen(fd, "w");
    ABTS_PTR_NOTNULL(tc, file);
    if (!file) {
        close(fd);
        unlink(path);
        return OGS_ERROR;
    }
    written = fputs(content, file) != EOF;
    if (fclose(file) != 0)
        written = false;
    ABTS_TRUE(tc, written);

    /* Silence only the errors that a rejected file is expected to log */
    if (expected != OGS_OK) {
        ogs_log_set_domain_level(core, OGS_LOG_NONE);
        ogs_log_set_domain_level(__ogs_config_domain, OGS_LOG_NONE);
        ogs_log_set_domain_level(__ogs_dbi_domain, OGS_LOG_NONE);
    }
    rv = ogs_dbi_equipment_file_init(path);
    ogs_log_set_domain_level(core, core_level);
    ogs_log_set_domain_level(__ogs_config_domain, config_level);
    ogs_log_set_domain_level(__ogs_dbi_domain, dbi_level);

    /* The records must not need the file anymore */
    unlink(path);

    ABTS_INT_EQUAL(tc, expected, rv);

    return rv;
}

/* Check the record that is found. matched_supi is NULL if it has no SUPI. */
static void check(abts_case *tc, const char *supi, const char *pei,
        ogs_dbi_eir_status_t status, const char *matched_supi)
{
    ogs_dbi_eir_record_t record;
    int rv;

    rv = ogs_dbi_eir_check_equipment(supi, pei, &record);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    if (rv != OGS_OK)
        return;

    ABTS_STR_EQUAL(tc, pei, record.pei);
    ABTS_INT_EQUAL(tc, status, record.status);
    if (matched_supi)
        ABTS_STR_EQUAL(tc, matched_supi, record.supi);
    else
        ABTS_PTR_EQUAL(tc, NULL, record.supi);

    ogs_dbi_eir_record_free(&record);
}

static void check_not_found(abts_case *tc, const char *supi, const char *pei)
{
    ogs_dbi_eir_record_t record;

    ABTS_INT_EQUAL(tc, OGS_NOTFOUND,
            ogs_dbi_eir_check_equipment(supi, pei, &record));
    ABTS_PTR_EQUAL(tc, NULL, record.pei);
    ABTS_PTR_EQUAL(tc, NULL, record.supi);
}

static void lookup_test(abts_case *tc, void *data)
{
    /* The entry with a SUPI must be used, although it is not the first */
    static const char *content =
        "equipment:\n"
        "  - { pei: " PEI ", status: WHITELISTED }\n"
        "  - { pei: " PEI ", supi: 999700000000001, status: BLACKLISTED }\n"
        "  - { pei: " OTHER_PEI ", supi: 999700000000001,\n"
        "      status: GREYLISTED }\n";
    const char *supi = "imsi-999700000000001";
    const char *other_supi = "imsi-999700000000002";

    if (load(tc, content, OGS_OK) != OGS_OK)
        return;

    check(tc, supi, PEI, OGS_DBI_EIR_STATUS_BLACKLISTED, supi);
    check(tc, other_supi, PEI, OGS_DBI_EIR_STATUS_WHITELISTED, NULL);
    check(tc, NULL, PEI, OGS_DBI_EIR_STATUS_WHITELISTED, NULL);

    /* This PEI has no entry without a SUPI */
    check(tc, supi, OTHER_PEI, OGS_DBI_EIR_STATUS_GREYLISTED, supi);
    check_not_found(tc, other_supi, OTHER_PEI);
    check_not_found(tc, NULL, OTHER_PEI);

    check_not_found(tc, supi, "imeisv-4901542032375187");

    ogs_dbi_equipment_file_final();
}

/* Without equipment_file and db_uri, all equipment is unknown. MongoDB is not
 * initialized, so it must not be used. */
static void no_data_source_test(abts_case *tc, void *data)
{
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_equipment_file_init(NULL));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_eir_init());

    check_not_found(tc, "imsi-999700000000001", PEI);
    check_not_found(tc, NULL, PEI);

    ogs_dbi_equipment_file_final();
    ogs_dbi_equipment_file_final();
}

/* A rejected file must not leave the entries before the invalid one */
static void invalid_equipment_test(abts_case *tc, void *data)
{
    const char *content = data;

    if (load(tc, content, OGS_ERROR) == OGS_OK) {
        ogs_dbi_equipment_file_final();
        return;
    }

    check_not_found(tc, NULL, PEI);
}

abts_suite *test_dbi_equipment_file(abts_suite *suite)
{
#define VALID "equipment:\n  - { pei: " PEI ", status: WHITELISTED }\n"
    static const char *const invalid_equipment[] = {
        /* No pei and no status */
        VALID "  - { status: WHITELISTED }\n",
        VALID "  - { pei: " OTHER_PEI " }\n",
        /* A PEI without a prefix, with a digit less, and of another type */
        VALID "  - { pei: 490154203237518, status: WHITELISTED }\n",
        VALID "  - { pei: imei-49015420323751, status: WHITELISTED }\n",
        VALID "  - { pei: mac-001122334455, status: WHITELISTED }\n",
        /* A SUPI with a prefix, and a short one */
        VALID "  - { pei: " OTHER_PEI ", supi: imsi-999700000000001,\n"
            "      status: WHITELISTED }\n",
        VALID "  - { pei: " OTHER_PEI ", supi: 99970, status: WHITELISTED }\n",
        /* An unknown status, and one in lower case */
        VALID "  - { pei: " OTHER_PEI ", status: BLOCKED }\n",
        VALID "  - { pei: " OTHER_PEI ", status: whitelisted }\n",
        /* An unknown key */
        VALID "  - { pei: " OTHER_PEI ", status: WHITELISTED, imei: 1 }\n",
        /* The same PEI twice, without and with the same SUPI */
        VALID "  - { pei: " PEI ", status: BLACKLISTED }\n",
        VALID
            "  - { pei: " PEI ", supi: 999700000000001, status: WHITELISTED }\n"
            "  - { pei: " PEI ", supi: 999700000000001, status: GREYLISTED }\n",
        /* Another top-level key, and a value that is not a list */
        VALID "subscriber: []\n",
        "equipment: { pei: " PEI ", status: WHITELISTED }\n",
    };
    unsigned int i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, lookup_test, NULL);
    abts_run_test(suite, no_data_source_test, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_equipment); i++)
        abts_run_test(suite,
                invalid_equipment_test, (void *)invalid_equipment[i]);

    return suite;
}
