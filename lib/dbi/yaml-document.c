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

static const ogs_dbi_field_t bitrate_fields[] = {
    /* The WebUI stores only the unit of an MBR or GBR that is left empty */
    { .key = OGS_VALUE_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = INT32_MAX, .required = true, .optional_in_mongodb = true },
    { .key = OGS_UNIT_STRING, .type = OGS_DBI_FIELD_INT32, .max = 4,
        .required = true },
    { .key = NULL },
};

/* AMBR, MBR and GBR */
const ogs_dbi_field_t ogs_dbi_ambr_fields[] = {
    { .key = OGS_DOWNLINK_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = bitrate_fields, .required = true,
        .optional_in_mongodb = true },
    { .key = OGS_UPLINK_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = bitrate_fields, .required = true,
        .optional_in_mongodb = true },
    { .key = NULL },
};

/* The same as in the WebUI */
static const uint8_t allowed_qos_index[] = {
    1, 2, 3, 4, 65, 66, 67, 75, 71, 72, 73, 74, 76, 5, 6, 7, 8, 9, 69, 70,
    79, 80, 82, 83, 84, 85, 86, 0
};

/* A subscriber in MongoDB may have no pre-emption values, or 0. EPC then uses
 * default values. The UDR and PCF reject such a session. */
static const ogs_dbi_field_t arp_fields[] = {
    { .key = OGS_PRIORITY_LEVEL_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = 15, .required = true },
    { .key = OGS_PRE_EMPTION_CAPABILITY_STRING, .type = OGS_DBI_FIELD_INT32,
        .min = OGS_5GC_PRE_EMPTION_DISABLED,
        .max = OGS_5GC_PRE_EMPTION_ENABLED, .required = true,
        .optional_in_mongodb = true },
    { .key = OGS_PRE_EMPTION_VULNERABILITY_STRING, .type = OGS_DBI_FIELD_INT32,
        .min = OGS_5GC_PRE_EMPTION_DISABLED,
        .max = OGS_5GC_PRE_EMPTION_ENABLED, .required = true,
        .optional_in_mongodb = true },
    { .key = NULL },
};

const ogs_dbi_field_t ogs_dbi_session_qos_fields[] = {
    { .key = OGS_INDEX_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = UINT8_MAX, .allowed = allowed_qos_index, .required = true },
    { .key = OGS_ARP_STRING, .type = OGS_DBI_FIELD_OBJECT, .child = arp_fields,
        .required = true },
    { .key = NULL },
};

static const ogs_dbi_field_t pcc_rule_qos_fields[] = {
    { .key = OGS_INDEX_STRING, .type = OGS_DBI_FIELD_INT32, .min = 1,
        .max = UINT8_MAX, .allowed = allowed_qos_index, .required = true },
    { .key = OGS_ARP_STRING, .type = OGS_DBI_FIELD_OBJECT, .child = arp_fields,
        .required = true },
    { .key = OGS_MBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields },
    { .key = OGS_GBR_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = ogs_dbi_ambr_fields },
    { .key = NULL },
};

static const ogs_dbi_field_t flow_fields[] = {
    { .key = OGS_DIRECTION_STRING, .type = OGS_DBI_FIELD_INT32,
        .min = OGS_FLOW_DOWNLINK_ONLY, .max = OGS_FLOW_BIDIRECTIONAL,
        .required = true },
    { .key = OGS_DESCRIPTION_STRING, .type = OGS_DBI_FIELD_STRING,
        .required = true },
    { .key = NULL },
};

const ogs_dbi_field_t ogs_dbi_pcc_rule_fields[] = {
    { .key = OGS_QOS_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = pcc_rule_qos_fields, .required = true },
    { .key = OGS_FLOW_STRING, .type = OGS_DBI_FIELD_OBJECT,
        .child = flow_fields,
        .max_num_of_item = OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE },
    { .key = NULL },
};

