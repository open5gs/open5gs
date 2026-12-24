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

#include "ogs-runtime.h"

void ogs_runtime_pool_init(void)
{
    const uint64_t max_ue = ogs_global_conf()->max.ue;
    const uint64_t max_peer = ogs_global_conf()->max.peer;
    const uint64_t max_gtp_peer = ogs_global_conf()->max.gtp_peer;

    ogs_runtime()->pool.gtpu = max_ue * OGS_MAX_NUM_OF_GTPU_BUFFER;

#define MAX_NUM_OF_TUNNEL       3   /* Num of Tunnel per Bearer */
    ogs_runtime()->pool.sess = max_ue * OGS_MAX_NUM_OF_SESS;
    ogs_runtime()->pool.bearer =
        ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_BEARER;
    ogs_runtime()->pool.tunnel = ogs_runtime()->pool.bearer * MAX_NUM_OF_TUNNEL;

#define POOL_NUM_PER_UE 16
    ogs_runtime()->pool.timer = max_ue * POOL_NUM_PER_UE;
    ogs_runtime()->pool.event = max_ue * POOL_NUM_PER_UE;
    ogs_runtime()->pool.socket = max_ue * POOL_NUM_PER_UE;
    ogs_runtime()->pool.xact = max_ue * POOL_NUM_PER_UE;
    ogs_runtime()->pool.stream = max_ue * POOL_NUM_PER_UE;

    ogs_runtime()->pool.nf = max_peer;

    /* Size both SBI message pools for incoming requests and transactions. */
    ogs_runtime()->pool.message =
        ogs_runtime()->pool.event + ogs_runtime()->pool.xact;

#define NF_SERVICE_PER_NF_INSTANCE 16
    ogs_runtime()->pool.nf_service =
        ogs_runtime()->pool.nf * NF_SERVICE_PER_NF_INSTANCE;
    ogs_runtime()->pool.subscription =
        ogs_runtime()->pool.nf * NF_SERVICE_PER_NF_INSTANCE;

    ogs_runtime()->pool.gtp_node = ogs_runtime()->pool.nf;
    if (max_gtp_peer)
        ogs_runtime()->pool.gtp_node = max_gtp_peer;

    /* Num of TAI-LAI Mapping Table */
    ogs_runtime()->pool.csmap = ogs_runtime()->pool.nf;

#define MAX_NUM_OF_IMPU         8
    ogs_runtime()->pool.impi = max_ue;
    ogs_runtime()->pool.impu = ogs_runtime()->pool.impi * MAX_NUM_OF_IMPU;

#define MAX_NUM_EMERG           8
    ogs_runtime()->pool.emerg = MAX_NUM_EMERG;
}
