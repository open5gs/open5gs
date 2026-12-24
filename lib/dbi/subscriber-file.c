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

#include "ogs-dbi.h"

/*
 * Subscribers in subscriber_file are not parsed into C structures like the
 * policies in policy_file (lib/app/ogs-config.c). They are converted to the
 * documents that MongoDB would return, and read by the same code. To add a
 * key, add it to the tables below and to the code that reads the documents.
 */

static OGS_LIST(subscriber_list);

typedef enum {
    FIELD_STRING,
    FIELD_BCD,          /* String of 1 to max decimal digits */
    FIELD_HEX,          /* String of exactly max hexadecimal digits */
    FIELD_IPV4,
    FIELD_IPV6,
    FIELD_IPV4_PREFIX,  /* Such as 10.45.33.0/24 */
    FIELD_IPV6_PREFIX,
    FIELD_INT32,        /* min to max */
    FIELD_INT64,        /* min to max */
    FIELD_BOOL,
    FIELD_OBJECT,       /* Mapping with the fields in child */
} field_type_e;

/*
 * A key in subscriber_file. YAML has no types, but the code that reads the
 * documents expects the types used in MongoDB. This table gives the type of
 * each key, and lets us reject what that code would silently ignore.
 */
typedef struct field_s {
    const char *key;
    const char *stored_key;         /* Key in the document, if not the same */
    field_type_e type;
    uint64_t min;
    uint64_t max;
    int max_num_of_item;            /* 0 if the value is not a list */
    bool required;                  /* If a list, at least 1 entry */
    bool choice;                    /* Exactly one of the keys with this */
    const char *default_value;      /* If the key is not in the file */
    const struct field_s *child;
} field_t;

static const field_t bitrate_fields[] = {
    { .key = OGS_VALUE_STRING, .type = FIELD_INT32, .min = 1,
        .max = INT32_MAX, .required = true },
    { .key = OGS_UNIT_STRING, .type = FIELD_INT32, .max = 4,
        .required = true },
    { .key = NULL },
};

/* AMBR, MBR and GBR */
static const field_t bitrate_pair_fields[] = {
    { .key = OGS_DOWNLINK_STRING, .type = FIELD_OBJECT,
        .child = bitrate_fields, .required = true },
    { .key = OGS_UPLINK_STRING, .type = FIELD_OBJECT,
        .child = bitrate_fields, .required = true },
    { .key = NULL },
};

static const field_t arp_fields[] = {
    { .key = OGS_PRIORITY_LEVEL_STRING, .type = FIELD_INT32, .min = 1,
        .max = 15, .required = true },
    { .key = OGS_PRE_EMPTION_CAPABILITY_STRING, .type = FIELD_INT32,
        .min = OGS_5GC_PRE_EMPTION_DISABLED,
        .max = OGS_5GC_PRE_EMPTION_ENABLED, .required = true },
    { .key = OGS_PRE_EMPTION_VULNERABILITY_STRING, .type = FIELD_INT32,
        .min = OGS_5GC_PRE_EMPTION_DISABLED,
        .max = OGS_5GC_PRE_EMPTION_ENABLED, .required = true },
    { .key = NULL },
};

static const field_t session_qos_fields[] = {
    { .key = OGS_INDEX_STRING, .type = FIELD_INT32, .min = 1,
        .max = UINT8_MAX, .required = true },
    { .key = OGS_ARP_STRING, .type = FIELD_OBJECT, .child = arp_fields,
        .required = true },
    { .key = NULL },
};

static const field_t pcc_rule_qos_fields[] = {
    { .key = OGS_INDEX_STRING, .type = FIELD_INT32, .min = 1,
        .max = UINT8_MAX, .required = true },
    { .key = OGS_ARP_STRING, .type = FIELD_OBJECT, .child = arp_fields,
        .required = true },
    { .key = OGS_MBR_STRING, .type = FIELD_OBJECT,
        .child = bitrate_pair_fields },
    { .key = OGS_GBR_STRING, .type = FIELD_OBJECT,
        .child = bitrate_pair_fields },
    { .key = NULL },
};

static const field_t flow_fields[] = {
    { .key = OGS_DIRECTION_STRING, .type = FIELD_INT32,
        .min = OGS_FLOW_DOWNLINK_ONLY, .max = OGS_FLOW_BIDIRECTIONAL,
        .required = true },
    { .key = OGS_DESCRIPTION_STRING, .type = FIELD_STRING, .required = true },
    { .key = NULL },
};

