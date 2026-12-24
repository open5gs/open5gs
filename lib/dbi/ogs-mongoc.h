/*
 * Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>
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

#if !defined(OGS_DBI_INSIDE) && !defined(OGS_DBI_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_MONGOC_H
#define OGS_MONGOC_H

#if defined(OGS_HAVE_MONGOC_MONGOC_H)
#include <mongoc/mongoc.h>
#elif defined(OGS_HAVE_MONGOC_H)
#include <mongoc.h>
#else
#error "No supported mongoc header found"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct ogs_mongoc_s {
    bool initialized;
    const char *name;
    void *uri;
    void *client;
    void *database;

    char *masked_db_uri;

    struct {
        void *subscriber;
        void *eir;
    } collection;
} ogs_mongoc_t;

int ogs_mongoc_init(const char *db_uri);
void ogs_mongoc_final(void);
ogs_mongoc_t *ogs_mongoc(void);

/*
 * Connect to MongoDB. Do nothing if db_uri is NULL. Then, the collections stay
 * NULL, and MongoDB must not be used. An empty db_uri is an error.
 * ogs_dbi_mongodb_final() is safe without ogs_dbi_mongodb_init().
 */
int ogs_dbi_mongodb_init(const char *db_uri);
void ogs_dbi_mongodb_final(void);

#ifdef __cplusplus
}
#endif

#endif /* OGS_MONGOC_H */
