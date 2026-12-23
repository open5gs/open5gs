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

#include "smf/context.h"
#include "core/abts.h"

static void imeisv_from_pei_test(abts_case *tc, void *data)
{
    const char *invalid[] = {
        "imeisv", "imeisv-", "imeisv-437081612581615",
        "imeisv-43708161258161512", "imeisv-437081612581615:"
    };
    const uint8_t packed[] = { 0x34, 0x07, 0x18, 0x26, 0x85, 0x61, 0x51, 0x15 };
    smf_ue_t *smf_ue = ogs_calloc(1, sizeof(*smf_ue));
    ogs_log_level_e level = ogs_log_get_domain_level(__smf_log_domain);
    size_t i;

    ogs_assert(smf_ue);
    smf_ue->supi = (char *)"imsi-001010123456789";

    /* Suppress only the errors deliberately triggered by this test. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__smf_log_domain, OGS_LOG_FATAL);

    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        smf_ue_set_imeisv_from_pei(smf_ue, "imeisv-4370816258161551");
        ABTS_STR_EQUAL(tc, "4370816258161551", smf_ue->imeisv_bcd);
        ABTS_INT_EQUAL(tc, sizeof(packed), smf_ue->imeisv_len);
        ABTS_TRUE(tc, !memcmp(smf_ue->imeisv, packed, sizeof(packed)));

        /* The IMEISV stored above is not kept */
        smf_ue_set_imeisv_from_pei(smf_ue, invalid[i]);
        ABTS_STR_EQUAL(tc, "", smf_ue->imeisv_bcd);
        ABTS_INT_EQUAL(tc, 0, smf_ue->imeisv_len);
    }

    /* A PEI of another type changes nothing */
    smf_ue_set_imeisv_from_pei(smf_ue, "imeisv-4370816258161551");
    smf_ue_set_imeisv_from_pei(smf_ue, "mac-00-00-5E-00-53-00");
    ABTS_STR_EQUAL(tc, "4370816258161551", smf_ue->imeisv_bcd);

    ogs_log_set_domain_level(__smf_log_domain, level);
    ogs_free(smf_ue);
}

static void gpsi_test(abts_case *tc, void *data)
{
    const char *invalid[] = {
        "msisdn", "msisdn-", "msisdn-1234567890123456", "msisdn-12345a"
    };
    const uint8_t packed[] = { 0x21, 0x43, 0xf5 };
    smf_ue_t *smf_ue = ogs_calloc(1, sizeof(*smf_ue));
    ogs_log_level_e level = ogs_log_get_domain_level(__smf_log_domain);
    size_t i;

    ogs_assert(smf_ue);
    smf_ue->supi = (char *)"imsi-001010123456789";

    /* Suppress only the errors deliberately triggered by this test. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(__smf_log_domain, OGS_LOG_FATAL);

    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        smf_ue_set_gpsi(smf_ue, "msisdn-12345");
        ABTS_STR_EQUAL(tc, "msisdn-12345", smf_ue->gpsi);
        ABTS_STR_EQUAL(tc, "12345", smf_ue->msisdn_bcd);
        ABTS_INT_EQUAL(tc, sizeof(packed), smf_ue->msisdn_len);
        ABTS_TRUE(tc, !memcmp(smf_ue->msisdn, packed, sizeof(packed)));

        /* Neither the GPSI for the PCF nor the MSISDN above is kept */
        smf_ue_set_gpsi(smf_ue, invalid[i]);
        ABTS_PTR_EQUAL(tc, NULL, smf_ue->gpsi);
        ABTS_STR_EQUAL(tc, "", smf_ue->msisdn_bcd);
        ABTS_INT_EQUAL(tc, 0, smf_ue->msisdn_len);
    }

    /* A GPSI of another type is valid and does not change the MSISDN */
    smf_ue_set_gpsi(smf_ue, "msisdn-12345");
    smf_ue_set_gpsi(smf_ue, "extid-ue@example.com");
    ABTS_STR_EQUAL(tc, "extid-ue@example.com", smf_ue->gpsi);
    ABTS_STR_EQUAL(tc, "12345", smf_ue->msisdn_bcd);

    ogs_log_set_domain_level(__smf_log_domain, level);
    ogs_free(smf_ue->gpsi);
    ogs_free(smf_ue);
}

abts_suite *test_smf_identity(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, imeisv_from_pei_test, NULL);
    abts_run_test(suite, gpsi_test, NULL);

    return suite;
}