static const field_t pcc_rule_fields[] = {
    { .key = OGS_QOS_STRING, .type = FIELD_OBJECT,
        .child = pcc_rule_qos_fields, .required = true },
    { .key = OGS_FLOW_STRING, .type = FIELD_OBJECT, .child = flow_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE },
    { .key = NULL },
};

static const field_t ip_fields[] = {
    { .key = OGS_IPV4_STRING, .type = FIELD_IPV4 },
    { .key = OGS_IPV6_STRING, .type = FIELD_IPV6 },
    { .key = NULL },
};

static const field_t session_fields[] = {
    { .key = OGS_NAME_STRING, .type = FIELD_STRING, .required = true },
    { .key = OGS_TYPE_STRING, .type = FIELD_INT32, .min = 1,
        .max = OGS_PDU_SESSION_TYPE_IPV4V6, .required = true },
    { .key = OGS_AMBR_STRING, .type = FIELD_OBJECT,
        .child = bitrate_pair_fields, .required = true },
    { .key = OGS_QOS_STRING, .type = FIELD_OBJECT,
        .child = session_qos_fields, .required = true },
    { .key = OGS_PCC_RULE_STRING, .type = FIELD_OBJECT,
        .child = pcc_rule_fields, .max_num_of_item = OGS_MAX_NUM_OF_PCC_RULE },
    { .key = OGS_UE_STRING, .type = FIELD_OBJECT, .child = ip_fields },
    { .key = OGS_SMF_STRING, .type = FIELD_OBJECT, .child = ip_fields },
    { .key = OGS_IPV4_FRAMED_ROUTES_STRING, .type = FIELD_IPV4_PREFIX,
        .max_num_of_item = OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI },
    { .key = OGS_IPV6_FRAMED_ROUTES_STRING, .type = FIELD_IPV6_PREFIX,
        .max_num_of_item = OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI },
    { .key = OGS_LBO_ROAMING_ALLOWED_STRING, .type = FIELD_BOOL },
    { .key = NULL },
};

static const field_t slice_fields[] = {
    { .key = OGS_SST_STRING, .type = FIELD_INT32, .max = UINT8_MAX,
        .required = true },
    { .key = OGS_SD_STRING, .type = FIELD_HEX, .max = 6 },
    { .key = OGS_DEFAULT_INDICATOR_STRING, .type = FIELD_BOOL },
    { .key = OGS_SESSION_STRING, .type = FIELD_OBJECT,
        .child = session_fields, .max_num_of_item = OGS_MAX_NUM_OF_SESS,
        .required = true },
    { .key = NULL },
};

static const field_t security_fields[] = {
    { .key = OGS_K_STRING, .type = FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .required = true },
    { .key = OGS_OPC_STRING, .type = FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .choice = true },
    { .key = OGS_OP_STRING, .type = FIELD_HEX, .max = OGS_KEY_LEN * 2,
        .choice = true },
    { .key = OGS_AMF_STRING, .type = FIELD_HEX, .max = OGS_AMF_LEN * 2,
        .required = true },
    /* Always stored, so that it can be updated in place */
    { .key = OGS_SQN_STRING, .type = FIELD_INT64, .max = OGS_MAX_SQN,
        .default_value = "0" },
    { .key = NULL },
};

static const field_t sip_header_fields[] = {
    { .key = "header", .type = FIELD_STRING, .required = true },
    { .key = "content", .type = FIELD_STRING },
    { .key = NULL },
};

static const field_t sdp_line_fields[] = {
    { .key = "line", .type = FIELD_STRING, .required = true },
    { .key = "content", .type = FIELD_STRING },
    { .key = NULL },
};

/* Service Point Trigger, with the values in 3GPP TS 29.228 Annex E */
static const field_t spt_fields[] = {
    { .key = "condition_negated", .type = FIELD_INT32, .max = 1 },
    { .key = "group", .type = FIELD_INT32, .max = INT32_MAX },
    { .key = "method", .type = FIELD_STRING, .choice = true },
    { .key = "session_case", .type = FIELD_INT32, .max = 4, .choice = true },
    { .key = "sip_header", .type = FIELD_OBJECT, .child = sip_header_fields,
        .choice = true },
    { .key = "sdp_line", .type = FIELD_OBJECT, .child = sdp_line_fields,
        .choice = true },
    { .key = "request_uri", .type = FIELD_STRING, .choice = true },
    { .key = NULL },
};

