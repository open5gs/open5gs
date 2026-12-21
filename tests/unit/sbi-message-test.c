/*
 * Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>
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
#include "contrib/multipart_parser.h"
#include "core/abts.h"

static void sbi_message_test1(abts_case *tc, void *data)
{
    cJSON *item = NULL;
    OpenAPI_lnode_t *entry;

    OpenAPI_nf_profile_t *nf_profile1;
    OpenAPI_nf_profile_t *nf_profile2;

    OpenAPI_udr_info_t *udr_info1;
    OpenAPI_udr_info_t *udr_info2;

    OpenAPI_identity_range_t *identity_range1;
    OpenAPI_identity_range_t *identity_range2;

    OpenAPI_plmn_id_t plmn_id1[3];
    OpenAPI_plmn_id_t *plmn_id2;

    char *nsi;

    nf_profile1 = ogs_calloc(1, sizeof(*nf_profile1));
    ABTS_PTR_NOTNULL(tc, nf_profile1);
    nf_profile1->nf_instance_id = "NF_INSTANCE_ID";
    nf_profile1->nf_type = OpenAPI_nf_type_SMF;
    nf_profile1->nf_status = OpenAPI_nf_status_REGISTERED;

    memset(plmn_id1, 0, sizeof(plmn_id1));

    nf_profile1->plmn_list = OpenAPI_list_create();
    ABTS_PTR_NOTNULL(tc, nf_profile1->plmn_list);

    plmn_id1[0].mcc = "111";
    plmn_id1[0].mnc = "222";
    OpenAPI_list_add(nf_profile1->plmn_list, &plmn_id1[0]);
    plmn_id1[1].mcc = "333";
    plmn_id1[1].mnc = "444";
    OpenAPI_list_add(nf_profile1->plmn_list, &plmn_id1[1]);
    plmn_id1[2].mcc = "555";
    plmn_id1[2].mnc = "666";
    OpenAPI_list_add(nf_profile1->plmn_list, &plmn_id1[2]);

    nf_profile1->nsi_list = OpenAPI_list_create();
    OpenAPI_list_add(nf_profile1->nsi_list, "aaa");
    OpenAPI_list_add(nf_profile1->nsi_list, "bbbbb");

    nf_profile1->is_priority = true;
    nf_profile1->priority = 30;

    udr_info1 = nf_profile1->udr_info = ogs_calloc(1, sizeof(*udr_info1));
    ABTS_PTR_NOTNULL(tc, udr_info1);
    udr_info1->group_id = "group";

    udr_info1->supi_ranges = OpenAPI_list_create();
    ABTS_PTR_NOTNULL(tc, udr_info1->supi_ranges);

    udr_info1->gpsi_ranges = OpenAPI_list_create();
    ABTS_PTR_NOTNULL(tc, udr_info1->gpsi_ranges);

    identity_range1 = ogs_calloc(1, sizeof(*identity_range1));
    ABTS_PTR_NOTNULL(tc, identity_range1);
    identity_range1->start = "1";
    identity_range1->end = "9";
    OpenAPI_list_add(udr_info1->gpsi_ranges, identity_range1);

    item = OpenAPI_nf_profile_convertToJSON(nf_profile1);
    ABTS_PTR_NOTNULL(tc, item);

#if 0
    {
        char *str = cJSON_Print(item);
        printf("%s", str);
        ogs_free(str);
    }
#endif

    nf_profile2 = OpenAPI_nf_profile_parseFromJSON(item);
    ABTS_PTR_NOTNULL(tc, nf_profile2);

    ABTS_STR_EQUAL(tc,
            nf_profile1->nf_instance_id, nf_profile2->nf_instance_id);
    ABTS_INT_EQUAL(tc, nf_profile1->nf_type, nf_profile2->nf_type);
    ABTS_INT_EQUAL(tc, nf_profile1->nf_status, nf_profile2->nf_status);

    ABTS_PTR_NOTNULL(tc, nf_profile2->plmn_list);

    entry = nf_profile2->plmn_list->first;
    ABTS_PTR_NOTNULL(tc, entry);
    plmn_id2 = entry->data;
    ABTS_PTR_NOTNULL(tc, plmn_id2);
    ABTS_STR_EQUAL(tc, "111", plmn_id2->mcc);
    ABTS_STR_EQUAL(tc, "222", plmn_id2->mnc);

    entry = entry->next;
    ABTS_PTR_NOTNULL(tc, entry);
    plmn_id2 = entry->data;
    ABTS_PTR_NOTNULL(tc, plmn_id2);
    ABTS_STR_EQUAL(tc, "333", plmn_id2->mcc);
    ABTS_STR_EQUAL(tc, "444", plmn_id2->mnc);

    entry = entry->next;
    ABTS_PTR_NOTNULL(tc, entry);
    plmn_id2 = entry->data;
    ABTS_PTR_NOTNULL(tc, plmn_id2);
    ABTS_STR_EQUAL(tc, "555", plmn_id2->mcc);
    ABTS_STR_EQUAL(tc, "666", plmn_id2->mnc);

    entry = entry->next;
    ABTS_PTR_EQUAL(tc, NULL, entry);

    entry = nf_profile2->nsi_list->first;
    ABTS_PTR_NOTNULL(tc, entry);
    nsi = entry->data;
    ABTS_PTR_NOTNULL(tc, nsi);
    ABTS_STR_EQUAL(tc, "aaa", nsi);

    entry = entry->next;
    ABTS_PTR_NOTNULL(tc, entry);
    nsi = entry->data;
    ABTS_PTR_NOTNULL(tc, nsi);
    ABTS_STR_EQUAL(tc, "bbbbb", nsi);

    ABTS_TRUE(tc, nf_profile2->is_priority);
    ABTS_INT_EQUAL(tc, 30, nf_profile2->priority);

    udr_info2 = nf_profile2->udr_info;
    ABTS_PTR_NOTNULL(tc, udr_info2);
    ABTS_STR_EQUAL(tc, "group", udr_info2->group_id);

    ABTS_PTR_NOTNULL(tc, udr_info2->supi_ranges);
    ABTS_INT_EQUAL(tc, 0, udr_info2->supi_ranges->count);

    ABTS_PTR_NOTNULL(tc, udr_info2->gpsi_ranges);
    entry = udr_info2->gpsi_ranges->first;
    ABTS_PTR_NOTNULL(tc, entry);
    identity_range2 = entry->data;
    ABTS_PTR_NOTNULL(tc, identity_range2);
    ABTS_STR_EQUAL(tc, "1", identity_range2->start);
    ABTS_STR_EQUAL(tc, "9", identity_range2->end);

    ogs_free(identity_range1);

    OpenAPI_list_free(udr_info1->gpsi_ranges);
    OpenAPI_list_free(udr_info1->supi_ranges);
    ogs_free(udr_info1);

    OpenAPI_list_free(nf_profile1->plmn_list);
    OpenAPI_list_free(nf_profile1->nsi_list);
    ogs_free(nf_profile1);

    cJSON_Delete(item);

    OpenAPI_nf_profile_free(nf_profile2);
}

static void sbi_message_test2(abts_case *tc, void *data)
{
    cJSON *item = NULL;
    OpenAPI_lnode_t *entry;

    OpenAPI_nf_group_cond_t *nf_group_cond1;
    OpenAPI_nf_group_cond_t *nf_group_cond2;

    OpenAPI_smf_info_t *smf_info1;
    OpenAPI_smf_info_t *smf_info2;
    OpenAPI_access_type_e access_type;

    nf_group_cond1 = ogs_calloc(1, sizeof(*nf_group_cond1));
    ABTS_PTR_NOTNULL(tc, nf_group_cond1);
    nf_group_cond1->nf_type = OpenAPI_nf_group_cond_NFTYPE_UDR;
    nf_group_cond1->nf_group_id = "group";

    item = OpenAPI_nf_group_cond_convertToJSON(nf_group_cond1);
    ABTS_PTR_NOTNULL(tc, item);

#if 0
    {
        char *str = cJSON_Print(item);
        printf("%s", str);
        ogs_free(str);
    }
#endif

    nf_group_cond2 = OpenAPI_nf_group_cond_parseFromJSON(item);
    ABTS_PTR_NOTNULL(tc, nf_group_cond2);

    ABTS_STR_EQUAL(tc,
            nf_group_cond1->nf_group_id, nf_group_cond2->nf_group_id);
    ogs_free(nf_group_cond1);

    ABTS_INT_EQUAL(tc,
            OpenAPI_nf_group_cond_NFTYPE_UDR, nf_group_cond2->nf_type);

    cJSON_Delete(item);

    OpenAPI_nf_group_cond_free(nf_group_cond2);

    smf_info1 = ogs_calloc(1, sizeof(*smf_info1));
    ABTS_PTR_NOTNULL(tc, smf_info1);
    smf_info1->s_nssai_smf_info_list = OpenAPI_list_create();
    smf_info1->pgw_fqdn = "PGW_FQDN";
    smf_info1->access_type = OpenAPI_list_create();
    ABTS_PTR_NOTNULL(tc, smf_info1->access_type);

    OpenAPI_list_add(smf_info1->access_type,
            (void*)OpenAPI_access_type_3GPP_ACCESS);
    OpenAPI_list_add(smf_info1->access_type,
            (void*)OpenAPI_access_type_NON_3GPP_ACCESS);
    item = OpenAPI_smf_info_convertToJSON(smf_info1);
    ABTS_PTR_NOTNULL(tc, item);

#if 0
    {
        char *str = cJSON_Print(item);
        printf("%s", str);
        ogs_free(str);
    }
#endif

    smf_info2 = OpenAPI_smf_info_parseFromJSON(item);
    ABTS_PTR_NOTNULL(tc, smf_info2);

    ABTS_STR_EQUAL(tc,
            smf_info1->pgw_fqdn, smf_info2->pgw_fqdn);
    ABTS_PTR_NOTNULL(tc, smf_info2->s_nssai_smf_info_list);
    ABTS_INT_EQUAL(tc, smf_info1->s_nssai_smf_info_list->count,
                        smf_info2->s_nssai_smf_info_list->count);
    ABTS_PTR_NOTNULL(tc, smf_info2->access_type);
    ABTS_INT_EQUAL(tc, smf_info1->access_type->count,
                        smf_info2->access_type->count);

    entry = smf_info2->access_type->first;
    ABTS_PTR_NOTNULL(tc, entry);
    access_type = (intptr_t)entry->data;
    ABTS_INT_EQUAL(tc, OpenAPI_access_type_3GPP_ACCESS, access_type);

    entry = entry->next;
    ABTS_PTR_NOTNULL(tc, entry);
    access_type = (intptr_t)entry->data;
    ABTS_INT_EQUAL(tc, OpenAPI_access_type_NON_3GPP_ACCESS, access_type);

    OpenAPI_list_free(smf_info1->s_nssai_smf_info_list);
    OpenAPI_list_free(smf_info1->access_type);
    ogs_free(smf_info1);

    cJSON_Delete(item);

    OpenAPI_smf_info_free(smf_info2);
}

static void sbi_message_test3(abts_case *tc, void *data)
{
    cJSON *item = NULL;
    OpenAPI_lnode_t *entry;

    OpenAPI_nrf_info_t *nrf_info1;
    OpenAPI_nrf_info_t *nrf_info2;

    OpenAPI_map_t *served_pcf_info1 = NULL;
    OpenAPI_map_t *served_pcf_info2 = NULL;
    OpenAPI_pcf_info_t *pcf_info1;
    OpenAPI_pcf_info_t *pcf_info2;

    pcf_info1 = ogs_calloc(1, sizeof(*pcf_info1));
    ABTS_PTR_NOTNULL(tc, pcf_info1);
    pcf_info1->group_id = "pcf_group_id";
    pcf_info2 = ogs_calloc(1, sizeof(*pcf_info2));
    ABTS_PTR_NOTNULL(tc, pcf_info2);
    pcf_info2->group_id = "pcf_group_id2";

    served_pcf_info1 = OpenAPI_map_create("nfInstanceId", pcf_info1);
    ABTS_PTR_NOTNULL(tc, served_pcf_info1);
    served_pcf_info2 = OpenAPI_map_create("nfInstanceId2", pcf_info2);
    ABTS_PTR_NOTNULL(tc, served_pcf_info2);

    nrf_info1 = ogs_calloc(1, sizeof(*nrf_info1));
    ABTS_PTR_NOTNULL(tc, nrf_info1);

    nrf_info1->served_pcf_info = OpenAPI_list_create();
    ABTS_PTR_NOTNULL(tc, nrf_info1->served_pcf_info);
    OpenAPI_list_add(nrf_info1->served_pcf_info, served_pcf_info1);
    OpenAPI_list_add(nrf_info1->served_pcf_info, served_pcf_info2);

    item = OpenAPI_nrf_info_convertToJSON(nrf_info1);
    ABTS_PTR_NOTNULL(tc, item);

#if 0
    {
        char *str = cJSON_Print(item);
        printf("%s", str);
        ogs_free(str);
    }
#endif

    OpenAPI_map_free(served_pcf_info1);
    OpenAPI_map_free(served_pcf_info2);
    ogs_free(pcf_info1);
    ogs_free(pcf_info2);

    nrf_info2 = OpenAPI_nrf_info_parseFromJSON(item);
    ABTS_PTR_NOTNULL(tc, nrf_info2);

    ABTS_INT_EQUAL(tc, nrf_info1->served_pcf_info->count,
                        nrf_info2->served_pcf_info->count);

    OpenAPI_list_free(nrf_info1->served_pcf_info);
    ogs_free(nrf_info1);

    entry = nrf_info2->served_pcf_info->first;
    ABTS_PTR_NOTNULL(tc, entry);
    served_pcf_info1 = entry->data;
    ABTS_PTR_NOTNULL(tc, served_pcf_info1);
    ABTS_STR_EQUAL(tc, served_pcf_info1->key, "nfInstanceId");
    pcf_info1 = served_pcf_info1->value;
    ABTS_PTR_NOTNULL(tc, pcf_info1);
    ABTS_STR_EQUAL(tc, pcf_info1->group_id, "pcf_group_id");

    entry = entry->next;
    ABTS_PTR_NOTNULL(tc, entry);
    served_pcf_info1 = entry->data;
    ABTS_STR_EQUAL(tc, served_pcf_info1->key, "nfInstanceId2");
    pcf_info1 = served_pcf_info1->value;
    ABTS_PTR_NOTNULL(tc, pcf_info1);
    ABTS_STR_EQUAL(tc, pcf_info1->group_id, "pcf_group_id2");

    cJSON_Delete(item);
    OpenAPI_nrf_info_free(nrf_info2);
}

static void sbi_message_test4(abts_case *tc, void *data)
{
    ogs_time_t t;
    struct tm tm;
    bool rc;

    rc = ogs_sbi_time_from_string(&t, "1985-04-12T23:20:50.52");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 85, tm.tm_year);
    ABTS_INT_EQUAL(tc, 3, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 12, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 23, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 20, tm.tm_min);
    ABTS_INT_EQUAL(tc, 50, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 482196050520000LL);

    rc = ogs_sbi_time_from_string(&t, "1996-12-19T16:39:57-0800");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 96, tm.tm_year);
    ABTS_INT_EQUAL(tc, 11, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 20, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 0, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 39, tm.tm_min);
    ABTS_INT_EQUAL(tc, 57, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 851042397000000LL);

    tm.tm_mday = 19;
    tm.tm_hour = 16;
    tm.tm_gmtoff = -28800;

    rc = ogs_sbi_time_from_string(&t, "1996-12-19T16:39:57-08:00");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 96, tm.tm_year);
    ABTS_INT_EQUAL(tc, 11, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 20, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 0, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 39, tm.tm_min);
    ABTS_INT_EQUAL(tc, 57, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 851042397000000LL);

    rc = ogs_sbi_time_from_string(&t, "1990-12-31T23:59:60Z");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 91, tm.tm_year);
    ABTS_INT_EQUAL(tc, 0, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 1, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 0, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 0, tm.tm_min);
    ABTS_INT_EQUAL(tc, 0, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 662688000000000LL);

    rc = ogs_sbi_time_from_string(&t, "1990-12-31T15:59:60-0800");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 91, tm.tm_year);
    ABTS_INT_EQUAL(tc, 0, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 1, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 0, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 0, tm.tm_min);
    ABTS_INT_EQUAL(tc, 0, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 662688000000000LL);

    rc = ogs_sbi_time_from_string(&t, "1990-12-31T15:59:60-08:00");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 91, tm.tm_year);
    ABTS_INT_EQUAL(tc, 0, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 1, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 0, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 0, tm.tm_min);
    ABTS_INT_EQUAL(tc, 0, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 662688000000000LL);

    rc = ogs_sbi_time_from_string(&t, "1987-01-01T12:00:27.87+0020");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 87, tm.tm_year);
    ABTS_INT_EQUAL(tc, 0, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 1, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 11, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 40, tm.tm_min);
    ABTS_INT_EQUAL(tc, 27, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 536499627870000LL);

    rc = ogs_sbi_time_from_string(&t, "1987-01-01T12:00:27.87+0020");
    ABTS_INT_EQUAL(tc, 1, rc);

    ogs_gmtime(ogs_time_sec(t), &tm);
    ABTS_INT_EQUAL(tc, 87, tm.tm_year);
    ABTS_INT_EQUAL(tc, 0, tm.tm_mon);
    ABTS_INT_EQUAL(tc, 1, tm.tm_mday);
    ABTS_INT_EQUAL(tc, 11, tm.tm_hour);
    ABTS_INT_EQUAL(tc, 40, tm.tm_min);
    ABTS_INT_EQUAL(tc, 27, tm.tm_sec);
    ABTS_INT_EQUAL(tc, 0, tm.tm_isdst);
    ABTS_INT_EQUAL(tc, 0, tm.tm_gmtoff);
    ABTS_TRUE(tc, t == 536499627870000LL);
}

static void sbi_message_test5(abts_case *tc, void *data)
{
    struct tm tm;

#define MAX_TIMESTR_LEN 128
    char datetime[MAX_TIMESTR_LEN];
    char timezone[MAX_TIMESTR_LEN];
    int len;

    char *str = NULL;

    str = ogs_sbi_timezone_string(-18000);
    ABTS_STR_EQUAL(tc, "-05:00", str);
    ogs_free(str);

    str = ogs_sbi_timezone_string(28800);
    ABTS_STR_EQUAL(tc, "+08:00", str);
    ogs_free(str);

    str = ogs_sbi_timezone_string(12600);
    ABTS_STR_EQUAL(tc, "+03:30", str);
    ogs_free(str);

    str = ogs_sbi_timezone_string(0);
    ABTS_STR_EQUAL(tc, "+00:00", str);
    ogs_free(str);

    ogs_localtime(ogs_time_sec(ogs_time_now()), &tm);
    ogs_strftime(datetime, sizeof datetime, "%Y-%m-%dT%H:%M:%S", &tm);

    len = ogs_strftimezone(timezone, MAX_TIMESTR_LEN, tm.tm_gmtoff);
    ABTS_INT_EQUAL(tc, 6, len);
}

static void sbi_message_test6(abts_case *tc, void *data)
{
    ogs_s_nssai_t s_nssai1, s_nssai2;
    char *string = NULL;
    bool rc = false;

    memset(&s_nssai1, 0, sizeof(ogs_s_nssai_t));

    s_nssai1.sst = 255;
    s_nssai1.sd.v = 0x19cde0;

    string = ogs_sbi_s_nssai_to_string(&s_nssai1);
    ABTS_PTR_NOTNULL(tc, string);

    rc = ogs_sbi_s_nssai_from_string(&s_nssai2, string);
    ABTS_TRUE(tc, rc == true);

    ogs_free(string);

    ABTS_INT_EQUAL(tc, s_nssai1.sst, s_nssai2.sst);
    ABTS_INT_EQUAL(tc, s_nssai1.sd.v, s_nssai2.sd.v);

    s_nssai1.sst = 1;
    s_nssai1.sd.v = OGS_S_NSSAI_NO_SD_VALUE;

    string = ogs_sbi_s_nssai_to_string(&s_nssai1);
    ABTS_PTR_NOTNULL(tc, string);

    rc = ogs_sbi_s_nssai_from_string(&s_nssai2, string);
    ABTS_TRUE(tc, rc == true);

    ogs_free(string);

    ABTS_INT_EQUAL(tc, s_nssai1.sst, s_nssai2.sst);
    ABTS_INT_EQUAL(tc, s_nssai1.sd.v, s_nssai2.sd.v);
}

static void sbi_message_test7(abts_case *tc, void *data)
{
    cJSON *item = NULL, *item2 = NULL;
    char *content = NULL;
    OpenAPI_smf_selection_subscription_data_t SmfSelectionSubscriptionData;
    OpenAPI_smf_selection_subscription_data_t *r1, *s1 = NULL;

    ogs_s_nssai_t s_nssai;

    OpenAPI_list_t *SubscribedSnssaiInfoList = NULL;
    OpenAPI_map_t *SubscribedSnssaiInfoMap = NULL;
    OpenAPI_snssai_info_t *SubscribedSnssaiInfo = NULL;

    OpenAPI_list_t *DnnInfoList = NULL;
    OpenAPI_dnn_info_t *DnnInfo = NULL;

    OpenAPI_lnode_t *node = NULL, *node2 = NULL;

    memset(&SmfSelectionSubscriptionData, 0,
            sizeof(SmfSelectionSubscriptionData));

    SubscribedSnssaiInfoList = OpenAPI_list_create();
    ogs_assert(SubscribedSnssaiInfoList);

    {
        DnnInfoList = OpenAPI_list_create();
        ogs_assert(DnnInfoList);

        {
            DnnInfo = ogs_calloc(1, sizeof(*DnnInfo));
            ogs_assert(DnnInfo);

            DnnInfo->dnn = "internet";

            DnnInfo->is_default_dnn_indicator = true;
            DnnInfo->default_dnn_indicator = true;

            OpenAPI_list_add(DnnInfoList, DnnInfo);
        }

        SubscribedSnssaiInfo = ogs_calloc(1, sizeof(*SubscribedSnssaiInfo));
        ogs_assert(SubscribedSnssaiInfo);

        if (DnnInfoList->count)
            SubscribedSnssaiInfo->dnn_infos = DnnInfoList;
        else
            OpenAPI_list_free(DnnInfoList);

        memset(&s_nssai, 0, sizeof(s_nssai));
        s_nssai.sst = 255;
        s_nssai.sd.v = 0x19cde0;

        SubscribedSnssaiInfoMap = OpenAPI_map_create(
                ogs_sbi_s_nssai_to_string(&s_nssai), SubscribedSnssaiInfo);
        ogs_assert(SubscribedSnssaiInfoMap);
        ogs_assert(SubscribedSnssaiInfoMap->key);

        OpenAPI_list_add(SubscribedSnssaiInfoList, SubscribedSnssaiInfoMap);
    }

    if (SubscribedSnssaiInfoList->count)
        SmfSelectionSubscriptionData.subscribed_snssai_infos =
            SubscribedSnssaiInfoList;
    else
        OpenAPI_list_free(SubscribedSnssaiInfoList);

    item = OpenAPI_smf_selection_subscription_data_convertToJSON(
                &SmfSelectionSubscriptionData);

    SubscribedSnssaiInfoList =
        SmfSelectionSubscriptionData.subscribed_snssai_infos;
    OpenAPI_list_for_each(SubscribedSnssaiInfoList, node) {
        SubscribedSnssaiInfoMap = node->data;
        if (SubscribedSnssaiInfoMap) {
            SubscribedSnssaiInfo = SubscribedSnssaiInfoMap->value;
            if (SubscribedSnssaiInfo) {
                DnnInfoList = SubscribedSnssaiInfo->dnn_infos;
                if (DnnInfoList) {
                    OpenAPI_list_for_each(DnnInfoList, node2) {
                        DnnInfo = node2->data;
                        if (DnnInfo) {
                            ogs_free(DnnInfo);
                        }
                    }
                    OpenAPI_list_free(DnnInfoList);
                }
                ogs_free(SubscribedSnssaiInfo);
            }
            if (SubscribedSnssaiInfoMap->key)
                ogs_free(SubscribedSnssaiInfoMap->key);
            ogs_free(SubscribedSnssaiInfoMap);
        }
    }
    OpenAPI_list_free(SubscribedSnssaiInfoList);

    r1 = OpenAPI_smf_selection_subscription_data_parseFromJSON(item);
    cJSON_Delete(item);

    item = OpenAPI_smf_selection_subscription_data_convertToJSON(r1);

    SubscribedSnssaiInfoList = r1->subscribed_snssai_infos;
    OpenAPI_list_for_each(SubscribedSnssaiInfoList, node) {
        SubscribedSnssaiInfoMap = node->data;
        if (SubscribedSnssaiInfoMap) {
            memset(&s_nssai, 0, sizeof(s_nssai));
            ogs_sbi_s_nssai_from_string(&s_nssai, SubscribedSnssaiInfoMap->key);
            ABTS_INT_EQUAL(tc, 255, s_nssai.sst);
            ABTS_INT_EQUAL(tc, 0x19cde0, s_nssai.sd.v);
        }
    }

    OpenAPI_smf_selection_subscription_data_free(r1);

    content = cJSON_Print(item);
    cJSON_Delete(item);
    ogs_assert(content);
    ABTS_INT_EQUAL(tc, 139, (int)strlen(content));
    ogs_free(content);
}

static void sbi_message_test8(abts_case *tc, void *data)
{
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_NRF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nnrf_nfm));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_UDM,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nudm_sdm));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_AMF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_namf_comm));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_SMF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nsmf_pdusession));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_AUSF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nausf_auth));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_NEF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nnef_pfdmanagement));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_PCF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_npcf_am_policy_control));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_SMSF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nsmsf_sms));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_NSSF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nnssf_nsselection));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_UDR,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nudr_dr));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_LMF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nlmf_loc));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_5G_EIR,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_n5g_eir_eic));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_BSF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nbsf_management));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_CHF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nchf_spendinglimitcontrol));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_NWDAF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nnwdaf_eventssubscription));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_GMLC,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_ngmlc_loc));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_UCMF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nucmf_provisioning));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_HSS,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nhss_sdm));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_SEPP,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nsepp_telescopic));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_SOR_AF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nsoraf_sor));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_SPAF,
        ogs_sbi_service_name_to_nf_type(
            OpenAPI_service_name_nspaf_secured_packet));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_UDSF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nudsf_dr));
    ABTS_INT_EQUAL(tc, OpenAPI_nf_type_NSSAAF,
        ogs_sbi_service_name_to_nf_type(OpenAPI_service_name_nnssaaf_nssaa));
}

static void sbi_message_test9(abts_case *tc, void *data)
{
    static const struct {
        const char *input;
        const char *expected;
    } cases[] = {
        { "%41%2f%2F", "A//" },
        { "%80%ff", "\200\377" },
        /* OSS-Fuzz: a '%' without two hex digits is dropped. */
        { "%\3770", "\3770" },
        { "%-0", "-0" },
        { "%0G", "0G" },
        /* A truncated escape is dropped as before. */
        { "%", "" },
        { "%A", "A" },
    };
    size_t i;
    const char *original = "{\"sst\": 1, \"sd\": \"A08923\"}";
    char *encoded = ogs_sbi_url_encode(original);
    char *decoded = ogs_sbi_url_decode(encoded);

    ABTS_STR_EQUAL(tc,
            "%7B%22sst%22%3A 1%2C %22sd%22%3A %22A08923%22%7D", encoded);
    ABTS_STR_EQUAL(tc, original, decoded);

    ogs_free(encoded);
    ogs_free(decoded);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        decoded = ogs_sbi_url_decode(cases[i].input);
        ABTS_STR_EQUAL(tc, cases[i].expected, decoded);
        ogs_free(decoded);
    }
}

