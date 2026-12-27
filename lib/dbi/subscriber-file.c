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

#include "yaml-document-private.h"

/*
 * Subscribers in subscriber_file are converted to the documents that MongoDB
 * would return, and read by the same code. To add a key, add it to the tables
 * below or in yaml-document.c, and to the code that reads the documents. The
 * subscribers in MongoDB are checked with the same tables.
 */

static OGS_LIST(subscriber_list);

static const ogs_dbi_field_t ip_fields[] = {
    { .key = OGS_IPV4_STRING, .type = OGS_DBI_FIELD_IPV4 },
    { .key = OGS_IPV6_STRING, .type = OGS_DBI_FIELD_IPV6 },
    { .key = NULL },
};

static const ogs_dbi_field_t session_fields[] = {
    { .key = OGS_NAME_STRING, .type = OGS_DBI_FIELD_STRING,
        .max = OGS_MAX_DNN_LEN, .required = true },
    { .key = OGS_TYPE_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = OGS_PDU_SESSION_TYPE_IPV4V6, .required = true },
    { .key = OGS_AMBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields, .required = true,
        .optional_in_mongodb = true },
    { .key = OGS_QOS_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_session_qos_fields, .required = true },
    { .key = OGS_PCC_RULE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_pcc_rule_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_PCC_RULE },
    { .key = OGS_UE_STRING, .type = OGS_DBI_FIELD_OBJECT, .child = ip_fields },
    { .key = OGS_SMF_STRING, .type = OGS_DBI_FIELD_OBJECT, .child = ip_fields },
    { .key = OGS_IPV4_FRAMED_ROUTES_STRING, .type = OGS_DBI_FIELD_IPV4_PREFIX,
        .max_num_of_item = OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI },
    { .key = OGS_IPV6_FRAMED_ROUTES_STRING, .type = OGS_DBI_FIELD_IPV6_PREFIX,
        .max_num_of_item = OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI },
    { .key = OGS_LBO_ROAMING_ALLOWED_STRING, .type = OGS_DBI_FIELD_BOOL },
    { .key = NULL },
};

