/*
 * Copyright (C) 2019-2023 by Sukchan Lee <acetcom@gmail.com>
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

#if !defined(OGS_CONFIG_INSIDE) && !defined(OGS_CONFIG_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_CONFIG_CONTEXT_H
#define OGS_CONFIG_CONTEXT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ogs_config_context_s {
    const char *file;
    void *document;

    const char *db_uri;

    /* Paths of optional files, or NULL. The NFs that use a file read it. */
    const char *subscriber_file;
    const char *policy_file;
    const char *equipment_file;

    struct {
        ogs_log_ts_e timestamp;
    } logger_default;

    struct {
        const char *file;
        const char *level;
        const char *domain;
        ogs_log_ts_e timestamp;
    } logger;

    struct {
        int udp_port;
    } usrsctp;

    struct metrics {
        uint64_t max_specs;
    } metrics;

    /* Which section to read if the file has more than one for the same NF.
     * The first is 0. Set with the option -k. */
    int section_id;

} ogs_config_context_t;

/* Clear ogs_config(), ogs_global_conf() and ogs_local_conf() */
int ogs_config_init(void);
void ogs_config_final(void);

ogs_config_context_t *ogs_config(void);

/*
 * Read the main configuration file, except the section of each NF, which is
 * read by the NF. The file name is not copied. The values can point to the
 * document, which ogs_config_final() frees.
 */
int ogs_config_read(const char *file);

#ifdef __cplusplus
}
#endif

#endif /* OGS_CONFIG_CONTEXT_H */
