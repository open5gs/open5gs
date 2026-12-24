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

#if !defined(OGS_RUNTIME_INSIDE) && !defined(OGS_RUNTIME_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_RUNTIME_CONTEXT_H
#define OGS_RUNTIME_CONTEXT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ogs_runtime_context_s {
    const char *version;

    ogs_queue_t *queue;
    ogs_timer_mgr_t *timer_mgr;
    ogs_pollset_t *pollset;

    struct {
        uint64_t gtpu;

        uint64_t sess;
        uint64_t bearer;
        uint64_t tunnel;

        uint64_t nf_service;

        uint64_t timer;
        uint64_t message;
        uint64_t event;
        uint64_t socket;
        uint64_t subscription;
        uint64_t xact;
        uint64_t stream;

        uint64_t nf;
        uint64_t gtp_node;

        uint64_t csmap;
        uint64_t emerg;

        uint64_t impi;
        uint64_t impu;
    } pool;

} ogs_runtime_context_t;

int ogs_runtime_context_init(void);
void ogs_runtime_context_final(void);

ogs_runtime_context_t *ogs_runtime(void);

/* Set the sizes in ogs_runtime()->pool from ogs_global_conf()->max.
 * Call this once, after the configuration file is read. */
void ogs_runtime_pool_init(void);

#ifdef __cplusplus
}
#endif

#endif /* OGS_RUNTIME_CONTEXT_H */
