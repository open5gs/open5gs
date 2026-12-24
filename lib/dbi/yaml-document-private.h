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

/*
 * Convert YAML to a document with the same layout as in MongoDB, so that both
 * are read by the same code. Only for files in lib/dbi.
 */

#ifndef OGS_DBI_YAML_DOCUMENT_PRIVATE_H
#define OGS_DBI_YAML_DOCUMENT_PRIVATE_H

#include "ogs-dbi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OGS_DBI_FIELD_STRING,
    OGS_DBI_FIELD_BCD,          /* String of min to max decimal digits */
    OGS_DBI_FIELD_HEX,          /* String of exactly max hexadecimal digits */
    OGS_DBI_FIELD_IPV4,
    OGS_DBI_FIELD_IPV6,
    OGS_DBI_FIELD_IPV4_PREFIX,  /* Such as 10.45.33.0/24 */
    OGS_DBI_FIELD_IPV6_PREFIX,
    OGS_DBI_FIELD_INT32,        /* min to max */
    OGS_DBI_FIELD_INT64,        /* min to max */
    OGS_DBI_FIELD_BOOL,
    OGS_DBI_FIELD_OBJECT,       /* Mapping with the fields in child */
    OGS_DBI_FIELD_CUSTOM,       /* Read by the caller, and not stored */
} ogs_dbi_field_type_e;

/*
 * A key in a YAML file. YAML has no types, but the code that reads the
 * documents expects the types used in MongoDB. A table of these, ended by a
 * NULL key, gives the type of each key in a mapping, and lets us reject what
 * that code would silently ignore.
 */
typedef struct ogs_dbi_field_s {
    const char *key;
    const char *stored_key;         /* Key in the document, if not the same */
    ogs_dbi_field_type_e type;
    uint64_t min;
    uint64_t max;
    const uint8_t *allowed;         /* If not all of min to max. Ends with 0 */
    int max_num_of_item;            /* 0 if the value is not a list */
    bool required;                  /* If a list, at least 1 entry */
    bool choice;                    /* Exactly one of the keys with this */
    const char *default_value;      /* If the key is not in the file */
    const struct ogs_dbi_field_s *child;
} ogs_dbi_field_t;

/* Tables for the keys that are the same wherever a session is configured */
extern const ogs_dbi_field_t ogs_dbi_ambr_fields[];
extern const ogs_dbi_field_t ogs_dbi_session_qos_fields[];
extern const ogs_dbi_field_t ogs_dbi_pcc_rule_fields[];

/*
 * Check the mapping that iter points to, and append its keys to the document.
 * It is an error if a key is unknown, repeated, missing or invalid. On
 * failure, the document is incomplete, but bson_destroy() can free it.
 */
int ogs_dbi_append_yaml_mapping(
        bson_t *bson, const ogs_dbi_field_t *fields, ogs_yaml_iter_t *iter);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_YAML_DOCUMENT_PRIVATE_H */
