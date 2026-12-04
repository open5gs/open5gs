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

#include "upf/context.h"
#include "core/abts.h"

static void urr_init(ogs_pfcp_urr_t *urr, ogs_pfcp_urr_id_t id)
{
    memset(urr, 0, sizeof(*urr));
    urr->id = id;
    urr->rep_triggers.quota_validity_time = 1;
    urr->rep_triggers.time_quota = 1;
    urr->rep_triggers.time_threshold = 1;
    urr->quota_validity_time = 10;
    urr->time_quota = 10;
    urr->time_threshold = 10;
}

/*
 * The timers of time-based URR triggers are allocated while the PFCP request
 * can still be rejected. Starting them later, at the first packet or at a new
 * reporting period, must not abort when the timer pool is empty.
 */
static void test_urr_timer_pool(abts_case *tc, void *data)
{
    ogs_timer_mgr_t *mgr = ogs_app()->timer_mgr;
    ogs_log_level_e upf_level = ogs_log_get_domain_level(__upf_log_domain);
    ogs_log_level_e event_level = ogs_log_get_domain_level(__ogs_event_domain);
    upf_sess_t *sess = NULL;
    upf_sess_urr_acc_t *acc1 = NULL, *acc2 = NULL;
    ogs_pfcp_urr_t urr1, urr2;
    ogs_timer_t *spare[2], *probe[3];
    int i;

    sess = ogs_calloc(1, sizeof(*sess));
    ogs_assert(sess);
    urr_init(&urr1, 1);
    urr_init(&urr2, 2);
    acc1 = &sess->urr_acc[0];
    acc2 = &sess->urr_acc[1];

    /* Running out of timers below deliberately logs errors. */
    ogs_log_set_domain_level(__upf_log_domain, OGS_LOG_FATAL);
    ogs_log_set_domain_level(__ogs_event_domain, OGS_LOG_FATAL);

    /* A pool of 4 with 2 taken: the URR needs 3 timers */
    spare[0] = ogs_timer_add(mgr, NULL, NULL);
    spare[1] = ogs_timer_add(mgr, NULL, NULL);
    ABTS_PTR_NOTNULL(tc, spare[0]);
    ABTS_PTR_NOTNULL(tc, spare[1]);
    ABTS_INT_EQUAL(tc, OGS_ERROR, upf_sess_urr_acc_timers_alloc(sess, &urr1));

    /* One more free: the allocation completes and empties the pool */
    ogs_timer_delete(spare[1]);
    ABTS_INT_EQUAL(tc, OGS_OK, upf_sess_urr_acc_timers_alloc(sess, &urr1));
    ABTS_PTR_EQUAL(tc, NULL, ogs_timer_add(mgr, NULL, NULL));

    /* Allocating again takes nothing from the pool */
    ABTS_INT_EQUAL(tc, OGS_OK, upf_sess_urr_acc_timers_alloc(sess, &urr1));

    /* Starting the allocated timers does not need the pool */
    upf_sess_urr_acc_timers_setup(sess, &urr1);
    ABTS_TRUE(tc, acc1->t_validity_time && acc1->t_validity_time->running);
    ABTS_TRUE(tc, acc1->t_time_quota && acc1->t_time_quota->running);
    ABTS_TRUE(tc, acc1->t_time_threshold && acc1->t_time_threshold->running);

    /* Timers that were not allocated are not started, without aborting */
    upf_sess_urr_acc_timers_setup(sess, &urr2);
    ABTS_PTR_EQUAL(tc, NULL, acc2->t_validity_time);
    ABTS_PTR_EQUAL(tc, NULL, acc2->t_time_quota);
    ABTS_PTR_EQUAL(tc, NULL, acc2->t_time_threshold);

    ogs_log_set_domain_level(__ogs_event_domain, event_level);
    ogs_log_set_domain_level(__upf_log_domain, upf_level);

    /* Removing the URR's accounting gives its timers back */
    upf_sess_urr_acc_remove(sess, urr1.id);
    upf_sess_urr_acc_remove(sess, urr2.id);
    for (i = 0; i < 3; i++) {
        probe[i] = ogs_timer_add(mgr, NULL, NULL);
        ABTS_PTR_NOTNULL(tc, probe[i]);
    }
    for (i = 0; i < 3; i++)
        if (probe[i])
            ogs_timer_delete(probe[i]);

    ogs_timer_delete(spare[0]);
    ogs_free(sess);
}

abts_suite *test_upf_urr_timer(abts_suite *suite)
{
    ogs_app_context_init();
    ogs_app()->timer_mgr = ogs_timer_mgr_create(4);

    suite = ADD_SUITE(suite)

    abts_run_test(suite, test_urr_timer_pool, NULL);

    ogs_timer_mgr_destroy(ogs_app()->timer_mgr);
    ogs_app()->timer_mgr = NULL;
    ogs_app_context_final();

    return suite;
}