static const field_t trigger_point_fields[] = {
    { .key = "condition_type_cnf", .type = FIELD_INT32, .max = 1,
        .required = true },
    { .key = "spt", .type = FIELD_OBJECT, .child = spt_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_SPT, .required = true },
    { .key = NULL },
};

static const field_t application_server_fields[] = {
    { .key = "server_name", .type = FIELD_STRING, .required = true },
    { .key = "default_handling", .type = FIELD_INT32, .max = 1 },
    { .key = "include_register_request", .type = FIELD_BOOL },
    { .key = "include_register_response", .type = FIELD_BOOL },
    { .key = NULL },
};

static const field_t ifc_fields[] = {
    { .key = "priority", .type = FIELD_INT32, .max = INT32_MAX,
        .required = true },
    { .key = "trigger_point", .type = FIELD_OBJECT,
        .child = trigger_point_fields, .required = true },
    { .key = "application_server", .type = FIELD_OBJECT,
        .child = application_server_fields, .required = true },
    { .key = NULL },
};

/* The default values are the same as in the WebUI */
static const field_t subscriber_fields[] = {
    { .key = "supi", .stored_key = OGS_IMSI_STRING, .type = FIELD_BCD,
        .max = OGS_MAX_IMSI_BCD_LEN, .required = true },
    { .key = OGS_SECURITY_STRING, .type = FIELD_OBJECT,
        .child = security_fields, .required = true },
    { .key = OGS_MSISDN_STRING, .type = FIELD_BCD,
        .max = OGS_MAX_MSISDN_BCD_LEN,
        .max_num_of_item = OGS_MAX_NUM_OF_MSISDN },
    { .key = OGS_AMBR_STRING, .type = FIELD_OBJECT,
        .child = bitrate_pair_fields, .required = true },
    { .key = OGS_SLICE_STRING, .type = FIELD_OBJECT, .child = slice_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_SLICE, .required = true },
    { .key = "ifc", .type = FIELD_OBJECT, .child = ifc_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_IFC },
    { .key = OGS_ACCESS_RESTRICTION_DATA_STRING, .type = FIELD_INT32,
        .max = INT32_MAX, .default_value = "32" },
    { .key = OGS_SUBSCRIBER_STATUS_STRING, .type = FIELD_INT32,
        .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_OPERATOR_DETERMINED_BARRING_STRING, .type = FIELD_INT32,
        .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_NETWORK_ACCESS_MODE_STRING, .type = FIELD_INT32,
        .max = INT32_MAX, .default_value = "0" },
    { .key = OGS_SUBSCRIBED_RAU_TAU_TIMER_STRING, .type = FIELD_INT32,
        .max = INT32_MAX, .default_value = "12" },
    { .key = NULL },
};

static bool hex_is_valid(const char *value, size_t len)
{
    ogs_assert(value);

    return strlen(value) == len &&
        strspn(value, "0123456789abcdefABCDEF") == len;
}

static bool ip_is_valid(const char *value, int family)
{
    uint8_t addr[OGS_IPV6_LEN];

    ogs_assert(value);

    /* ogs_ipsubnet() would accept a short IPv4 address such as 10.45 */
    return inet_pton(family, value, addr) == 1;
}

/* An address, a slash, and the number of bits */
static bool ip_prefix_is_valid(const char *value, int family)
{
    char addr[OGS_ADDRSTRLEN];
    const char *slash = NULL;
    uint64_t bits;

    ogs_assert(value);

    slash = strchr(value, '/');
    if (!slash || (size_t)(slash - value) >= sizeof(addr))
        return false;

    ogs_cpystrn(addr, value, slash - value + 1);

    return ip_is_valid(addr, family) &&
        ogs_uint64_from_string_decimal(&bits, slash + 1) &&
        bits <= (family == AF_INET ? 32 : 128);
}

static bool bool_from_string(bool *result, const char *value)
{
    ogs_assert(result);
    ogs_assert(value);

    if (!strcmp(value, "true") || !strcmp(value, "yes")) {
        *result = true;
        return true;
    }
    if (!strcmp(value, "false") || !strcmp(value, "no")) {
        *result = false;
        return true;
    }

    return false;
}

/* Check a scalar value and append it with the type of the field. Do not log
 * the value, because it can be a secret key. */
