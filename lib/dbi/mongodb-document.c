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

#include "mongodb-document-private.h"

/* Enough for a key of 32 digits with spaces, and for any number */
#define MAX_VALUE_LEN 64

/* The caller handles such a value as if the key was not there */
static bool value_is_unset(
        const ogs_dbi_field_t *field, const bson_iter_t *iter)
{
    if (BSON_ITER_HOLDS_NULL(iter))
        return true;
    if (BSON_ITER_HOLDS_UTF8(iter))
        return bson_iter_utf8(iter, NULL)[0] == 0;

    if (!field->optional_in_mongodb)
        return false;

    /* bson_iter_as_bool() is false if the number is 0 */
    return BSON_ITER_HOLDS_NUMBER(iter) && !bson_iter_as_bool(iter);
}

/* The WebUI accepts a key such as "465B5CE8 B199B49F AA5F0A2E E238A6BC".
 * Return NULL if the value does not fit in buf. */
static const char *remove_spaces(const char *value, char *buf, size_t size)
{
    size_t len = 0;

    for (; *value; value++) {
        if (isspace((unsigned char)*value))
            continue;
        if (len + 1 >= size) {
            ogs_error("Hexadecimal string is too long");
            return NULL;
        }
        buf[len++] = *value;
    }
    buf[len] = 0;

    return buf;
}

/* Return the value as it would be in a YAML file, or NULL if it cannot be. The
 * string is in buf or in the document. */
static const char *value_to_string(const ogs_dbi_field_t *field,
        const bson_iter_t *iter, char *buf, size_t size)
{
    switch (bson_iter_type(iter)) {
    case BSON_TYPE_UTF8:
        if (field->type == OGS_DBI_FIELD_HEX)
            return remove_spaces(bson_iter_utf8(iter, NULL), buf, size);
        return bson_iter_utf8(iter, NULL);
    case BSON_TYPE_BOOL:
        return bson_iter_bool(iter) ? "true" : "false";
    case BSON_TYPE_INT32:
    case BSON_TYPE_INT64:
        ogs_snprintf(buf, size, "%lld", (long long)bson_iter_as_int64(iter));
        return buf;
    case BSON_TYPE_DOUBLE:
        /* 32.0 becomes "32". 1.5 becomes "1.5", which
         * ogs_dbi_append_scalar() rejects if the field is a number. */
        ogs_snprintf(buf, size, "%.17g", bson_iter_double(iter));
        return buf;
    default:
        ogs_error("Unsupported BSON type [0x%02x]", bson_iter_type(iter));
        return NULL;
    }
}

/* Append the value that iter points to, which is not a list */
static int append_value(bson_t *bson,
        const ogs_dbi_field_t *field, const char *stored_key,
        const bson_iter_t *iter)
{
    int rv;
    bson_t child;
    bson_iter_t child_iter;
    char buf[MAX_VALUE_LEN];
    const char *value = NULL;

    if (field->type != OGS_DBI_FIELD_OBJECT) {
        value = value_to_string(field, iter, buf, sizeof(buf));
        if (!value) {
            ogs_error("value_to_string() failed for `%s`", field->key);
            return OGS_ERROR;
        }

        rv = ogs_dbi_append_scalar(bson, field, stored_key, value);
        if (rv != OGS_OK)
            ogs_error("ogs_dbi_append_scalar() failed for `%s`", field->key);
        return rv;
    }

    if (!BSON_ITER_HOLDS_DOCUMENT(iter) ||
        !bson_iter_recurse(iter, &child_iter)) {
        ogs_error("Expected a document for `%s`", field->key);
        return OGS_ERROR;
    }

    if (!BSON_APPEND_DOCUMENT_BEGIN(bson, stored_key, &child)) {
        ogs_error("Cannot store `%s`", field->key);
        return OGS_ERROR;
    }

    rv = ogs_dbi_append_mongodb_document(&child, field->child, &child_iter);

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
        bson_t *array, const ogs_dbi_field_t *field, bson_iter_t *list)
{
    int rv;
    int index = 0;
    char index_string[16];

    while (bson_iter_next(list)) {
        if (value_is_unset(field, list))
            continue;

        if (index >= field->max_num_of_item) {
            ogs_error("Too many entries in `%s`, up to %d",
                    field->key, field->max_num_of_item);
            return OGS_ERROR;
        }

        /* The keys of a BSON array are "0", "1", and so on */
        ogs_snprintf(index_string, sizeof(index_string), "%d", index);

        rv = append_value(array, field, index_string, list);
        if (rv != OGS_OK) {
            /* The key is the position in MongoDB. It is not the same as index
             * if an entry without a value was skipped. */
            ogs_error("Invalid `%s[%s]`", field->key, bson_iter_key(list));
            return rv;
        }

        index++;
    }

    if (field->required && !field->optional_in_mongodb && !index) {
        ogs_error("At least 1 entry is required in `%s`", field->key);
        return OGS_ERROR;
    }

    return OGS_OK;
}

