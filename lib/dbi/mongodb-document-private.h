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
 * Check a document from MongoDB. The WebUI, open5gs-dbctl and the scripts of
 * operators write to MongoDB, so a value can be missing, out of range, or of
 * another type. Only for files in lib/dbi.
 */

#ifndef OGS_DBI_MONGODB_DOCUMENT_PRIVATE_H
#define OGS_DBI_MONGODB_DOCUMENT_PRIVATE_H

#include "yaml-document-private.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Check the document that iter points to with the same tables as a YAML file,
 * and append its keys to bson. The differences from a file are:
 *
 *   - An unknown key such as _id is left out. It is not an error.
 *   - A null or an empty string is the same as no value.
 *   - A value with optional_in_mongodb can be missing.
 *   - A number can be stored as a double. Old versions of open5gs-dbctl did.
 *   - A hexadecimal string can have spaces, as in the WebUI.
 *   - default_value is not used.
 *   - Only op and opc can be used together, because such subscribers worked
 *     before. The code that reads them uses opc. Any other choice, such as in
 *     a service point trigger, must be exactly one, as in a file.
 *   - mme_host, mme_realm and purge_flag are accepted only as a string or a
 *     boolean. A list from the WebUI is ignored without an error if it is
 *     empty or has only elements of that type, as the previous readers did.
 *     It is not promoted to a scalar. Another type, or a list with another
 *     element type, is logged and left out, and the subscriber is still
 *     valid.
 *   - A 5QI/QCI can be any number, such as an operator-specific one.
 *
 * On failure, bson is incomplete, but bson_destroy() can free it.
 */
int ogs_dbi_append_mongodb_document(
        bson_t *bson, const ogs_dbi_field_t *fields, bson_iter_t *iter);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_MONGODB_DOCUMENT_PRIVATE_H */