typedef struct multipart_parser_data_s {
    int num_of_part;
    struct {
        char *content_type;
        char *content_id;
        char *content;
        size_t content_length;
    } part[OGS_SBI_MAX_NUM_OF_PART];

    char *header_field;
} multipart_parser_data_t;

static int on_header_field(
        multipart_parser *parser, const char *at, size_t length)
{
    return 0;
}

static int on_header_value(
        multipart_parser *parser, const char *at, size_t length)
{
    return 0;
}

static int on_part_data(
        multipart_parser *parser, const char *at, size_t length)
{
    return 0;
}

static int on_part_data_end(multipart_parser *parser)
{
    multipart_parser_data_t *data = NULL;

    ogs_assert(parser);
    data = multipart_parser_get_data(parser);
    ogs_assert(data);

    if (data->num_of_part < OGS_SBI_MAX_NUM_OF_PART) {
        data->num_of_part++;
    }

    return 0;
}
static void sbi_message_test10(abts_case *tc, void *param)
{
#define TEST_SBI_MAX_MESSAGE 16
    ogs_pkbuf_t *pkbuf = NULL;
    const char *payload[TEST_SBI_MAX_MESSAGE] = {
        /* No Preamble CRLF */
        "2d2d3d2d42"
        "5876585878326357 4276755951577237 45573477513d3d0d 0a436f6e74656e74"
        "2d547970653a2061 70706c6963617469 6f6e2f6a736f6e0d 0a0d0a7b0a092273"
        "757069223a092269 6d73692d32303630 3135353030303030 303030222c0a0922"
        "706569223a092269 6d656973762d3433 3730383136313235 383136313531222c"
        "0a09227064755365 7373696f6e496422 3a09312c0a092264 6e6e223a09226465"
        "6d6f2e6e6f6b6961 2e6d6e633030312e 6d63633230362e67 707273222c0a0922"
        "734e73736169223a 097b0a0909227373 74223a09312c0a09 09227364223a0922"
        "616263646566220a 097d2c0a09227365 7276696e674e6649 64223a0922333037"
        "63653332342d6434 32372d343165652d 393235392d353339 6262383833363465"
        "32222c0a09226775 616d69223a097b0a 090922706c6d6e49 64223a097b0a0909"
        "09226d6363223a09 22323036222c0a09 0909226d6e63223a 09223031220a0909"
        "7d2c0a090922616d 664964223a092230 3230303430220a09 7d2c0a0922736572"
        "76696e674e657477 6f726b223a097b0a 0909226d6363223a 0922323036222c0a"
        "0909226d6e63223a 09223031220a097d 2c0a09226e31536d 4d7367223a097b0a"
        "090922636f6e7465 6e744964223a0922 35676e61732d736d 220a097d2c0a0922"
        "616e54797065223a 0922334750505f41 4343455353222c0a 0922726174547970"
        "65223a09224e5222 2c0a092275654c6f 636174696f6e223a 097b0a0909226e72"
        "4c6f636174696f6e 223a097b0a090909 22746169223a097b 0a0909090922706c"
        "6d6e4964223a097b 0a0909090909226d 6363223a09223230 36222c0a09090909"
        "09226d6e63223a09 223031220a090909 097d2c0a09090909 22746163223a0922"
        "303030303032220a 0909097d2c0a0909 09226e636769223a 097b0a0909090922"
        "706c6d6e4964223a 097b0a0909090909 226d6363223a0922 323036222c0a0909"
        "090909226d6e6322 3a09223031220a09 0909097d2c0a0909 0909226e7243656c"
        "6c4964223a092230 3030303030303130 220a0909097d2c0a 0909092275654c6f"
        "636174696f6e5469 6d657374616d7022 3a0922323032342d 30322d3235543231"
        "3a34363a35332e31 34383839305a220a 09097d0a097d2c0a 0922756554696d65"
        "5a6f6e65223a0922 2b30303a3030222c 0a0922736d436f6e 7465787453746174"
        "7573557269223a09 22687474703a2f2f 31302e35302e312e 323a383038302f6e"
        "616d662d63616c6c 6261636b2f76312f 696d73692d323036 3031353530303030"
        "303030302f736d2d 636f6e746578742d 7374617475732f31 222c0a0922706366"
        "4964223a09226238 3666613934652d64 3432352d34316565 2d623030302d3133"
        "6265303937343265 3539220a7d0d0a2d 2d3d2d4258765858 7832635742767559"
        "5157723745573477 513d3d0d0a436f6e 74656e742d49643a 2035676e61732d73"
        "6d0d0a436f6e7465 6e742d547970653a 206170706c696361 74696f6e2f766e64"
        "2e336770702e3567 6e61730d0a0d0a2e 0101c1ffff91a128 01007b000780000a"
        "00000d000d0a2d2d 3d2d425876585878 3263574276755951 5772374557347751"
        "3d3d2d2d0d0a",

        "0d0a" /* WITH Preamble CRLF */
        "2d2d67"
        "6330704a7130386a 55353334630d0a43 6f6e74656e742d54 7970653a20617070"
        "6c69636174696f6e 2f6a736f6e0d0a0d 0a7b226e314d6573 73616765436f6e74"
        "61696e6572223a7b 226e314d65737361 6765436c61737322 3a22534d222c226e"
        "314d657373616765 436f6e74656e7422 3a7b22636f6e7465 6e744964223a226e"
        "31436f6e74656e74 496431227d7d2c22 6e32496e666f436f 6e7461696e657222"
        "3a7b226e32496e66 6f726d6174696f6e 436c617373223a22 534d222c22736d49"
        "6e666f223a7b2270 647553657373696f 6e4964223a312c22 6e32496e666f436f"
        "6e74656e74223a7b 226e676170496554 797065223a225044 555f5245535f5345"
        "5455505f52455122 2c226e6761704461 7461223a7b22636f 6e74656e74496422"
        "3a226e32436f6e74 656e74496431227d 7d2c22734e737361 69223a7b22737374"
        "223a312c22736422 3a22414243444546 227d7d7d2c226c61 73744d7367496e64"
        "69636174696f6e22 3a66616c73652c22 7064755365737369 6f6e4964223a312c"
        "226e316e32466169 6c7572655478664e 6f74696655524922 3a22687474703a2f"
        "2f312e312e312e31 3a36353532302f6e 616d662d636f6d6d 2f76312f75652d63"
        "6f6e74657874732f 3030303135313230 222c22736d665265 616c6c6f63617469"
        "6f6e496e64223a66 616c73657d0d0a2d 2d676330704a7130 386a55353334630d"
        "0a436f6e74656e74 2d547970653a2061 70706c6963617469 6f6e2f766e642e33"
        "6770702e35676e61 730d0a436f6e7465 6e742d49643a206e 31436f6e74656e74"
        "4964310d0a0d0a2e 0101c21100090100 0631310101fe0106 0b00010b00012905"
        "012b000801220401 abcdef7900060120 410101097b000f80 000d04d043fefe00"
        "0d04d043ffff251e 0464656d6f056e6f 6b6961066d6e6330 3031066d63633230"
        "3604677072730d0a 2d2d676330704a71 30386a5535333463 0d0a436f6e74656e"
        "742d547970653a20 6170706c69636174 696f6e2f766e642e 336770702e6e6761"
        "700d0a436f6e7465 6e742d49643a206e 32436f6e74656e74 4964310d0a0d0a00"
        "00040082000a0c3b 9aca00303b9aca00 008b000a01f00101 0168003800000086"
        "0001000088000700 010000091c000d0a 2d2d676330704a71 30386a5535333463"
        "2d2d0d0a"
        "",

    };
    uint16_t len[TEST_SBI_MAX_MESSAGE] = {
        1163,
        841,
        0,
    };
    int num_of_part[TEST_SBI_MAX_MESSAGE] = {
        2,
        3,
        0,
    };
    char hexbuf[OGS_HUGE_LEN];

    char *boundary = NULL;
    int i, num;

    multipart_parser_settings settings;
    multipart_parser_data_t data;

    multipart_parser *parser = NULL;

    for (num = 0; num < 2; num++) {
        int preamble = 0;
        pkbuf = ogs_pkbuf_alloc(NULL, OGS_MAX_SDU_LEN);
        ogs_assert(pkbuf);
        ogs_pkbuf_put_data(pkbuf,
            ogs_hex_from_string(payload[num], hexbuf, sizeof(hexbuf)), len[num]);

        memset(&settings, 0, sizeof(settings));
        settings.on_header_field = &on_header_field;
        settings.on_header_value = &on_header_value;
        settings.on_part_data = &on_part_data;
        settings.on_part_data_end = &on_part_data_end;

        if (pkbuf->data[0] == '\r' && pkbuf->data[1] == '\n')
            preamble = 2;

        for (i = preamble; i < (pkbuf->len-preamble); i++) {
            if (pkbuf->data[i] == '\r' && pkbuf->data[i+1] == '\n')
                break;
        }

        ogs_assert(i < pkbuf->len);

        boundary = ogs_strndup((char *)pkbuf->data+preamble, i-preamble);
        ogs_assert(boundary);

        parser = multipart_parser_init(boundary, &settings);
        ogs_assert(parser);

        memset(&data, 0, sizeof(data));
        multipart_parser_set_data(parser, &data);
        multipart_parser_execute(parser,
                (char *)pkbuf->data+preamble, pkbuf->len-preamble);

        multipart_parser_free(parser);
        ogs_free(boundary);

        ogs_assert(data.num_of_part <= OGS_SBI_MAX_NUM_OF_PART);

        ABTS_INT_EQUAL(tc, num_of_part[num], data.num_of_part);

        ogs_pkbuf_free(pkbuf);
    }
}

