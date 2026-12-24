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

#ifndef OGS_DBI_EQUIPMENT_FILE_H
#define OGS_DBI_EQUIPMENT_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Read all equipment in the file, for the EIR. Do nothing if path is NULL. On
 * failure, there is no equipment. ogs_dbi_equipment_file_final() is safe
 * without ogs_dbi_equipment_file_init().
 */
int ogs_dbi_equipment_file_init(const char *path);
void ogs_dbi_equipment_file_final(void);

/*
 * Return the record for this PEI and SUPI. If there is none, or if supi is
 * NULL, return the record for this PEI without a SUPI. Return NULL if neither
 * is in the file. The caller must not free the record.
 */
const ogs_dbi_eir_record_t *ogs_dbi_file_equipment_find(
        const char *supi, const char *pei);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_EQUIPMENT_FILE_H */
