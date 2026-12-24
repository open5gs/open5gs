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

#include "init.h"
#include "sbi-path.h"

static ogs_thread_t *thread;
static void af_main(void *data);

static int initialized = 0;

int af_initialize(void)
{
    bool no_scp, no_nrf;
    int rv;

#define APP_NAME "af"
    rv = ogs_config_parse_local_conf(APP_NAME);
    if (rv != OGS_OK) return rv;

    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    af_context_init();

    rv = ogs_log_config_domain(
            ogs_config()->logger.domain, ogs_config()->logger.level);
    if (rv != OGS_OK) return rv;

    no_scp = ogs_global_conf()->parameter.no_scp;
    no_nrf = ogs_global_conf()->parameter.no_nrf;

    ogs_global_conf()->parameter.no_scp = false;
    ogs_global_conf()->parameter.no_nrf = false;

    rv = ogs_sbi_context_parse_config(APP_NAME, "nrf", "scp");
    if (rv != OGS_OK) return rv;

    ogs_global_conf()->parameter.no_scp = no_scp;
    ogs_global_conf()->parameter.no_nrf = no_nrf;

    rv = af_context_parse_config();
    if (rv != OGS_OK) return rv;

    rv = af_sbi_open();
    if (rv != 0) return OGS_ERROR;

    thread = ogs_thread_create(af_main, NULL);
    if (!thread) return OGS_ERROR;

    initialized = 1;

    return OGS_OK;
}

void af_terminate(void)
{
    if (!initialized) return;

    ogs_queue_term(ogs_runtime()->queue);
    ogs_pollset_notify(ogs_runtime()->pollset);
    ogs_thread_destroy(thread);

    af_sbi_close();

    af_context_final();
    ogs_sbi_context_final();
}

static void af_main(void *data)
{
    ogs_fsm_t af_sm;
    int rv;

    ogs_fsm_init(&af_sm, af_state_initial, af_state_final, 0);

    for ( ;; ) {
        ogs_pollset_poll(ogs_runtime()->pollset,
                ogs_timer_mgr_next(ogs_runtime()->timer_mgr));

        /*
         * After ogs_pollset_poll(), ogs_timer_mgr_expire() must be called.
         *
         * The reason is why ogs_timer_mgr_next() can get the current value
         * when ogs_timer_stop() is called internally in ogs_timer_mgr_expire().
         *
         * You should not use event-queue before ogs_timer_mgr_expire().
         * In this case, ogs_timer_mgr_expire() does not work
         * because 'if rv == OGS_DONE' statement is exiting and
         * not calling ogs_timer_mgr_expire().
         */
        ogs_timer_mgr_expire(ogs_runtime()->timer_mgr);

        for ( ;; ) {
            af_event_t *e = NULL;

            rv = ogs_queue_trypop(ogs_runtime()->queue, (void**)&e);
            ogs_assert(rv != OGS_ERROR);

            if (rv == OGS_DONE)
                goto done;

            if (rv == OGS_RETRY)
                break;

            ogs_assert(e);
            ogs_fsm_dispatch(&af_sm, e);
            ogs_event_free(e);
        }
    }
done:
    ogs_sbi_nf_fsm_fini_all();
    ogs_sbi_graceful_shutdown();
    ogs_fsm_fini(&af_sm, 0);
}