typedef struct eir_status_case_s {
    OpenAPI_equipment_status_e value;
    const char *name;
} eir_status_case_t;

static const eir_status_case_t eir_status_cases[] = {
    {OpenAPI_equipment_status_WHITELISTED, "WHITELISTED"},
    {OpenAPI_equipment_status_BLACKLISTED, "BLACKLISTED"},
    {OpenAPI_equipment_status_GREYLISTED, "GREYLISTED"},
};

static void eir_query_roundtrip(abts_case *tc, void *data)
{
    const char *supi = data;
    ogs_sbi_request_t *request;
    ogs_sbi_message_t message;
    ogs_time_t duration;
    int rv;

    memset(&message, 0, sizeof(message));
    message.h.method = (char *)OGS_SBI_HTTP_METHOD_GET;
    message.h.uri = (char *)"/n5g-eir-eic/v1/equipment-status";
    message.param.pei = (char *)"imeisv-4901542032375186";
    message.param.supi = (char *)supi;

    /* The request builder requires a timeout, without starting an NF. */
    duration = ogs_local_conf()->time.message.duration;
    ogs_local_conf()->time.message.duration = ogs_time_from_sec(10);
    request = ogs_sbi_build_request(&message);
    ogs_local_conf()->time.message.duration = duration;
    ABTS_PTR_NOTNULL(tc, request);
    if (!request) return;

    rv = ogs_sbi_parse_request(&message, request);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    ABTS_STR_EQUAL(tc, OGS_SBI_HTTP_METHOD_GET, message.h.method);
    ABTS_STR_EQUAL(tc, "n5g-eir-eic", message.h.service.name);
    ABTS_STR_EQUAL(tc, OGS_SBI_API_V1, message.h.api.version);
    ABTS_STR_EQUAL(tc, OGS_SBI_RESOURCE_NAME_EQUIPMENT_STATUS,
            message.h.resource.component[0]);
    ABTS_STR_EQUAL(tc, "imeisv-4901542032375186", message.param.pei);
    ABTS_STR_EQUAL(tc, supi, message.param.supi);

    ogs_sbi_message_free(&message);
    ogs_sbi_request_free(request);
}

