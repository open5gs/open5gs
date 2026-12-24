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

#ifndef OGS_DBI_POLICY_FILE_H
#define OGS_DBI_POLICY_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Parse a list of policies, and add them with ogs_dbi_policy_add(). It is an
 * error if a key is unknown, repeated, missing or invalid.
 *
 * Each policy has a supi_range and/or plmn_id, and its slices.
 */
int ogs_dbi_parse_policy_conf(ogs_yaml_iter_t *parent);

/* Parse pcrf.policy, where each policy has a supi_range and its sessions
 * without slices. They are added as the default slice of the policy. */
int ogs_dbi_parse_pcrf_policy_conf(ogs_yaml_iter_t *parent);

/* Parse a list of QoS profiles. An entry that is incomplete, invalid or
 * repeated is ignored with a warning. */
int ogs_dbi_parse_qos_profiles_conf(ogs_yaml_iter_t *parent);

/*
 * Parse the policies and QoS profiles in policy_file, for the PCF and PCRF.
 * Do nothing if path is NULL.
 *
 * Call this after the NF has parsed its own configuration. If that already
 * has the same section, return OGS_ERROR instead of mixing the two.
 */
int ogs_dbi_parse_policy_file(const char *path);

#ifdef __cplusplus
}
#endif

#endif /* OGS_DBI_POLICY_FILE_H */