static bool number_is_allowed(const ogs_dbi_field_t *field, const char *value)
{
    int i;
    uint64_t number = 0;

    ogs_assert(field);
    ogs_assert(value);

    if (!field->allowed)
        return true;
    if (!ogs_uint64_from_string_decimal(&number, value))
        return false;

    for (i = 0; field->allowed[i]; i++) {
        if (field->allowed[i] == number)
            return true;
    }

    return false;
}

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

    if (!strcasecmp(value, "true") || !strcasecmp(value, "yes") ||
        !strcmp(value, "1")) {
        *result = true;
        return true;
    }
    if (!strcasecmp(value, "false") || !strcasecmp(value, "no") ||
        !strcmp(value, "0")) {
        *result = false;
        return true;
    }

    return false;
}

/* Do not log the value, because it can be a secret key */
int ogs_dbi_append_scalar(bson_t *bson,
        const ogs_dbi_field_t *field, const char *stored_key,
        const char *value)
{
    bool valid = false, appended = false;
    uint64_t number = 0;
    bool boolean = false;

    ogs_assert(bson);
    ogs_assert(field);
    ogs_assert(stored_key);
    ogs_assert(value);

    switch (field->type) {
    case OGS_DBI_FIELD_STRING:
        valid = value[0] != 0 &&
            (!field->max || strlen(value) <= field->max);
        break;
    case OGS_DBI_FIELD_BCD:
        valid = ogs_bcd_string_is_valid(value, field->max) &&
            strlen(value) >= field->min;
        break;
    case OGS_DBI_FIELD_HEX:
        valid = hex_is_valid(value, field->max);
        break;
    case OGS_DBI_FIELD_IPV4:
        valid = ip_is_valid(value, AF_INET);
        break;
    case OGS_DBI_FIELD_IPV6:
        valid = ip_is_valid(value, AF_INET6);
        break;
    case OGS_DBI_FIELD_IPV4_PREFIX:
        valid = ip_prefix_is_valid(value, AF_INET);
        break;
    case OGS_DBI_FIELD_IPV6_PREFIX:
        valid = ip_prefix_is_valid(value, AF_INET6);
        break;
    case OGS_DBI_FIELD_INT32:
    case OGS_DBI_FIELD_INT64:
        valid = ogs_uint64_from_string_decimal(&number, value) &&
            number >= field->min && number <= field->max;
        break;
    case OGS_DBI_FIELD_BOOL:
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
    case OGS_DBI_FIELD_INT32:
        appended = BSON_APPEND_INT32(bson, stored_key, (int32_t)number);
        break;
    case OGS_DBI_FIELD_INT64:
        appended = BSON_APPEND_INT64(bson, stored_key, (int64_t)number);
        break;
    case OGS_DBI_FIELD_BOOL:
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

/* Append the value that parent points to, which is not a list */
static int append_value(bson_t *bson,
        const ogs_dbi_field_t *field, const char *stored_key,
        ogs_yaml_iter_t *parent)
{
    int rv;
    bson_t child;
    ogs_yaml_iter_t iter;
    const char *value = NULL;

    if (field->type == OGS_DBI_FIELD_CUSTOM)
        return OGS_OK;

    if (field->type != OGS_DBI_FIELD_OBJECT) {
        value = ogs_yaml_iter_value(parent);
        if (!value) {
            ogs_error("Cannot read `%s`", field->key);
            return OGS_ERROR;
        }

        if (!number_is_allowed(field, value)) {
            ogs_error("Unsupported value of `%s`", field->key);
            return OGS_ERROR;
        }

        rv = ogs_dbi_append_scalar(bson, field, stored_key, value);
        if (rv != OGS_OK)
            ogs_error("ogs_dbi_append_scalar() failed for `%s`", field->key);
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

    rv = ogs_dbi_append_yaml_mapping(&child, field->child, &iter);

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
        bson_t *array, const ogs_dbi_field_t *field, ogs_yaml_iter_t *list)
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
        const ogs_dbi_field_t *field, const char *stored_key,
        ogs_yaml_iter_t *parent)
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

const char *ogs_dbi_stored_key(const ogs_dbi_field_t *field)
{
    ogs_assert(field);

    return field->stored_key ? field->stored_key : field->key;
}

int ogs_dbi_append_yaml_mapping(
        bson_t *bson, const ogs_dbi_field_t *fields, ogs_yaml_iter_t *iter)
{
    int rv, i;
    uint32_t found = 0; /* Bit i is set if fields[i] is in the file */
    bool choice = false;

    while (ogs_yaml_iter_next(iter)) {
        const ogs_dbi_field_t *field = NULL;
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

        if (!field->key || field->mongodb_only) {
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
            rv = append_list(bson, field, ogs_dbi_stored_key(field), iter);
        else
            rv = append_value(bson, field, ogs_dbi_stored_key(field), iter);
        if (rv != OGS_OK) {
            ogs_error("Cannot parse `%s`", key);
            return rv;
        }
    }

    for (i = 0; fields[i].key; i++) {
        const ogs_dbi_field_t *field = &fields[i];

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
            rv = ogs_dbi_append_scalar(bson,
                    field, ogs_dbi_stored_key(field), field->default_value);
            if (rv != OGS_OK) {
                ogs_error("Cannot set the default of `%s`", field->key);
                return rv;
            }
        }
    }

    return OGS_OK;
}

/* Check that the value of a top-level key is a list of mappings.
 * The list may be empty. */
static int check_mapping_list(ogs_yaml_iter_t *root_iter, const char *key)
{
    ogs_yaml_iter_t list_iter;
    int index = 0;

    ogs_assert(root_iter);
    ogs_assert(key);

    ogs_yaml_iter_recurse(root_iter, &list_iter);
    if (ogs_yaml_iter_require_type(
                &list_iter, key, YAML_SEQUENCE_NODE) != OGS_OK) {
        ogs_error("Expected a list for %s", key);
        return OGS_ERROR;
    }

    while (ogs_yaml_iter_next(&list_iter)) {
        ogs_yaml_iter_t entry_iter;

        ogs_yaml_iter_recurse(&list_iter, &entry_iter);
        if (ogs_yaml_iter_require_type(
                    &entry_iter, key, YAML_MAPPING_NODE) != OGS_OK) {
            ogs_error("Expected a mapping for %s[%d]", key, index);
            return OGS_ERROR;
        }
        index++;
    }

    return OGS_OK;
}

static int check_top_level_keys(yaml_document_t *document, const char *path,
        const char *required_key, const char *optional_key)
{
    int rv;
    ogs_yaml_iter_t root_iter;
    bool required_found = false;
    bool optional_found = false;

    ogs_assert(document);
    ogs_assert(path);
    ogs_assert(required_key);

    ogs_yaml_iter_init_file(&root_iter, document, path);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *key = ogs_yaml_iter_key(&root_iter);
        bool *found = NULL;

        if (!key) {
            ogs_error("Invalid top-level key in '%s'", path);
            return OGS_ERROR;
        }

        if (!strcmp(key, required_key)) {
            found = &required_found;
        } else if (optional_key && !strcmp(key, optional_key)) {
            found = &optional_found;
        } else {
            ogs_error("Unknown key `%s` in '%s'", key, path);
            return OGS_ERROR;
        }

        if (*found) {
            ogs_error("Duplicate key `%s` in '%s'", key, path);
            return OGS_ERROR;
        }
        *found = true;

        rv = check_mapping_list(&root_iter, key);
        if (rv != OGS_OK) {
            ogs_error("Invalid `%s` in '%s'", key, path);
            return rv;
        }
    }

    if (!required_found) {
        ogs_error("No `%s` in '%s'", required_key, path);
        return OGS_ERROR;
    }

    return OGS_OK;
}

int ogs_dbi_load_yaml_file(const char *path,
        const char *required_key, const char *optional_key,
        yaml_document_t **document)
{
    int rv;
    yaml_document_t *new_document = NULL;

    ogs_assert(path);
    ogs_assert(required_key);
    ogs_assert(document);

    rv = ogs_yaml_load_file(path, &new_document);
    if (rv != OGS_OK) {
        ogs_error("ogs_yaml_load_file() failed for '%s'", path);
        return rv;
    }

    rv = check_top_level_keys(new_document, path, required_key, optional_key);
    if (rv != OGS_OK) {
        ogs_error("check_top_level_keys() failed for '%s'", path);
        ogs_yaml_free_file(new_document);
        return rv;
    }

    *document = new_document;
    return OGS_OK;
}