static void eir_response_roundtrip(abts_case *tc, void *data)
{
    const eir_status_case_t *test = data;
    OpenAPI_eir_response_data_t body;
    ogs_sbi_message_t message, parsed;
    ogs_sbi_response_t *response;
    int rv;

    ABTS_STR_EQUAL(tc, test->name,
            OpenAPI_equipment_status_ToString(test->value));
    ABTS_INT_EQUAL(tc, test->value,
            OpenAPI_equipment_status_FromString((char *)test->name));

    memset(&body, 0, sizeof(body));
    body.status = test->value;
    memset(&message, 0, sizeof(message));
    message.EirResponseData = &body;

    response = ogs_sbi_build_response(&message, OGS_SBI_HTTP_STATUS_OK);
    ABTS_PTR_NOTNULL(tc, response);
    if (!response) return;

    /* The client transport normally copies the originating request header. */
    response->h.method = ogs_strdup(OGS_SBI_HTTP_METHOD_GET);
    response->h.uri = ogs_strdup("/n5g-eir-eic/v1/equipment-status");
    rv = ogs_sbi_parse_response(&parsed, response);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    ABTS_INT_EQUAL(tc, OGS_SBI_HTTP_STATUS_OK, parsed.res_status);
    ABTS_STR_EQUAL(tc, OGS_SBI_CONTENT_JSON_TYPE, parsed.http.content_type);
    ABTS_PTR_NOTNULL(tc, parsed.EirResponseData);
    if (parsed.EirResponseData)
        ABTS_INT_EQUAL(tc, test->value, parsed.EirResponseData->status);

    ogs_sbi_message_free(&parsed);
    ogs_sbi_response_free(response);
}