static int append_scalar(bson_t *bson,
        const field_t *field, const char *stored_key, const char *value)
{
    bool valid = false, appended = false;
    uint64_t number = 0;
    bool boolean = false;

    ogs_assert(bson);
    ogs_assert(field);
    ogs_assert(stored_key);
    ogs_assert(value);

    switch (field->type) {
    case FIELD_STRING:
        valid = value[0] != 0;
        break;
    case FIELD_BCD:
        valid = ogs_bcd_string_is_valid(value, field->max);
        break;
    case FIELD_HEX:
        valid = hex_is_valid(value, field->max);
        break;
    case FIELD_IPV4:
        valid = ip_is_valid(value, AF_INET);
        break;
    case FIELD_IPV6:
        valid = ip_is_valid(value, AF_INET6);
        break;
    case FIELD_IPV4_PREFIX:
        valid = ip_prefix_is_valid(value, AF_INET);
        break;
    case FIELD_IPV6_PREFIX:
        valid = ip_prefix_is_valid(value, AF_INET6);
        break;
    case FIELD_INT32:
    case FIELD_INT64:
        valid = ogs_uint64_from_string_decimal(&number, value) &&
            number >= field->min && number <= field->max;
        break;
    case FIELD_BOOL:
        valid = bool_from_string(&boolean, value);
        break;
    default:
        ogs_assert_if_reached();
    }

    if (!valid) {
        ogs_error("Invalid value of `%s`", field->key);
        return OGS_ERROR;
    }

    switch (field->type) {
    case FIELD_INT32:
        appended = BSON_APPEND_INT32(bson, stored_key, (int32_t)number);
        break;
    case FIELD_INT64:
        appended = BSON_APPEND_INT64(bson, stored_key, (int64_t)number);
        break;
    case FIELD_BOOL:
        appended = BSON_APPEND_BOOL(bson, stored_key, boolean);
        break;
    default:
        appended = BSON_APPEND_UTF8(bson, stored_key, value);
        break;
    }

    if (!appended) {
        ogs_error("Cannot store `%s`", field->key);
        return OGS_ERROR;
    }

    return OGS_OK;
}

static int append_object(
        bson_t *bson, const field_t *fields, ogs_yaml_iter_t *iter);

/* Append the value that parent points to, which is not a list */
static int append_value(bson_t *bson,
        const field_t *field, const char *stored_key, ogs_yaml_iter_t *parent)
{
    int rv;
    bson_t child;
    ogs_yaml_iter_t iter;
    const char *value = NULL;

    if (field->type != FIELD_OBJECT) {
        value = ogs_yaml_iter_value(parent);
        if (!value) {
            ogs_error("Cannot read `%s`", field->key);
            return OGS_ERROR;
        }

        rv = append_scalar(bson, field, stored_key, value);
        if (rv != OGS_OK)
            ogs_error("append_scalar() failed for `%s`", field->key);
        return rv;
    }

    ogs_yaml_iter_recurse(parent, &iter);
    if (ogs_yaml_iter_require_type(
                &iter, field->key, YAML_MAPPING_NODE) != OGS_OK) {
        ogs_error("Expected a mapping for `%s`", field->key);
        return OGS_ERROR;
    }

    if (!BSON_APPEND_DOCUMENT_BEGIN(bson, stored_key, &child)) {
        ogs_error("Cannot store `%s`", field->key);
        return OGS_ERROR;
    }

    rv = append_object(&child, field->child, &iter);

    /* Always end the child, or the parent cannot be destroyed */
    if (!bson_append_document_end(bson, &child)) {
        ogs_error("Cannot store the end of `%s`", field->key);
        return OGS_ERROR;
    }

    if (rv != OGS_OK)
        ogs_error("Invalid `%s`", field->key);
    return rv;
}

static int append_items(
        bson_t *array, const field_t *field, ogs_yaml_iter_t *list)
{
    int rv;
    int index = 0;
    char index_string[16];

    while (ogs_yaml_iter_next(list)) {
        if (index >= field->max_num_of_item) {
            ogs_error("Too many entries in `%s`, up to %d",
                    field->key, field->max_num_of_item);
            return OGS_ERROR;
        }

        /* The keys of a BSON array are "0", "1", and so on */
        ogs_snprintf(index_string, sizeof(index_string), "%d", index);

        rv = append_value(array, field, index_string, list);
        if (rv != OGS_OK) {
            ogs_error("Invalid `%s[%d]`", field->key, index);
            return rv;
        }

        index++;
    }

    if (field->required && !index) {
        ogs_error("At least 1 entry is required in `%s`", field->key);
        return OGS_ERROR;
    }

    return OGS_OK;
}

