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

#include "mme/mme-fd-path.h"
#include "core/abts.h"

static void s6a_msisdn_test(abts_case *tc, void *data)
{
    /* 123456789012345, followed by what each case adds */
    const uint8_t number[] = { 0x21, 0x43, 0x65, 0x87, 0x09, 0x21, 0x43, 0xf5 };
    const struct {
        uint8_t extra[2];
        size_t extra_len;
        int rv;
    } cases[] = {
        { { 0, 0 }, 0, OGS_OK },
        { { 0xff, 0 }, 1, OGS_OK },
        { { 0xff, 0xff }, 2, OGS_OK },
        { { 0x12, 0 }, 1, OGS_ERROR },
        { { 0xff, 0x34 }, 2, OGS_ERROR },
    };
    const uint8_t short_number[] = { 0x21, 0x43, 0xf5, 0xff, 0xff };
    const uint8_t non_decimal[] = { 0x21, 0xa3 };
    const uint8_t padding[] = { 0xff, 0xff };

    uint8_t buf[sizeof(number) + 2];
    uint8_t msisdn[OGS_MAX_MSISDN_LEN];
    char bcd[OGS_MAX_MSISDN_BCD_LEN+1];
    int len;
    size_t i;
    ogs_log_level_e level = ogs_log_get_domain_level(__mme_log_domain);

    /* Suppress only the errors deliberately triggered by this test. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__mme_log_domain, OGS_LOG_FATAL);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        memcpy(buf, number, sizeof(number));
        memcpy(buf + sizeof(number), cases[i].extra, cases[i].extra_len);

        /* The number stored before is 98 */
        memset(msisdn, 0, sizeof(msisdn));
        msisdn[0] = 0x89;
        len = 1;
        ogs_cpystrn(bcd, "98", sizeof(bcd));

        ABTS_INT_EQUAL(tc, cases[i].rv,
                mme_s6a_store_msisdn(buf, sizeof(number) + cases[i].extra_len,
                    msisdn, &len, bcd));
        if (cases[i].rv == OGS_OK) {
            ABTS_STR_EQUAL(tc, "123456789012345", bcd);
            ABTS_INT_EQUAL(tc, sizeof(number), len);
            ABTS_TRUE(tc, !memcmp(msisdn, number, sizeof(number)));
        } else {
            ABTS_STR_EQUAL(tc, "98", bcd);
            ABTS_INT_EQUAL(tc, 1, len);
            ABTS_INT_EQUAL(tc, 0x89, msisdn[0]);
        }
    }

    ABTS_INT_EQUAL(tc, OGS_OK,
            mme_s6a_store_msisdn(short_number, sizeof(short_number),
                msisdn, &len, bcd));
    ABTS_STR_EQUAL(tc, "12345", bcd);
    ABTS_INT_EQUAL(tc, 3, len);

    ABTS_INT_EQUAL(tc, OGS_ERROR,
            mme_s6a_store_msisdn(non_decimal, sizeof(non_decimal),
                msisdn, &len, bcd));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            mme_s6a_store_msisdn(padding, sizeof(padding),
                msisdn, &len, bcd));
    ABTS_STR_EQUAL(tc, "12345", bcd);
    ABTS_INT_EQUAL(tc, 3, len);

    ogs_log_set_domain_level(__mme_log_domain, level);
}

abts_suite *test_mme_s6a(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, s6a_msisdn_test, NULL);

    return suite;
}