static void eir_malformed_response(abts_case *tc, void *data)
{
    cJSON *item = cJSON_Parse(data);
    OpenAPI_eir_response_data_t *body;
    int id = ogs_log_get_domain_id("core");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    ABTS_PTR_NOTNULL(tc, item);
    if (!item) return;

    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    body = OpenAPI_eir_response_data_parseFromJSON(item);
    ogs_log_set_domain_level(id, level);
    ABTS_PTR_EQUAL(tc, NULL, body);

    OpenAPI_eir_response_data_free(body);
    cJSON_Delete(item);
}

static void eir_unknown_status(abts_case *tc, void *data)
{
    cJSON *item = cJSON_Parse("{\"status\":\"BOGUS\"}");
    OpenAPI_eir_response_data_t *body;

    ABTS_PTR_NOTNULL(tc, item);
    if (!item) return;

    ABTS_INT_EQUAL(tc, OpenAPI_equipment_status_NULL,
            OpenAPI_equipment_status_FromString("BOGUS"));
    /* The generated model accepts unknown enum strings as status_NULL. */
    body = OpenAPI_eir_response_data_parseFromJSON(item);
    ABTS_PTR_NOTNULL(tc, body);
    if (body)
        ABTS_INT_EQUAL(tc, OpenAPI_equipment_status_NULL, body->status);

    OpenAPI_eir_response_data_free(body);
    cJSON_Delete(item);
}

static void eir_problem_roundtrip(abts_case *tc, void *data)
{
    OpenAPI_problem_details_t problem;
    ogs_sbi_message_t message, parsed;
    ogs_sbi_response_t *response;
    int rv;

    memset(&problem, 0, sizeof(problem));
    problem.is_status = true;
    problem.status = OGS_SBI_HTTP_STATUS_NOT_FOUND;
    problem.cause = (char *)"ERROR_EQUIPMENT_UNKNOWN";
    memset(&message, 0, sizeof(message));
    message.http.content_type = (char *)OGS_SBI_CONTENT_PROBLEM_TYPE;
    message.ProblemDetails = &problem;

    response = ogs_sbi_build_response(&message, problem.status);
    ABTS_PTR_NOTNULL(tc, response);
    if (!response) return;

    /* The client transport normally copies the originating request header. */
    response->h.method = ogs_strdup(OGS_SBI_HTTP_METHOD_GET);
    response->h.uri = ogs_strdup("/n5g-eir-eic/v1/equipment-status");
    rv = ogs_sbi_parse_response(&parsed, response);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    ABTS_INT_EQUAL(tc, OGS_SBI_HTTP_STATUS_NOT_FOUND, parsed.res_status);
    ABTS_STR_EQUAL(tc, OGS_SBI_CONTENT_PROBLEM_TYPE, parsed.http.content_type);
    ABTS_PTR_NOTNULL(tc, parsed.ProblemDetails);
    if (parsed.ProblemDetails) {
        ABTS_TRUE(tc, parsed.ProblemDetails->is_status);
        ABTS_INT_EQUAL(tc, OGS_SBI_HTTP_STATUS_NOT_FOUND,
                parsed.ProblemDetails->status);
        ABTS_STR_EQUAL(tc, "ERROR_EQUIPMENT_UNKNOWN",
                parsed.ProblemDetails->cause);
    }

    ogs_sbi_message_free(&parsed);
    ogs_sbi_response_free(response);
}

/* oneOf union (x-open5gs-union): SmSubsData is a bare array or an
 * ExtendedSmSubsData object on the wire, never a wrapper object */