/* TS 29.503 requires at least 1 DNN in SnssaiInfo, so also in MongoDB */
static const ogs_dbi_field_t slice_fields[] = {
    { .key = OGS_SST_STRING, .type = OGS_DBI_FIELD_INT32, .max = UINT8_MAX,
        .required = true },
    { .key = OGS_SD_STRING, .type = OGS_DBI_FIELD_HEX, .max = 6 },
    { .key = OGS_DEFAULT_INDICATOR_STRING, .type = OGS_DBI_FIELD_BOOL },
    { .key = OGS_SESSION_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t security_fields[] = {
    { .key = OGS_K_STRING, .type = OGS_DBI_FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .required = true },
    { .key = OGS_OPC_STRING, .type = OGS_DBI_FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .choice = true, .choice_compat = true },
    { .key = OGS_OP_STRING, .type = OGS_DBI_FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .choice = true, .choice_compat = true },
    { .key = OGS_AMF_STRING, .type = OGS_DBI_FIELD_HEX, .max = OGS_AMF_LEN * 2,
        .required = true },
    /* A fixed RAND, if it is not 0. Only the HSS uses it */
    { .key = OGS_RAND_STRING, .type = OGS_DBI_FIELD_HEX,
        .max = OGS_RAND_LEN * 2, .mongodb_only = true },
    /* Always stored, so that it can be updated in place */
    { .key = OGS_SQN_STRING, .type = OGS_DBI_FIELD_INT64, .max = OGS_MAX_SQN,
        .default_value = "0" },
    { .key = NULL },
};

static const ogs_dbi_field_t sip_header_fields[] = {
    { .key = "header", .type = OGS_DBI_FIELD_STRING, .required = true },
    { .key = "content", .type = OGS_DBI_FIELD_STRING },
    { .key = NULL },
};

static const ogs_dbi_field_t sdp_line_fields[] = {
    { .key = "line", .type = OGS_DBI_FIELD_STRING, .required = true },
    { .key = "content", .type = OGS_DBI_FIELD_STRING },
    { .key = NULL },
};

/* Service Point Trigger, with the values in 3GPP TS 29.228 Annex E */
static const ogs_dbi_field_t spt_fields[] = {
    { .key = "condition_negated", .type = OGS_DBI_FIELD_INT32, .max = 1 },
    { .key = "group", .type = OGS_DBI_FIELD_INT32, .max = INT32_MAX },
    { .key = "method", .type = OGS_DBI_FIELD_STRING, .choice = true },
    { .key = "session_case", .type = OGS_DBI_FIELD_INT32, .max = 4,
        .choice = true },
    { .key = "sip_header", .type = OGS_DBI_FIELD_OBJECT,
        .child = sip_header_fields, .choice = true },
    { .key = "sdp_line", .type = OGS_DBI_FIELD_OBJECT,
        .child = sdp_line_fields, .choice = true },
    { .key = "request_uri", .type = OGS_DBI_FIELD_STRING, .choice = true },
    { .key = NULL },
};

static const ogs_dbi_field_t trigger_point_fields[] = {
    { .key = "condition_type_cnf", .type = OGS_DBI_FIELD_INT32, .max = 1,
        .required = true },
    { .key = "spt", .type = OGS_DBI_FIELD_OBJECT, .child = spt_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_SPT, .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t application_server_fields[] = {
    { .key = "server_name", .type = OGS_DBI_FIELD_STRING, .required = true },
    { .key = "default_handling", .type = OGS_DBI_FIELD_INT32, .max = 1 },
    { .key = "include_register_request", .type = OGS_DBI_FIELD_BOOL },
    { .key = "include_register_response", .type = OGS_DBI_FIELD_BOOL },
    { .key = NULL },
};

static const ogs_dbi_field_t ifc_fields[] = {
    { .key = "priority", .type = OGS_DBI_FIELD_INT32, .max = INT32_MAX,
        .required = true },
    { .key = "trigger_point", .type = OGS_DBI_FIELD_OBJECT,
        .child = trigger_point_fields, .required = true },
    { .key = "application_server", .type = OGS_DBI_FIELD_OBJECT,
        .child = application_server_fields, .required = true },
    { .key = NULL },
};

/* The default values are the same as in the WebUI */
const ogs_dbi_field_t ogs_dbi_subscriber_fields[] = {
    { .key = "supi", .stored_key = OGS_IMSI_STRING, .type = OGS_DBI_FIELD_BCD,
        .max = OGS_MAX_IMSI_BCD_LEN, .required = true },
    { .key = OGS_SECURITY_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = security_fields, .required = true },
    { .key = OGS_MSISDN_STRING, .type = OGS_DBI_FIELD_BCD,
        .max = OGS_MAX_MSISDN_BCD_LEN,
        .max_num_of_item = OGS_MAX_NUM_OF_MSISDN },
    { .key = OGS_AMBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields, .required = true,
        .optional_in_mongodb = true },
    { .key = OGS_SLICE_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = slice_fields, .max_num_of_item = OGS_MAX_NUM_OF_SLICE,
        .required = true, .optional_in_mongodb = true },
    { .key = "ifc", .type = OGS_DBI_FIELD_OBJECT, .child = ifc_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_IFC },
    { .key = OGS_ACCESS_RESTRICTION_DATA_STRING, .type = OGS_DBI_FIELD_INT32,
        .max = INT32_MAX, .default_value = "32" },
    { .key = OGS_SUBSCRIBER_STATUS_STRING, .type = OGS_DBI_FIELD_INT32,
        .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_OPERATOR_DETERMINED_BARRING_STRING,
        .type = OGS_DBI_FIELD_INT32, .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_NETWORK_ACCESS_MODE_STRING, .type = OGS_DBI_FIELD_INT32,
        .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_SUBSCRIBED_RAU_TAU_TIMER_STRING, .type = OGS_DBI_FIELD_INT32,
        .max = INT32_MAX, .default_value = "12" },
    /* The HSS writes these, and the WebUI can store an empty list for them.
     * They are optional, so a value of another type is left out. The length
     * of a string is limited by the code that reads it. */
    { .key = OGS_MME_HOST_STRING, .type = OGS_DBI_FIELD_STRING,
        .mongodb_only = true, .runtime_metadata = true },
    { .key = OGS_MME_REALM_STRING, .type = OGS_DBI_FIELD_STRING,
        .mongodb_only = true, .runtime_metadata = true },
    { .key = OGS_PURGE_FLAG_STRING, .type = OGS_DBI_FIELD_BOOL,
        .mongodb_only = true, .runtime_metadata = true },
    { .key = NULL },
};

/* Check what the table of fields cannot express. The subscriber must be in
 * subscriber_list, because it is read back like at runtime. */
static int subscriber_validate(ogs_dbi_file_subscriber_t *subscriber)
{
    int rv, i;
    char *supi = NULL;
    bool default_indicator = false;
    ogs_subscription_data_t subscription_data;

    ogs_assert(subscriber);

    supi = ogs_msprintf("%s-%s", OGS_ID_SUPI_TYPE_IMSI, subscriber->imsi);
    if (!supi) {
        ogs_error("ogs_msprintf() failed");
        return OGS_ERROR;
    }

    rv = ogs_dbi_subscription_data(supi, &subscription_data);
    ogs_free(supi);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_subscription_data() failed");
        ogs_subscription_data_free(&subscription_data);
        return rv;
    }

    for (i = 0; i < subscription_data.num_of_slice; i++) {
        if (subscription_data.slice[i].default_indicator)
            default_indicator = true;
    }
    ogs_subscription_data_free(&subscription_data);

    if (!default_indicator) {
        ogs_error("At least 1 Default S-NSSAI is required");
        return OGS_ERROR;
    }

    return OGS_OK;
}

static ogs_dbi_file_subscriber_t *subscriber_find_by_imsi(const char *imsi)
{
    ogs_dbi_file_subscriber_t *subscriber = NULL;

    ogs_assert(imsi);

    ogs_list_for_each(&subscriber_list, subscriber) {
        if (!strcmp(subscriber->imsi, imsi))
            break;
    }

    return subscriber;
}

static void subscriber_free(ogs_dbi_file_subscriber_t *subscriber)
{
    ogs_assert(subscriber);

    if (subscriber->imsi)
        ogs_free(subscriber->imsi);
    if (subscriber->document)
        bson_destroy(subscriber->document);
    ogs_free(subscriber);
}

static int subscriber_add(ogs_yaml_iter_t *iter)
{
    int rv;
    bson_iter_t imsi_iter;
    ogs_dbi_file_subscriber_t *subscriber = NULL;

    subscriber = ogs_calloc(1, sizeof(*subscriber));
    if (!subscriber) {
        ogs_error("ogs_calloc() failed");
        return OGS_ERROR;
    }
    subscriber->document = bson_new();

    rv = ogs_dbi_append_yaml_mapping(
            subscriber->document, ogs_dbi_subscriber_fields, iter);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_append_yaml_mapping() failed");
        subscriber_free(subscriber);
        return rv;
    }

    /* ogs_dbi_append_yaml_mapping() requires supi, so this is always found */
    ogs_assert(bson_iter_init_find(
                &imsi_iter, subscriber->document, OGS_IMSI_STRING));
    subscriber->imsi = ogs_strdup(bson_iter_utf8(&imsi_iter, NULL));
    if (!subscriber->imsi) {
        ogs_error("ogs_strdup() failed");
        subscriber_free(subscriber);
        return OGS_ERROR;
    }

    if (subscriber_find_by_imsi(subscriber->imsi)) {
        ogs_error("Duplicate supi [%s]", subscriber->imsi);
        subscriber_free(subscriber);
        return OGS_ERROR;
    }

    /* From here, ogs_dbi_subscriber_file_final() frees the subscriber */
    ogs_list_add(&subscriber_list, subscriber);

    rv = subscriber_validate(subscriber);
    if (rv != OGS_OK) {
        ogs_error("Invalid subscriber [%s]", subscriber->imsi);
        return rv;
    }

    return OGS_OK;
}

int ogs_dbi_subscriber_file_init(const char *path)
{
    int rv;
    int index = 0;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter, list, iter;

    if (!path)
        return OGS_OK;

    rv = ogs_dbi_load_yaml_file(path, "subscriber", NULL, &document);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_load_yaml_file() failed");
        return rv;
    }

    /* The file has only the key `subscriber`, with a list of mappings */
    ogs_yaml_iter_init_file(&root_iter, document, path);
    ogs_assert(ogs_yaml_iter_next(&root_iter));

    ogs_yaml_iter_recurse(&root_iter, &list);
    while (ogs_yaml_iter_next(&list)) {
        ogs_yaml_iter_recurse(&list, &iter);

        rv = subscriber_add(&iter);
        if (rv != OGS_OK) {
            ogs_error("Cannot add subscriber[%d] in '%s'", index, path);
            ogs_dbi_subscriber_file_final();
            goto out;
        }
        index++;
    }

    ogs_info("Subscribers in '%s': %d", path, index);

out:
    /* The subscribers have copies of all values */
    ogs_yaml_free_file(document);

    return rv;
}

void ogs_dbi_subscriber_file_final(void)
{
    ogs_dbi_file_subscriber_t *subscriber = NULL, *next = NULL;

    ogs_list_for_each_safe(&subscriber_list, next, subscriber) {
        ogs_list_remove(&subscriber_list, subscriber);
        subscriber_free(subscriber);
    }
}

ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find(const char *supi)
{
    const char *prefix = OGS_ID_SUPI_TYPE_IMSI "-";

    ogs_assert(supi);

    /* Only a SUPI with an IMSI can be in the file */
    if (strncmp(supi, prefix, strlen(prefix)))
        return NULL;

    return subscriber_find_by_imsi(supi + strlen(prefix));
}

static bool document_has_msisdn(const bson_t *document, const char *msisdn_bcd)
{
    bson_iter_t iter, child;

    if (!bson_iter_init_find(&iter, document, OGS_MSISDN_STRING))
        return false;

    ogs_assert(bson_iter_recurse(&iter, &child));
    while (bson_iter_next(&child)) {
        if (!strcmp(bson_iter_utf8(&child, NULL), msisdn_bcd))
            return true;
    }

    return false;
}

ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find_by_imsi_or_msisdn(
        const char *imsi_or_msisdn_bcd)
{
    ogs_dbi_file_subscriber_t *subscriber = NULL;

    ogs_assert(imsi_or_msisdn_bcd);

    ogs_list_for_each(&subscriber_list, subscriber) {
        if (!strcmp(subscriber->imsi, imsi_or_msisdn_bcd) ||
            document_has_msisdn(subscriber->document, imsi_or_msisdn_bcd))
            break;
    }

    return subscriber;
}

ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find_by_document(
        const bson_t *document)
{
    bson_iter_t iter;

    ogs_assert(document);

    if (!bson_iter_init_find(&iter, document, OGS_IMSI_STRING) ||
        !BSON_ITER_HOLDS_UTF8(&iter))
        return NULL;

    return subscriber_find_by_imsi(bson_iter_utf8(&iter, NULL));
}

/* The document always has security.sqn. See security_fields. */
static void sqn_iter_init(
        bson_iter_t *sqn_iter, ogs_dbi_file_subscriber_t *subscriber)
{
    bson_iter_t iter;

    ogs_assert(sqn_iter);
    ogs_assert(subscriber);

    ogs_assert(bson_iter_init(&iter, subscriber->document));
    ogs_assert(bson_iter_find_descendant(&iter,
                OGS_SECURITY_STRING "." OGS_SQN_STRING, sqn_iter));
}

int ogs_dbi_file_subscriber_update_sqn(
        ogs_dbi_file_subscriber_t *subscriber, uint64_t sqn)
{
    bson_iter_t sqn_iter;

    sqn_iter_init(&sqn_iter, subscriber);
    bson_iter_overwrite_int64(&sqn_iter, sqn);

    return OGS_OK;
}

int ogs_dbi_file_subscriber_increment_sqn(
        ogs_dbi_file_subscriber_t *subscriber)
{
    bson_iter_t sqn_iter;
    uint64_t sqn;

    /* The same step as ogs_dbi_increment_sqn() uses in MongoDB */
    sqn_iter_init(&sqn_iter, subscriber);
    sqn = (bson_iter_int64(&sqn_iter) + 32) & OGS_MAX_SQN;
    bson_iter_overwrite_int64(&sqn_iter, sqn);

    return OGS_OK;
}

int ogs_dbi_file_subscriber_update_mme(
        ogs_dbi_file_subscriber_t *subscriber,
        const char *mme_host, const char *mme_realm, bool purge_flag)
{
    bson_t *document = NULL;

    ogs_assert(subscriber);
    ogs_assert(mme_host);
    ogs_assert(mme_realm);

    /* A string can change its length, so make a new document */
    document = bson_new();
    bson_copy_to_excluding_noinit(subscriber->document, document,
            OGS_MME_HOST_STRING, OGS_MME_REALM_STRING, OGS_PURGE_FLAG_STRING,
            NULL);

    if (!BSON_APPEND_UTF8(document, OGS_MME_HOST_STRING, mme_host) ||
        !BSON_APPEND_UTF8(document, OGS_MME_REALM_STRING, mme_realm) ||
        !BSON_APPEND_BOOL(document, OGS_PURGE_FLAG_STRING, purge_flag)) {
        ogs_error("[%s] Cannot store the MME", subscriber->imsi);
        bson_destroy(document);
        return OGS_ERROR;
    }

    bson_destroy(subscriber->document);
    subscriber->document = document;

    return OGS_OK;
}
