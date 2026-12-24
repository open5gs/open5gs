/*
 * Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>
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

#ifndef OGS_DBI_SESSION_H
#define OGS_DBI_SESSION_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Find the session of a DNN, for the PCF and PCRF. Look in this order, and use
 * only the first that has the subscriber:
 *
 *   1. The policies in policy_file or in the configuration of the NF
 *   2. subscriber_file
 *   3. MongoDB
 *
 * The PCRF has neither a PLMN nor a slice, and passes NULL for plmn_id and
 * s_nssai. session_data must be initialized. The caller frees it with
 * OGS_SESSION_DATA_FREE(), also on failure.
 */
int ogs_dbi_session_data(
        const char *supi, const ogs_plmn_id_t *plmn_id,
        const ogs_s_nssai_t *s_nssai, const char *dnn,
        ogs_session_data_t *session_data);

/*
 * Read the session that iter points to, which is an entry of slice.session in
 * a subscriber document. supi is only for the logs. If pre_emption_required,
 * a PCC rule without its pre-emption capability or vulnerability is an error.
 *
 * session_data must be initialized. The caller frees it with
 * OGS_SESSION_DATA_FREE(), also on failure.
 */
int ogs_dbi_parse_session_data(const bson_iter_t *iter,
        const char *supi, const char *dnn, bool pre_emption_required,
        ogs_session_data_t *session_data);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_SESSION_H */