static void sbi_message_test12(abts_case *tc, void *data)
{
    const char *sm_array =
        "{\"smData\":[{\"singleNssai\":{\"sst\":1},"
        "\"dnnConfigurations\":{\"internet\":{"
        "\"pduSessionTypes\":{\"defaultSessionType\":\"IPV4\"},"
        "\"sscModes\":{\"defaultSscMode\":\"SSC_MODE_1\"}}}}]}";
    const char *sm_extended =
        "{\"smData\":{\"sharedSmSubsDataIds\":[\"12345-shared-1\"]}}";
    const char *sm_bad_item =
        "{\"smData\":[{\"singleNssai\":{\"sst\":1}},1]}";

    int id = ogs_log_get_domain_id("core");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    cJSON *item = NULL;
    char *content = NULL;
    OpenAPI_provisioned_data_sets_t *sets = NULL;
    OpenAPI_provisioned_data_sets_t *copy = NULL;
    OpenAPI_sm_subs_data_t *sm_data = NULL;

    /* array alternative, relayed by the UDM with _copy() */
    item = cJSON_Parse(sm_array);
    ABTS_PTR_NOTNULL(tc, item);
    sets = OpenAPI_provisioned_data_sets_parseFromJSON(item);
    cJSON_Delete(item);
    ABTS_PTR_NOTNULL(tc, sets);
    ABTS_PTR_NOTNULL(tc, sets->sm_data);
    ABTS_PTR_NOTNULL(tc,
            sets->sm_data->session_management_subscription_data_list);
    ABTS_INT_EQUAL(tc, 1,
            sets->sm_data->session_management_subscription_data_list->count);
    ABTS_TRUE(tc, sets->sm_data->extended_sm_subs_data == NULL);

    copy = OpenAPI_provisioned_data_sets_copy(NULL, sets);
    ABTS_PTR_NOTNULL(tc, copy);
    ABTS_PTR_NOTNULL(tc, copy->sm_data);
    ABTS_PTR_NOTNULL(tc,
            copy->sm_data->session_management_subscription_data_list);
    ABTS_INT_EQUAL(tc, 1,
            copy->sm_data->session_management_subscription_data_list->count);

    item = OpenAPI_provisioned_data_sets_convertToJSON(copy);
    ABTS_PTR_NOTNULL(tc, item);
    ABTS_TRUE(tc, cJSON_IsArray(
                cJSON_GetObjectItemCaseSensitive(item, "smData")));
    content = cJSON_PrintUnformatted(item);
    ABTS_STR_EQUAL(tc, sm_array, content);
    ogs_free(content);
    cJSON_Delete(item);
    OpenAPI_provisioned_data_sets_free(copy);
    OpenAPI_provisioned_data_sets_free(sets);

    /* object alternative */
    item = cJSON_Parse(sm_extended);
    ABTS_PTR_NOTNULL(tc, item);
    sets = OpenAPI_provisioned_data_sets_parseFromJSON(item);
    cJSON_Delete(item);
    ABTS_PTR_NOTNULL(tc, sets);
    ABTS_PTR_NOTNULL(tc, sets->sm_data);
    ABTS_PTR_NOTNULL(tc, sets->sm_data->extended_sm_subs_data);
    ABTS_TRUE(tc,
            sets->sm_data->session_management_subscription_data_list == NULL);

    item = OpenAPI_provisioned_data_sets_convertToJSON(sets);
    ABTS_PTR_NOTNULL(tc, item);
    content = cJSON_PrintUnformatted(item);
    ABTS_STR_EQUAL(tc, sm_extended, content);
    ogs_free(content);
    cJSON_Delete(item);
    OpenAPI_provisioned_data_sets_free(sets);

    /* a wrong item after a valid one */
    item = cJSON_Parse(sm_bad_item);
    ABTS_PTR_NOTNULL(tc, item);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    sets = OpenAPI_provisioned_data_sets_parseFromJSON(item);
    ogs_log_set_domain_level(id, level);
    cJSON_Delete(item);
    ABTS_TRUE(tc, sets == NULL);

    /* exactly one alternative must be set: none ... */
    sm_data = OpenAPI_sm_subs_data_create(NULL, NULL);
    ABTS_PTR_NOTNULL(tc, sm_data);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_TRUE(tc, OpenAPI_sm_subs_data_convertToJSON(sm_data) == NULL);
    ogs_log_set_domain_level(id, level);
    OpenAPI_sm_subs_data_free(sm_data);

    /* ... or both, each valid on its own so that only the check fails */
    item = cJSON_Parse(sm_array);
    ABTS_PTR_NOTNULL(tc, item);
    sets = OpenAPI_provisioned_data_sets_parseFromJSON(item);
    cJSON_Delete(item);
    ABTS_PTR_NOTNULL(tc, sets);
    item = cJSON_Parse(sm_extended);
    ABTS_PTR_NOTNULL(tc, item);
    copy = OpenAPI_provisioned_data_sets_parseFromJSON(item);
    cJSON_Delete(item);
    ABTS_PTR_NOTNULL(tc, copy);

    sm_data = sets->sm_data;
    sm_data->extended_sm_subs_data = copy->sm_data->extended_sm_subs_data;
    copy->sm_data->extended_sm_subs_data = NULL;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_TRUE(tc, OpenAPI_sm_subs_data_convertToJSON(sm_data) == NULL);
    ogs_log_set_domain_level(id, level);
    OpenAPI_provisioned_data_sets_free(sets);
    OpenAPI_provisioned_data_sets_free(copy);
}

/* 5gAuthData preserves the selected object, string or explicit null value. */
static void sbi_message_test13(abts_case *tc, void *data)
{
    const char *cases[] = {
        ("{\"authType\":\"5G_AKA\",\"5gAuthData\":{"
        "\"rand\":\"00112233445566778899aabbccddeeff\","
        "\"hxresStar\":\"00112233445566778899aabbccddeeff\","
        "\"autn\":\"00112233445566778899aabbccddeeff\"},\"_links\":{}}"),
        ("{\"authType\":\"EAP_AKA_PRIME\","
        "\"5gAuthData\":\"cGF5bG9hZA==\",\"_links\":{}}"),
        "{\"authType\":\"EAP_AKA_PRIME\",\"5gAuthData\":null,\"_links\":{}}"
    };
    OpenAPI_ue_authentication_ctx_t *ctx, *copy;
    OpenAPI_ue_authentication_ctx_5g_auth_data_t auth_data;
    OpenAPI_av5g_aka_t av = {0};
    cJSON *item, *encoded;
    size_t i;
    int id = ogs_log_get_domain_id("core");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        item = cJSON_Parse(cases[i]);
        ABTS_PTR_NOTNULL(tc, item);
        ctx = OpenAPI_ue_authentication_ctx_parseFromJSON(item);
        ABTS_PTR_NOTNULL(tc, ctx);
        if (ctx) {
            ABTS_PTR_NOTNULL(tc, ctx->_5g_auth_data);
            if (ctx->_5g_auth_data) {
                ABTS_INT_EQUAL(tc, i == 0,
                        ctx->_5g_auth_data->av5g_aka != NULL);
                ABTS_INT_EQUAL(tc, i == 1,
                        ctx->_5g_auth_data->eap_payload != NULL);
                ABTS_INT_EQUAL(tc, i == 2,
                        ctx->_5g_auth_data->is_eap_payload_null);
            }
            copy = OpenAPI_ue_authentication_ctx_copy(NULL, ctx);
            ABTS_PTR_NOTNULL(tc, copy);
            if (copy) {
                encoded = OpenAPI_ue_authentication_ctx_convertToJSON(copy);
                ABTS_PTR_NOTNULL(tc, encoded);
                ABTS_TRUE(tc, cJSON_Compare(item, encoded, true));
                cJSON_Delete(encoded);
                OpenAPI_ue_authentication_ctx_free(copy);
            }
            OpenAPI_ue_authentication_ctx_free(ctx);
        }
        cJSON_Delete(item);
    }

    memset(&auth_data, 0, sizeof(auth_data));

    /* No alternative selected. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    item = OpenAPI_ue_authentication_ctx_5g_auth_data_convertToJSON(&auth_data);
    ogs_log_set_domain_level(id, level);
    ABTS_TRUE(tc, item == NULL);
    cJSON_Delete(item);

    /* Both object and string alternatives selected. */
    av.rand = av.hxres_star = av.autn = (char *)"00112233445566778899aabbccddeeff";
    auth_data.av5g_aka = &av;
    auth_data.eap_payload = (char *)"cGF5bG9hZA==";
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    item = OpenAPI_ue_authentication_ctx_5g_auth_data_convertToJSON(&auth_data);
    ogs_log_set_domain_level(id, level);
    ABTS_TRUE(tc, item == NULL);
    cJSON_Delete(item);

    /* Explicit null and a string value cannot both be selected. */
    auth_data.av5g_aka = NULL;
    auth_data.is_eap_payload_null = true;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    item = OpenAPI_ue_authentication_ctx_5g_auth_data_convertToJSON(&auth_data);
    ogs_log_set_domain_level(id, level);
    ABTS_TRUE(tc, item == NULL);
    cJSON_Delete(item);
}

static void sbi_message_test14(abts_case *tc, void *data)
{
    const struct {
        const char *uri;
        int expected;
    } cases[] = {
        /* URI from the CIFuzz input: 20 f7 3a 2f 2f 26. */
        { "\xf7://&", OGS_ERROR },
        /* Absolute URIs without a path must not start tokenization. */
        { "http://localhost", OGS_ERROR },
        { "https://localhost:7777", OGS_ERROR },
        { "http://[::1]:7777", OGS_ERROR },
        { "http://localhost?key=value", OGS_ERROR },
        { "http://localhost#fragment", OGS_ERROR },
        /* Empty paths and missing API versions are also invalid. */
        { "", OGS_ERROR },
        { "/", OGS_ERROR },
        { "http://localhost/", OGS_ERROR },
        { "/nnrf-nfm", OGS_ERROR },
        /* Preserve relative/absolute URI parsing and percent decoding. */
        { "/nnrf-nfm/v1/nf-instances", OGS_OK },
        { "http://localhost/nnrf-nfm/v1/nf-instances", OGS_OK },
        { "https://localhost:7777/nnrf-nfm/v1/nf-instances", OGS_OK },
        { "http://[::1]:7777/nnrf-nfm/v1/nf-instances", OGS_OK },
        { "/nnrf%2dnfm/v1/nf%2dinstances", OGS_OK },
    };
    ogs_sbi_header_t header;
    ogs_sbi_message_t message;
    int id = ogs_log_get_domain_id("sbi");
    ogs_log_level_e level = ogs_log_get_domain_level(id);
    int rv;
    size_t i;

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        memset(&header, 0, sizeof(header));
        header.method = ogs_strdup(OGS_SBI_HTTP_METHOD_GET);
        header.uri = ogs_strdup(cases[i].uri);
        ABTS_PTR_NOTNULL(tc, header.method);
        ABTS_PTR_NOTNULL(tc, header.uri);

        if (cases[i].expected == OGS_ERROR &&
                level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(id, OGS_LOG_FATAL);
        rv = ogs_sbi_parse_header(&message, &header);
        ogs_log_set_domain_level(id, level);
        ABTS_INT_EQUAL(tc, cases[i].expected, rv);
        if (rv == OGS_OK) {
            ABTS_STR_EQUAL(tc, "nnrf-nfm", message.h.service.name);
            ABTS_STR_EQUAL(tc, "v1", message.h.api.version);
            ABTS_STR_EQUAL(tc, "nf-instances",
                    message.h.resource.component[0]);
            ABTS_PTR_EQUAL(tc, NULL, message.h.resource.component[1]);
        }

        ogs_sbi_header_free(&header);
        ogs_free(header.uri);
    }
}

