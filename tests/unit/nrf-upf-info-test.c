/*
 * Copyright (C) 2019-2026 by Sukchan Lee <acetcom@gmail.com>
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

#include "ogs-sbi.h"
#include "core/abts.h"


#define PROFILE_PREFIX \
    "{\"nfInstanceId\":\"11111111-2222-4333-8444-555555555555\"," \
    "\"nfType\":\"UPF\",\"nfStatus\":\"REGISTERED\""

#define UPF_INFO_A \
    "{\"sNssaiUpfInfoList\":[{\"sNssai\":{\"sst\":1,\"sd\":\"010203\"}," \
    "\"dnnUpfInfoList\":[{\"dnn\":\"internet\"}]}]," \
    "\"pduSessionTypes\":[\"IPV4\"],\"priority\":10}"

#define UPF_INFO_B \
    "{\"sNssaiUpfInfoList\":[{\"sNssai\":{\"sst\":2,\"sd\":\"040506\"}," \
    "\"dnnUpfInfoList\":[{\"dnn\":\"ims\"}]}]," \
    "\"pduSessionTypes\":[\"IPV6\"],\"priority\":20}"

static void check_profile_roundtrip(abts_case *tc, const char *input,
        const char *field)
{
    ogs_sbi_nf_instance_t *nf;
    OpenAPI_nf_profile_t *received, *built;
    cJSON *expected, *actual, *value;
    int i;

    expected = cJSON_Parse(input);
    ogs_assert(expected);

    received = OpenAPI_nf_profile_parseFromJSON(expected);
    ogs_assert(received);

    nf = ogs_sbi_nf_instance_add();
    ogs_assert(nf);
    ogs_sbi_nf_instance_set_id(nf, received->nf_instance_id);

    ABTS_TRUE(tc, ogs_nnrf_nfm_handle_nf_profile(nf, received));

    /* Stored information must survive release of the received profile. */
    OpenAPI_nf_profile_free(received);

    for (i = 0; i < 2; i++) {
        built = ogs_nnrf_nfm_build_nf_profile(
                nf, OpenAPI_service_name_NULL, NULL, true);
        ogs_assert(built);

        actual = OpenAPI_nf_profile_convertToJSON(built);
        ogs_assert(actual);

        value = cJSON_GetObjectItemCaseSensitive(actual, field);
        ABTS_PTR_NOTNULL(tc, value);
        ABTS_TRUE(tc, cJSON_Compare(value,
                    cJSON_GetObjectItemCaseSensitive(expected, field),
                    true));

        cJSON_Delete(actual);
        ogs_nnrf_nfm_free_nf_profile(built);
    }

    /* A replacement profile without UPF information clears old data. */
    actual = cJSON_Parse(PROFILE_PREFIX "}");
    ogs_assert(actual);
    received = OpenAPI_nf_profile_parseFromJSON(actual);
    ogs_assert(received);

    ABTS_TRUE(tc, ogs_nnrf_nfm_handle_nf_profile(nf, received));

    OpenAPI_nf_profile_free(received);
    cJSON_Delete(actual);

    built = ogs_nnrf_nfm_build_nf_profile(
            nf, OpenAPI_service_name_NULL, NULL, true);
    ogs_assert(built);

    ABTS_PTR_EQUAL(tc, NULL, built->upf_info);
    ABTS_PTR_EQUAL(tc, NULL, built->upf_info_list);

    ogs_nnrf_nfm_free_nf_profile(built);
    ogs_sbi_nf_instance_remove(nf);
    cJSON_Delete(expected);
}

static void upf_info_test_single(abts_case *tc, void *data)
{
    check_profile_roundtrip(tc,
            PROFILE_PREFIX ",\"upfInfo\":" UPF_INFO_A "}",
            "upfInfo");
}

static void upf_info_test_map(abts_case *tc, void *data)
{
    check_profile_roundtrip(tc,
            PROFILE_PREFIX ",\"upfInfoList\":{\"region-a\":"
            UPF_INFO_A "}}", "upfInfoList");
}

static void upf_info_test_multiple(abts_case *tc, void *data)
{
    check_profile_roundtrip(tc,
            PROFILE_PREFIX ",\"upfInfoList\":{\"region-a\":"
            UPF_INFO_A ",\"region-b\":" UPF_INFO_B "}}",
            "upfInfoList");
}

abts_suite *test_nrf_upf_info(abts_suite *suite)
{
    ogs_app_context_t saved_app = *ogs_app();
    ogs_sbi_context_t saved_sbi = *ogs_sbi_self();
    ogs_log_level_e sbi_level = ogs_log_get_domain_level(__ogs_sbi_domain);
    uint64_t max_ue = ogs_global_conf()->max.ue;

    suite = ADD_SUITE(suite)
    if (suite->tail->not_run)
        return suite;

    /* The SBI context temporarily owns the unit runner's message pools. */
    ogs_sbi_message_final();
    ogs_app_context_init();
    ogs_app()->pool.nf = 8;
    ogs_app()->pool.nf_service = 8;
    ogs_app()->pool.message = 16;
    ogs_app()->pool.event = 8;
    ogs_app()->pool.subscription = 8;
    ogs_app()->pool.xact = 8;
    ogs_app()->pool.timer = 32;
    ogs_app()->pool.stream = 4;
    ogs_global_conf()->max.ue = 8;
    ogs_app()->timer_mgr = ogs_timer_mgr_create(ogs_app()->pool.timer);
    ogs_assert(ogs_app()->timer_mgr);
    ogs_app()->queue = ogs_queue_create(ogs_app()->pool.event);
    ogs_assert(ogs_app()->queue);

    ogs_sbi_context_init(OpenAPI_nf_type_AMF);
    ogs_log_set_domain_level(__ogs_sbi_domain, sbi_level);

    abts_run_test(suite, upf_info_test_single, NULL);
    abts_run_test(suite, upf_info_test_map, NULL);
    abts_run_test(suite, upf_info_test_multiple, NULL);

    ogs_sbi_context_final();
    ogs_app_context_final();

    *ogs_app() = saved_app;
    *ogs_sbi_self() = saved_sbi;
    ogs_global_conf()->max.ue = max_ue;
    ogs_sbi_message_init(32, 32);

    return suite;
}