static int append_list(bson_t *bson,
        const ogs_dbi_field_t *field, const char *stored_key,
        const bson_iter_t *iter)
{
    int rv;
    bson_t array;
    bson_iter_t list;

    if (!BSON_ITER_HOLDS_ARRAY(iter) || !bson_iter_recurse(iter, &list)) {
        ogs_error("Expected an array for `%s`", field->key);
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

static int append_field(
        bson_t *bson, const ogs_dbi_field_t *field, const bson_iter_t *iter)
{
    int rv;
    const char *stored_key = ogs_dbi_stored_key(field);

    if (field->runtime_metadata) {
        bool valid = field->type == OGS_DBI_FIELD_BOOL ?
            BSON_ITER_HOLDS_BOOL(iter) : BSON_ITER_HOLDS_UTF8(iter);

        if (valid)
            return append_value(bson, field, stored_key, iter);

        /* The WebUI stores a list. An empty one is the same as no value. A
         * list of scalars of the right type was ignored by the previous
         * readers, so it is ignored here without an error. It is not
         * promoted to a scalar, and each element is checked. */
        if (BSON_ITER_HOLDS_ARRAY(iter)) {
            bson_iter_t list;
            bool legacy = true;

            if (bson_iter_recurse(iter, &list)) {
                while (bson_iter_next(&list)) {
                    if (field->type == OGS_DBI_FIELD_BOOL ?
                            !BSON_ITER_HOLDS_BOOL(&list) :
                            !BSON_ITER_HOLDS_UTF8(&list)) {
                        legacy = false;
                        break;
                    }
                }
                if (legacy)
                    return OGS_OK;
            }
        }

        /* Optional, so ignore it. Do not log the value. */
        ogs_error("Ignore `%s` of unexpected type [0x%02x]",
                field->key, bson_iter_type(iter));
        return OGS_OK;
    }

    if (field->max_num_of_item)
        rv = append_list(bson, field, stored_key, iter);
    else
        rv = append_value(bson, field, stored_key, iter);
    if (rv != OGS_OK)
        ogs_error("Cannot read `%s`", stored_key);

    return rv;
}

int ogs_dbi_append_mongodb_document(
        bson_t *bson, const ogs_dbi_field_t *fields, bson_iter_t *iter)
{
    int rv, i;
    uint32_t found = 0; /* Bit i is set if fields[i] is in the document */
    int choices = 0;
    bool compat_only = true;

    ogs_assert(bson);
    ogs_assert(fields);
    ogs_assert(iter);

    while (bson_iter_next(iter)) {
        const ogs_dbi_field_t *field = NULL;
        const char *key = bson_iter_key(iter);

        for (i = 0; fields[i].key; i++) {
            if (!strcmp(ogs_dbi_stored_key(&fields[i]), key))
                break;
        }
        field = &fields[i];

        /* An unknown key is not an error, as MongoDB adds _id */
        if (!field->key || value_is_unset(field, iter))
            continue;

        if (found & (1U << i)) {
            ogs_error("Duplicate key `%s`", key);
            return OGS_ERROR;
        }
        found |= (1U << i);

        if (field->choice) {
            choices++;
            if (!field->choice_compat)
                compat_only = false;

            /* Only op and opc can be used together */
            if (choices > 1 && !compat_only) {
                ogs_error("`%s` cannot be used with another choice", key);
                return OGS_ERROR;
            }
        }

        rv = append_field(bson, field, iter);
        if (rv != OGS_OK) {
            ogs_error("append_field() failed for `%s`", key);
            return rv;
        }
    }

    for (i = 0; fields[i].key; i++) {
        const ogs_dbi_field_t *field = &fields[i];

        if (found & (1U << i))
            continue;

        if (field->required && !field->optional_in_mongodb) {
            ogs_error("No `%s`", ogs_dbi_stored_key(field));
            return OGS_ERROR;
        }
        if (field->choice && !choices) {
            ogs_error("No `%s` or another choice", field->key);
            return OGS_ERROR;
        }
    }

    return OGS_OK;
}