/*
 * Issue #5343: a resource ID must match the entire decimal representation
 * emitted by the NF. In particular, atoll() accepted a numeric prefix and
 * narrowing 2^32 + 17 to uint32_t could select the same slot as "17".
 *
 * The parser checks the representable range. Whether a particular pool
 * contains an object at the resulting index is a separate lookup decision.
 */
static void sbi_resource_index_test(abts_case *tc, void *data)
{
    static const char *invalid[] = {
        "", "0", "00", "017", "+17", "-17", " 17", "17 ", "17\n",
        "17tail", "1a7", "abc", "17.0", "0x11",
        "4294967313",          /* 2^32 + 17 */
        "18446744073709551633" /* 2^64 + 17 */
    };
    int id = ogs_log_get_domain_id("sbi");
    ogs_log_level_e level = ogs_log_get_domain_level(id);
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    char limit[32], above_limit[32];
    uint32_t index = 0;
    size_t i;
    bool ok;

    ogs_snprintf(limit, sizeof(limit), "%u", (unsigned)OGS_MAX_POOL_ID);
    ogs_snprintf(above_limit, sizeof(above_limit), "%u",
            (unsigned)OGS_MAX_POOL_ID + 1U);

    ABTS_TRUE(tc, ogs_sbi_resource_index_from_string(&index, "1"));
    ABTS_INT_EQUAL(tc, 1, index);
    ABTS_TRUE(tc, ogs_sbi_resource_index_from_string(&index, "17"));
    ABTS_INT_EQUAL(tc, 17, index);
    ABTS_TRUE(tc, ogs_sbi_resource_index_from_string(&index, limit));
    ABTS_INT_EQUAL(tc, OGS_MAX_POOL_ID, index);

    /*
     * Seed the output with a value distinct from both zero and the prefix
     * 17. A failed conversion must neither clear it nor publish a partial
     * result. Silence only the expected SBI and core errors during each
     * call, since the decimal conversion itself is done in lib/core.
     */
    index = 42;
    ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ogs_log_set_domain_level(core, OGS_LOG_FATAL);
    ok = ogs_sbi_resource_index_from_string(&index, above_limit);
    ogs_log_set_domain_level(id, level);
    ogs_log_set_domain_level(core, core_level);
    ABTS_TRUE(tc, !ok);
    ABTS_INT_EQUAL(tc, 42, index);

    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        char reason[128];

        index = 42;
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
        ogs_log_set_domain_level(core, OGS_LOG_FATAL);
        ok = ogs_sbi_resource_index_from_string(&index, invalid[i]);
        ogs_log_set_domain_level(id, level);
        ogs_log_set_domain_level(core, core_level);

        ogs_snprintf(reason, sizeof(reason),
                "Invalid resource ID case %u returned %d with index %u",
                (unsigned)i, (int)ok, (unsigned)index);
        ABTS_ASSERT(tc, reason, !ok && index == 42);
    }
}

/*
 * SupportedFeatures (TS 29.571) allows an empty string, meaning no
 * feature, and has no length limit. Only features 1-64 are kept.
 */
static void sbi_supported_features_test(abts_case *tc, void *data)
{
    static const char *invalid[] = {
        NULL, " 1", "1 ", "+1", "0x1", "1g", "g0000000000000001",
    };
    int id = ogs_log_get_domain_id("sbi");
    ogs_log_level_e level = ogs_log_get_domain_level(id);
    int core = ogs_log_get_domain_id("core");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    uint64_t features = 0;
    size_t i;
    bool ok;

    features = 42;
    ABTS_TRUE(tc, ogs_sbi_supported_features_from_string(&features, ""));
    ABTS_TRUE(tc, features == 0);

    ABTS_TRUE(tc, ogs_sbi_supported_features_from_string(&features, "1f"));
    ABTS_TRUE(tc, features == 0x1f);

    /* Characters before the last 16 describe features 65 and above */
    ABTS_TRUE(tc, ogs_sbi_supported_features_from_string(
                &features, "f0000000000000001"));
    ABTS_TRUE(tc, features == 1);
    ABTS_TRUE(tc, ogs_sbi_supported_features_from_string(
                &features, "1234ffffffffffffffff"));
    ABTS_TRUE(tc, features == UINT64_MAX);

    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        char reason[128];

        features = 42;
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
        ogs_log_set_domain_level(core, OGS_LOG_FATAL);
        ok = ogs_sbi_supported_features_from_string(&features, invalid[i]);
        ogs_log_set_domain_level(id, level);
        ogs_log_set_domain_level(core, core_level);

        ogs_snprintf(reason, sizeof(reason),
                "Invalid SupportedFeatures case %u returned %d",
                (unsigned)i, (int)ok);
        ABTS_ASSERT(tc, reason, !ok && features == 42);
    }
}

/*
 * Issue #5327: a BitRate from another NF must be validated, and a value
 * that does not fit in the NGAP BitRate must be capped.
 */
static void sbi_bitrate_test(abts_case *tc, void *data)
{
    static const struct {
        const char *str;
        bool valid;
        uint64_t bitrate;
    } cases[] = {
        { "0 bps", true, 0 },
        { "1 bps", true, 1 },
        { "100 Kbps", true, 100000ULL },
        { "1.5 Kbps", true, 1500ULL },
        { "1.5 Mbps", true, 1500000ULL },
        { "1.0009 Kbps", true, 1000ULL },       /* below 1 bps dropped */
        { "10 Gbps", true, 10000000000ULL },
        { "4 Tbps", true, OGS_MAX_BITRATE_NGAP },
        { "5 Tbps", true, OGS_MAX_BITRATE_NGAP },   /* capped */
        { "99999999999999999999999 bps", true, OGS_MAX_BITRATE_NGAP },

        { "nan Mbps", false, 0 },
        { "inf Gbps", false, 0 },
        { "-1 Mbps", false, 0 },
        { "+1 Mbps", false, 0 },
        { " 1 Mbps", false, 0 },
        { "1e3 Mbps", false, 0 },
        { "0x10 Mbps", false, 0 },
        { "1. Mbps", false, 0 },
        { ".5 Mbps", false, 0 },
        { "0.5 bps", false, 0 },                /* positive, below 1 bps */
        { "1 mbps", false, 0 },
        { "1 Mbps ", false, 0 },
        { "1  Mbps", false, 0 },
        { "1", false, 0 },
        { "Mbps", false, 0 },
        { "", false, 0 },
    };
    ogs_bitrate_t ambr;
    uint64_t bitrate;
    int id = ogs_log_get_domain_id("sbi");
    ogs_log_level_e level = ogs_log_get_domain_level(id);
    bool quiet = level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG;
    int i;

    for (i = 0; i < (int)OGS_ARRAY_SIZE(cases); i++) {
        if (!cases[i].valid && quiet)
            ogs_log_set_domain_level(id, OGS_LOG_FATAL);
        bitrate = 12345;
        ABTS_INT_EQUAL(tc, cases[i].valid,
                ogs_sbi_parse_bitrate(&bitrate, cases[i].str));
        if (cases[i].valid) {
            ABTS_TRUE(tc, bitrate == cases[i].bitrate);
        } else {
            ABTS_TRUE(tc, bitrate == 12345); /* untouched on error */
        }
        /* Validation only */
        ABTS_INT_EQUAL(tc, cases[i].valid,
                ogs_sbi_parse_bitrate(NULL, cases[i].str));
        if (!cases[i].valid && quiet)
            ogs_log_set_domain_level(id, level);
    }

    if (quiet)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_sbi_parse_bitrate(&bitrate, NULL));

    /* AMBR is updated only when both directions are valid */
    ambr.uplink = 1;
    ambr.downlink = 2;
    ABTS_TRUE(tc, !ogs_sbi_parse_ambr(&ambr, "1 Mbps", "nan Mbps"));
    ogs_log_set_domain_level(id, level);
    ABTS_TRUE(tc, ambr.uplink == 1 && ambr.downlink == 2);
    ABTS_TRUE(tc, ogs_sbi_parse_ambr(&ambr, "1 Mbps", "0 bps"));
    ABTS_TRUE(tc, ambr.uplink == 1000000ULL && ambr.downlink == 0);
}

