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

#define EQUIPMENT_STRING "equipment"
#define MIN_IMSI_BCD_LEN 6

typedef struct equipment_s {
    ogs_lnode_t lnode;

    ogs_dbi_eir_record_t record;    /* The SUPI has the prefix "imsi-" */
} equipment_t;

static OGS_LIST(equipment_list);

/* As in subscriber_file, the SUPI has no prefix. The PEI needs one, because it
 * is either an IMEI or an IMEISV. */
static const ogs_dbi_field_t equipment_fields[] = {
    { .key = OGS_EIR_PEI_STRING, .type = OGS_DBI_FIELD_STRING,
        .required = true },
    { .key = OGS_EIR_SUPI_STRING, .type = OGS_DBI_FIELD_BCD,
        .min = MIN_IMSI_BCD_LEN, .max = OGS_MAX_IMSI_BCD_LEN },
    { .key = OGS_EIR_STATUS_STRING, .type = OGS_DBI_FIELD_STRING,
        .required = true },
    { .key = NULL },
};

/* If supi is NULL, find the record without a SUPI */
static equipment_t *equipment_find(const char *supi, const char *pei)
{
    equipment_t *equipment = NULL;

    ogs_assert(pei);

    ogs_list_for_each(&equipment_list, equipment) {
        const ogs_dbi_eir_record_t *record = &equipment->record;

        if (strcmp(record->pei, pei))
            continue;

        if (!supi && !record->supi)
            break;
        if (supi && record->supi && !strcmp(record->supi, supi))
            break;
    }

    return equipment;
}

static void equipment_free(equipment_t *equipment)
{
    ogs_assert(equipment);

    ogs_dbi_eir_record_free(&equipment->record);
    ogs_free(equipment);
}

/* Return NULL if the key is not in the document */
static const char *document_string(const bson_t *document, const char *key)
{
    bson_iter_t iter;

    ogs_assert(document);
    ogs_assert(key);

    if (!bson_iter_init_find(&iter, document, key))
        return NULL;

    return bson_iter_utf8(&iter, NULL);
}

/* Copy and check the values of the document */
static int record_from_document(
        ogs_dbi_eir_record_t *record, const bson_t *document)
{
    const char *pei = NULL, *imsi = NULL, *status = NULL;

    ogs_assert(record);
    ogs_assert(document);

    pei = document_string(document, OGS_EIR_PEI_STRING);
    imsi = document_string(document, OGS_EIR_SUPI_STRING);
    status = document_string(document, OGS_EIR_STATUS_STRING);

    /* ogs_dbi_append_yaml_mapping() requires both */
    ogs_assert(pei);
    ogs_assert(status);

    if (!ogs_pei_is_valid(pei)) {
        ogs_error("Invalid pei [%s]", pei);
        return OGS_ERROR;
    }

    record->status = ogs_dbi_eir_status_from_string(status);
    if (record->status == OGS_DBI_EIR_STATUS_UNKNOWN) {
        ogs_error("Invalid status [%s] of [%s]", status, pei);
        return OGS_ERROR;
    }

    record->pei = ogs_strdup(pei);
    if (!record->pei) {
        ogs_error("ogs_strdup() failed");
        return OGS_ERROR;
    }

    if (imsi) {
        record->supi = ogs_msprintf("%s-%s", OGS_ID_SUPI_TYPE_IMSI, imsi);
        if (!record->supi) {
            ogs_error("ogs_msprintf() failed");
            return OGS_ERROR;
        }
    }

    return OGS_OK;
}

static int equipment_add(ogs_yaml_iter_t *iter)
{
    int rv;
    bson_t *document = NULL;
    equipment_t *equipment = NULL;

    ogs_assert(iter);

    equipment = ogs_calloc(1, sizeof(*equipment));
    if (!equipment) {
        ogs_error("ogs_calloc() failed");
        return OGS_ERROR;
    }
    document = bson_new();

    rv = ogs_dbi_append_yaml_mapping(document, equipment_fields, iter);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_append_yaml_mapping() failed");
        goto out;
    }

    rv = record_from_document(&equipment->record, document);
    if (rv != OGS_OK) {
        ogs_error("record_from_document() failed");
        goto out;
    }

    if (equipment_find(equipment->record.supi, equipment->record.pei)) {
        ogs_error("Duplicate equipment [%s] with supi [%s]",
                equipment->record.pei,
                equipment->record.supi ? equipment->record.supi : "none");
        rv = OGS_ERROR;
    }

out:
    bson_destroy(document);

    /* ogs_dbi_equipment_file_final() frees the equipment in the list */
    if (rv == OGS_OK)
        ogs_list_add(&equipment_list, equipment);
    else
        equipment_free(equipment);

    return rv;
}

int ogs_dbi_equipment_file_init(const char *path)
{
    int rv;
    int index = 0;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter, list, iter;

    if (!path)
        return OGS_OK;

    rv = ogs_dbi_load_yaml_file(path, EQUIPMENT_STRING, NULL, &document);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_load_yaml_file() failed");
        return rv;
    }

    /* The file has only the key `equipment`, with a list of mappings */
    ogs_yaml_iter_init_file(&root_iter, document, path);
    ogs_assert(ogs_yaml_iter_next(&root_iter));

    ogs_yaml_iter_recurse(&root_iter, &list);
    while (ogs_yaml_iter_next(&list)) {
        ogs_yaml_iter_recurse(&list, &iter);

        rv = equipment_add(&iter);
        if (rv != OGS_OK) {
            ogs_error("Cannot add equipment[%d] in '%s'", index, path);
            ogs_dbi_equipment_file_final();
            goto out;
        }
        index++;
    }

    ogs_info("Equipment in '%s': %d", path, index);

out:
    /* The records have copies of all values */
    ogs_yaml_free_file(document);

    return rv;
}

void ogs_dbi_equipment_file_final(void)
{
    equipment_t *equipment = NULL, *next = NULL;

    ogs_list_for_each_safe(&equipment_list, next, equipment) {
        ogs_list_remove(&equipment_list, equipment);
        equipment_free(equipment);
    }
}

const ogs_dbi_eir_record_t *ogs_dbi_file_equipment_find(
        const char *supi, const char *pei)
{
    equipment_t *equipment = NULL;

    ogs_assert(pei);

    if (supi)
        equipment = equipment_find(supi, pei);
    if (!equipment)
        equipment = equipment_find(NULL, pei);

    return equipment ? &equipment->record : NULL;
}
