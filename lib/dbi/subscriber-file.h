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

#if !defined(OGS_DBI_INSIDE) && !defined(OGS_DBI_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_DBI_SUBSCRIBER_FILE_H
#define OGS_DBI_SUBSCRIBER_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A subscriber in subscriber_file. The document has the same layout as in the
 * MongoDB collection, so that both are read by the same code. Values that
 * change at runtime are updated in the document, not in the file.
 */
typedef struct ogs_dbi_file_subscriber_s {
    ogs_lnode_t lnode;

    char *imsi;
    bson_t *document;
} ogs_dbi_file_subscriber_t;

/*
 * Read all subscribers in the file. Do nothing if path is NULL. On failure,
 * there are no subscribers. ogs_dbi_subscriber_file_final() is safe without
 * ogs_dbi_subscriber_file_init().
 */
int ogs_dbi_subscriber_file_init(const char *path);
void ogs_dbi_subscriber_file_final(void);

/* These functions return NULL if the subscriber is not in the file */
ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find(const char *supi);
ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find_by_imsi_or_msisdn(
        const char *imsi_or_msisdn_bcd);
/* Find the subscriber with the IMSI in a document from MongoDB */
ogs_dbi_file_subscriber_t *ogs_dbi_file_subscriber_find_by_document(
        const bson_t *document);

int ogs_dbi_file_subscriber_update_sqn(
        ogs_dbi_file_subscriber_t *subscriber, uint64_t sqn);
int ogs_dbi_file_subscriber_increment_sqn(
        ogs_dbi_file_subscriber_t *subscriber);
int ogs_dbi_file_subscriber_update_mme(
        ogs_dbi_file_subscriber_t *subscriber,
        const char *mme_host, const char *mme_realm, bool purge_flag);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_SUBSCRIBER_FILE_H */
