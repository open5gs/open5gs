/*
 * Copyright (C) 2026 by Erol Yağız Aydın <ygzaydns@gmail.com>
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

#include "sbi-path.h"
#include "eir-fd-path.h"

static ogs_thread_t *thread;
static void eir_main(void *data);
static int initialized = 0;

int eir_initialize(void)
{
    int rv;

#define APP_NAME "eir"
    /* Local configuration can fail before eir_context_init() runs. */
    ogs_log_install_domain(&__eir_log_domain, "eir", ogs_core()->log.level);

    rv = ogs_config_parse_local_conf(APP_NAME);
    if (rv != OGS_OK) {
        ogs_error("Failed to parse EIR application configuration [%d]", rv);
        return rv;
    }

    ogs_sbi_context_init(OpenAPI_nf_type_5G_EIR);
    eir_context_init();

    rv = ogs_log_config_domain(
            ogs_config()->logger.domain, ogs_config()->logger.level);
    if (rv != OGS_OK) {
        ogs_error("Failed to configure EIR logging [%d]", rv);
        return rv;
    }

    rv = ogs_sbi_context_parse_config(APP_NAME, "nrf", "scp");
    if (rv != OGS_OK) {
        ogs_error("Failed to parse EIR SBI configuration [%d]", rv);
        return rv;
    }

    rv = eir_context_parse_config();
    if (rv != OGS_OK) {
        ogs_error("Failed to parse EIR configuration [%d]", rv);
        return rv;
    }

    /* The EIR can still answer. The AMF and MME have a policy for unknown
     * equipment. */
    if (!ogs_config()->equipment_file && !ogs_config()->db_uri)
        ogs_warn("No equipment_file or db_uri in '%s': "
                "all equipment is unknown", ogs_config()->file);

    rv = ogs_dbi_equipment_file_init(ogs_config()->equipment_file);
    if (rv != OGS_OK) {
        ogs_error("ogs_dbi_equipment_file_init() failed");
        return rv;
    }

    rv = ogs_dbi_mongodb_init(ogs_config()->db_uri);
    if (rv != OGS_OK) {
        ogs_error("Failed to initialize EIR database connection [%d]", rv);
        return rv;
    }

    rv = ogs_dbi_eir_init();
    if (rv != OGS_OK)
        ogs_warn("EIR database constraints could not be prepared; "
                "continuing with runtime validation");

    /* S13 towards the MME, with the same equipment records */
    if (eir_self()->s13_enabled) {
        rv = eir_fd_init();
        if (rv != OGS_OK) {
            ogs_error("Failed to initialize EIR Diameter S13 [%d]", rv);
            return rv;
        }
    } else {
        ogs_info("S13 is not served: no eir.freeDiameter configuration");
    }

    rv = eir_sbi_open();
    if (rv != OGS_OK) {
        ogs_error("Failed to open EIR SBI [%d]", rv);
        return rv;
    }

    thread = ogs_thread_create(eir_main, NULL);
    if (!thread) {
        ogs_error("Failed to create EIR event thread");
        return OGS_ERROR;
    }

    initialized = 1;

    return OGS_OK;
}

void eir_terminate(void)
{
    if (!initialized) return;

    ogs_queue_term(ogs_runtime()->queue);
    ogs_pollset_notify(ogs_runtime()->pollset);
    ogs_thread_destroy(thread);

    eir_sbi_close();

    if (eir_self()->s13_enabled)
        eir_fd_final();

    ogs_dbi_mongodb_final();
    ogs_dbi_equipment_file_final();

    eir_context_final();

    ogs_sbi_context_final();
}

static void eir_main(void *data)
{
    ogs_fsm_t eir_sm;
    int rv;

    ogs_fsm_init(&eir_sm, eir_state_initial, eir_state_final, 0);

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
            eir_event_t *e = NULL;

            rv = ogs_queue_trypop(ogs_runtime()->queue, (void**)&e);
            ogs_assert(rv != OGS_ERROR);

            if (rv == OGS_DONE)
                goto done;

            if (rv == OGS_RETRY)
                break;

            ogs_assert(e);
            ogs_fsm_dispatch(&eir_sm, e);
            ogs_event_free(e);
        }
    }
done:
    ogs_sbi_nf_fsm_fini_all();
    ogs_sbi_graceful_shutdown();
    ogs_fsm_fini(&eir_sm, 0);
}