/* A bad cell ID must not leave the new TAC paired with the old cell. */
static void sbi_location_conversion_test(abts_case *tc, void *data)
{
    int core = ogs_log_get_domain_id("core");
    int sbi = ogs_log_get_domain_id("sbi");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e sbi_level = ogs_log_get_domain_level(sbi);
    OpenAPI_nr_location_t location = { 0 };
    OpenAPI_tai_t tai = { 0 };
    OpenAPI_ncgi_t ncgi = { 0 };
    ogs_5gs_tai_t parsed_tai = { 0 };
    ogs_nr_cgi_t parsed_cgi = { 0 };
    OpenAPI_plmn_id_t plmn = { 0 };

    plmn.mcc = "001";
    plmn.mnc = "01";
    tai.plmn_id = &plmn;
    ncgi.plmn_id = &plmn;
    location.tai = &tai;
    location.ncgi = &ncgi;
    tai.tac = "000011";
    ncgi.nr_cell_id = "fffffffff";
    ABTS_TRUE(tc, ogs_sbi_parse_nr_location(
                &parsed_tai, &parsed_cgi, &location));
    ABTS_INT_EQUAL(tc, 17, parsed_tai.tac.v);
    ABTS_TRUE(tc, parsed_cgi.cell_id == 0xfffffffffULL);

    ogs_log_set_domain_level(core, OGS_LOG_FATAL);
    ogs_log_set_domain_level(sbi, OGS_LOG_FATAL);
    tai.tac = "000012";
    ncgi.nr_cell_id = "1000000000";
    ABTS_TRUE(tc, !ogs_sbi_parse_nr_location(
                &parsed_tai, &parsed_cgi, &location));
    ABTS_INT_EQUAL(tc, 17, parsed_tai.tac.v);
    ABTS_TRUE(tc, parsed_cgi.cell_id == 0xfffffffffULL);
    tai.tac = "1000000";
    ncgi.nr_cell_id = "1";
    ABTS_TRUE(tc, !ogs_sbi_parse_nr_location(
                &parsed_tai, &parsed_cgi, &location));
    ABTS_INT_EQUAL(tc, 17, parsed_tai.tac.v);
    ABTS_TRUE(tc, parsed_cgi.cell_id == 0xfffffffffULL);
    ogs_log_set_domain_level(sbi, sbi_level);
    ogs_log_set_domain_level(core, core_level);
}

static void sbi_teid_test(abts_case *tc, void *data)
{
    static const char *invalid[] = {
        NULL, "", "1", "0000001", "000000001", "100000001",
        "0x000001", " 0000001", "+0000001", "0000001g"
    };
    int core = ogs_log_get_domain_id("core");
    int sbi = ogs_log_get_domain_id("sbi");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e sbi_level = ogs_log_get_domain_level(sbi);
    uint32_t teid = 0;
    size_t i;

    ABTS_TRUE(tc, ogs_sbi_teid_from_string(&teid, "00000001"));
    ABTS_INT_EQUAL(tc, 1, teid);
    ABTS_TRUE(tc, ogs_sbi_teid_from_string(&teid, "aBcDeF01"));
    ABTS_TRUE(tc, teid == 0xabcdef01U);
    ABTS_TRUE(tc, ogs_sbi_teid_from_string(&teid, "ffffffff"));
    ABTS_TRUE(tc, teid == UINT32_MAX);

    /* Neither truncation nor partial conversion may replace the tunnel. */
    ogs_log_set_domain_level(core, OGS_LOG_FATAL);
    ogs_log_set_domain_level(sbi, OGS_LOG_FATAL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid); i++) {
        teid = 42;
        ABTS_TRUE(tc, !ogs_sbi_teid_from_string(&teid, invalid[i]));
        ABTS_INT_EQUAL(tc, 42, teid);
    }
    ogs_log_set_domain_level(sbi, sbi_level);
    ogs_log_set_domain_level(core, core_level);
}

/*
 * Rejection must precede cache replacement. Even a profile containing
 * only one bad TAC must not become an unrestricted SMF advertisement.
 */
static void sbi_profile_tac_test(abts_case *tc, void *data)
{
    int core = ogs_log_get_domain_id("core");
    int sbi = ogs_log_get_domain_id("sbi");
    ogs_log_level_e core_level = ogs_log_get_domain_level(core);
    ogs_log_level_e sbi_level = ogs_log_get_domain_level(sbi);
    ogs_sbi_nf_instance_t cached = { 0 };
    OpenAPI_nf_profile_t profile = { 0 };
    OpenAPI_smf_info_t smf = { 0 };
    OpenAPI_amf_info_t amf = { 0 };
    OpenAPI_plmn_id_t plmn = { 0 };
    OpenAPI_tai_t tai = { 0 };
    OpenAPI_tai_range_t range = { 0 };
    OpenAPI_tac_range_t endpoints = { 0 };
    OpenAPI_map_t map = { 0 };

    cached.priority = 17;
    profile.is_priority = true;
    profile.priority = 23;
    profile.nf_instance_id = "0e1b3a0c-0000-4000-8000-000000000001";
    profile.nf_type = OpenAPI_nf_type_SMF;
    profile.nf_status = OpenAPI_nf_status_REGISTERED;
    profile.smf_info = &smf;
    plmn.mcc = "001";
    plmn.mnc = "01";
    tai.plmn_id = &plmn;
    tai.tac = "1000000";
    smf.tai_list = OpenAPI_list_create();
    OpenAPI_list_add(smf.tai_list, &tai);

    ogs_log_set_domain_level(core, OGS_LOG_FATAL);
    ogs_log_set_domain_level(sbi, OGS_LOG_FATAL);
    ABTS_TRUE(tc, !ogs_nnrf_nfm_handle_nf_profile(&cached, &profile));
    ABTS_INT_EQUAL(tc, 17, cached.priority);

    /* An AMF map entry must validate both endpoints independently. */
    profile.smf_info = NULL;
    profile.nf_type = OpenAPI_nf_type_AMF;
    profile.amf_info_list = OpenAPI_list_create();
    map.key = "amf";
    map.value = &amf;
    OpenAPI_list_add(profile.amf_info_list, &map);
    amf.tai_range_list = OpenAPI_list_create();
    range.plmn_id = &plmn;
    range.tac_range_list = OpenAPI_list_create();
    OpenAPI_list_add(amf.tai_range_list, &range);
    OpenAPI_list_add(range.tac_range_list, &endpoints);
    endpoints.start = "00001g";
    endpoints.end = "000011";
    ABTS_TRUE(tc, !ogs_nnrf_nfm_handle_nf_profile(&cached, &profile));
    ABTS_INT_EQUAL(tc, 17, cached.priority);
    endpoints.start = "000001";
    endpoints.end = "1000011";
    ABTS_TRUE(tc, !ogs_nnrf_nfm_handle_nf_profile(&cached, &profile));
    ABTS_INT_EQUAL(tc, 17, cached.priority);
    ogs_log_set_domain_level(sbi, sbi_level);
    ogs_log_set_domain_level(core, core_level);

    OpenAPI_list_free(range.tac_range_list);
    OpenAPI_list_free(amf.tai_range_list);
    OpenAPI_list_free(profile.amf_info_list);
    OpenAPI_list_free(smf.tai_list);
}

abts_suite *test_sbi_message(abts_suite *suite)
{
    size_t i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, sbi_message_test1, NULL);
    abts_run_test(suite, sbi_message_test2, NULL);
    abts_run_test(suite, sbi_message_test3, NULL);
    abts_run_test(suite, sbi_message_test4, NULL);
    abts_run_test(suite, sbi_message_test5, NULL);
    abts_run_test(suite, sbi_message_test6, NULL);
    abts_run_test(suite, sbi_message_test7, NULL);
    abts_run_test(suite, sbi_message_test8, NULL);
    abts_run_test(suite, sbi_message_test9, NULL);
    abts_run_test(suite, sbi_message_test10, NULL);
    abts_run_test(suite, eir_query_roundtrip,
            (void *)"imsi-001010123456789");
    abts_run_test(suite, eir_query_roundtrip, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(eir_status_cases); i++)
        abts_run_test(suite, eir_response_roundtrip,
                (void *)&eir_status_cases[i]);
    abts_run_test(suite, eir_malformed_response, (void *)"{}");
    abts_run_test(suite, eir_malformed_response, (void *)"{\"status\":1}");
    abts_run_test(suite, eir_malformed_response, (void *)"{\"status\":null}");
    abts_run_test(suite, eir_unknown_status, NULL);
    abts_run_test(suite, eir_problem_roundtrip, NULL);
    abts_run_test(suite, sbi_message_test12, NULL);
    abts_run_test(suite, sbi_message_test13, NULL);
    abts_run_test(suite, sbi_message_test14, NULL);
    abts_run_test(suite, sbi_resource_index_test, NULL);
    abts_run_test(suite, sbi_supported_features_test, NULL);
    abts_run_test(suite, sbi_location_conversion_test, NULL);
    abts_run_test(suite, sbi_teid_test, NULL);
    abts_run_test(suite, sbi_profile_tac_test, NULL);
    abts_run_test(suite, sbi_bitrate_test, NULL);

    return suite;
}