static int append_list(bson_t *bson,
        const field_t *field, const char *stored_key, ogs_yaml_iter_t *parent)
{
    int rv;
    bson_t array;
    ogs_yaml_iter_t list;

    ogs_yaml_iter_recurse(parent, &list);
    if (ogs_yaml_iter_require_type(
                &list, field->key, YAML_SEQUENCE_NODE) != OGS_OK) {
        ogs_error("Expected a list for `%s`", field->key);
        return OGS_ERROR;
    }

    if (!BSON_APPEND_ARRAY_BEGIN(bson, stored_key, &array)) {
        ogs_error("Cannot store `%s`", field->key);
        return OGS_ERROR;
    }

    rv = append_items(&array, field, &list);

    /* Always end the array, or the parent cannot be destroyed */
    if (!bson_append_array_end(bson, &array)) {
        ogs_error("Cannot store the end of `%s`", field->key);
        return OGS_ERROR;
    }

    if (rv != OGS_OK)
        ogs_error("Invalid `%s`", field->key);
    return rv;
}

static const char *stored_key_of(const field_t *field)
{
    return field->stored_key ? field->stored_key : field->key;
}

static int append_object(
        bson_t *bson, const field_t *fields, ogs_yaml_iter_t *iter)
{
    int rv, i;
    uint32_t found = 0; /* Bit i is set if fields[i] is in the file */
    bool choice = false;

    while (ogs_yaml_iter_next(iter)) {
        const field_t *field = NULL;
        const char *key = ogs_yaml_iter_key(iter);

        if (!key) {
            ogs_error("Invalid key");
            return OGS_ERROR;
        }

        for (i = 0; fields[i].key; i++) {
            if (!strcmp(fields[i].key, key))
                break;
        }
        field = &fields[i];

        if (!field->key) {
            ogs_error("Unknown key `%s`", key);
            return OGS_ERROR;
        }
        if (found & (1U << i)) {
            ogs_error("Duplicate key `%s`", key);
            return OGS_ERROR;
        }
        found |= (1U << i);

        if (field->choice && choice) {
            ogs_error("`%s` cannot be used with another choice", key);
            return OGS_ERROR;
        }
        if (field->choice)
            choice = true;

        if (field->max_num_of_item)
            rv = append_list(bson, field, stored_key_of(field), iter);
        else
            rv = append_value(bson, field, stored_key_of(field), iter);
        if (rv != OGS_OK) {
            ogs_error("Cannot parse `%s`", key);
            return rv;
        }
    }

    for (i = 0; fields[i].key; i++) {
        const field_t *field = &fields[i];

        if (found & (1U << i))
            continue;

        if (field->required) {
            ogs_error("No `%s`", field->key);
            return OGS_ERROR;
        }
        if (field->choice && !choice) {
            ogs_error("No `%s` or another choice", field->key);
            return OGS_ERROR;
        }
        if (field->default_value) {
            rv = append_scalar(bson,
                    field, stored_key_of(field), field->default_value);
            if (rv != OGS_OK) {
                ogs_error("Cannot set the default of `%s`", field->key);
                return rv;
            }
        }
    }

    return OGS_OK;
}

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

    rv = append_object(subscriber->document, subscriber_fields, iter);
    if (rv != OGS_OK) {
        ogs_error("append_object() failed");
        subscriber_free(subscriber);
        return rv;
    }

    /* append_object() requires supi, so this is always found */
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

int ogs_dbi_subscriber_file_init(void)
{
    int rv;
    int index = 0;
    ogs_yaml_iter_t root_iter, list, iter;

    if (!ogs_app()->subscriber_document)
        return OGS_OK;

    /* ogs_app_initialize() has checked that the file has only the key
     * `subscriber`, and that its value is a list of mappings. */
    ogs_yaml_iter_init(&root_iter, ogs_app()->subscriber_document);
    ogs_assert(ogs_yaml_iter_next(&root_iter));

    ogs_yaml_iter_recurse(&root_iter, &list);
    while (ogs_yaml_iter_next(&list)) {
        ogs_yaml_iter_recurse(&list, &iter);

        rv = subscriber_add(&iter);
        if (rv != OGS_OK) {
            ogs_error("Cannot add subscriber[%d] in '%s'",
                    index, ogs_app()->subscriber_file);
            ogs_dbi_subscriber_file_final();
            return rv;
        }
        index++;
    }

    ogs_info("Subscribers in '%s': %d", ogs_app()->subscriber_file, index);

    return OGS_OK;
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
