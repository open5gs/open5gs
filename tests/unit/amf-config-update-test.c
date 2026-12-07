/*
 * Copyright (C) 2026 by Yifeng He <pilafbigking@gmail.com>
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

#include "ogs-ngap.h"
#include "core/abts.h"

#include "amf/context.h"
#include "amf/ngap-handler.h"
#include "amf/ngap-path.h"

/*
 * Exercise the AMF Configuration Update outcome handlers directly,
 * without sockets or NF startup. The handlers assert on a non-NULL
 * SCTP socket, so the test gNB carries a dummy one; the address is
 * only used for logging.
 */
static amf_gnb_t *test_gnb_new(void)
{
    amf_gnb_t *gnb = ogs_calloc(1, sizeof(*gnb));

    ogs_assert(gnb);
    gnb->gnb_id = 0x1234;

    gnb->sctp.sock = ogs_calloc(1, sizeof(ogs_sock_t));
    ogs_assert(gnb->sctp.sock);
    gnb->sctp.addr = ogs_calloc(1, sizeof(ogs_sockaddr_t));
    ogs_assert(gnb->sctp.addr);
    ogs_inet_pton(AF_INET, "127.0.0.1", gnb->sctp.addr);

    return gnb;
}

static void test_gnb_free(amf_gnb_t *gnb)
{
    ogs_free(gnb->sctp.sock);
    ogs_free(gnb->sctp.addr);
    ogs_free(gnb);
}

static void build_failure(ogs_ngap_message_t *message,
        bool with_cause, bool with_time_to_wait)
{
    NGAP_UnsuccessfulOutcome_t *unsuccessfulOutcome = NULL;
    NGAP_AMFConfigurationUpdateFailure_t *failure = NULL;

    NGAP_AMFConfigurationUpdateFailureIEs_t *ie = NULL;
    NGAP_Cause_t *Cause = NULL;
    NGAP_TimeToWait_t *TimeToWait = NULL;

    memset(message, 0, sizeof(*message));
    message->present = NGAP_NGAP_PDU_PR_unsuccessfulOutcome;
    message->choice.unsuccessfulOutcome =
        ogs_calloc(1, sizeof(NGAP_UnsuccessfulOutcome_t));

    unsuccessfulOutcome = message->choice.unsuccessfulOutcome;
    unsuccessfulOutcome->procedureCode =
        NGAP_ProcedureCode_id_AMFConfigurationUpdate;
    unsuccessfulOutcome->criticality = NGAP_Criticality_reject;
    unsuccessfulOutcome->value.present =
        NGAP_UnsuccessfulOutcome__value_PR_AMFConfigurationUpdateFailure;

    failure = ogs_calloc(1, sizeof(*failure));
    ogs_assert(failure);
    unsuccessfulOutcome->value.choice.AMFConfigurationUpdateFailure =
        failure;

    failure->protocolIEs = ogs_asn_calloc_protocol_ies(
            &asn_DEF_NGAP_AMFConfigurationUpdateFailure);
    ogs_assert(failure->protocolIEs);

    if (with_time_to_wait) {
        ie = ogs_calloc(1, sizeof(*ie));
        ogs_assert(ie);
        ASN_SEQUENCE_ADD(failure->protocolIEs, ie);

        ie->id = NGAP_ProtocolIE_ID_id_TimeToWait;
        ie->criticality = NGAP_Criticality_ignore;
        ie->value.present =
            NGAP_AMFConfigurationUpdateFailureIEs__value_PR_TimeToWait;

        TimeToWait = ogs_calloc(1, sizeof(*TimeToWait));
        ogs_assert(TimeToWait);
        *TimeToWait = NGAP_TimeToWait_v5s;
        ie->value.choice.TimeToWait = TimeToWait;
    }

    if (with_cause) {
        ie = ogs_calloc(1, sizeof(*ie));
        ogs_assert(ie);
        ASN_SEQUENCE_ADD(failure->protocolIEs, ie);

        ie->id = NGAP_ProtocolIE_ID_id_Cause;
        ie->criticality = NGAP_Criticality_ignore;
        ie->value.present =
            NGAP_AMFConfigurationUpdateFailureIEs__value_PR_Cause;

        Cause = ogs_calloc(1, sizeof(*Cause));
        ogs_assert(Cause);
        Cause->present = NGAP_Cause_PR_radioNetwork;
        Cause->choice.radioNetwork = NGAP_CauseRadioNetwork_unspecified;
        ie->value.choice.Cause = Cause;
    }
}

static void failure_backoff_func(abts_case *tc, void *data)
{
    amf_gnb_t *gnb = test_gnb_new();
    ogs_ngap_message_t message;
    ogs_time_t before, after;
    int rv;

    build_failure(&message, true, true);

    ABTS_TRUE(tc, gnb->amf_config_update_wait_until == 0);

    before = ogs_get_monotonic_time();
    ngap_handle_amf_configuration_update_failure(gnb, &message);
    after = ogs_get_monotonic_time();

    /* TimeToWait v5s: re-initiation is deferred by about 5 seconds. */
    ABTS_TRUE(tc, gnb->amf_config_update_wait_until >=
            before + ogs_time_from_sec(4));
    ABTS_TRUE(tc, gnb->amf_config_update_wait_until <=
            after + ogs_time_from_sec(6));

    /* The back-off gate must refuse a re-initiation right away. */
    rv = ngap_send_amf_configuration_update(gnb);
    ABTS_INT_EQUAL(tc, OGS_ERROR, rv);

    ogs_ngap_free(&message);
    test_gnb_free(gnb);
}

static void failure_no_cause_func(abts_case *tc, void *data)
{
    amf_gnb_t *gnb = test_gnb_new();
    ogs_ngap_message_t message;
    ogs_log_level_e level = ogs_log_get_domain_level(__amf_log_domain);

    /* Cause is mandatory: without it no back-off may be recorded,
     * even when Time To Wait is present. */
    build_failure(&message, false, true);

    /* A missing Cause is intentional here and logs an expected error. */
    ogs_log_set_domain_level(__amf_log_domain, OGS_LOG_FATAL);
    ngap_handle_amf_configuration_update_failure(gnb, &message);
    ogs_log_set_domain_level(__amf_log_domain, level);

    ABTS_TRUE(tc, gnb->amf_config_update_wait_until == 0);

    ogs_ngap_free(&message);
    test_gnb_free(gnb);
}

static void ack_func(abts_case *tc, void *data)
{
    amf_gnb_t *gnb = test_gnb_new();
    ogs_ngap_message_t message;
    NGAP_SuccessfulOutcome_t *successfulOutcome = NULL;
    NGAP_AMFConfigurationUpdateAcknowledge_t *acknowledge = NULL;

    memset(&message, 0, sizeof(message));
    message.present = NGAP_NGAP_PDU_PR_successfulOutcome;
    message.choice.successfulOutcome =
        ogs_calloc(1, sizeof(NGAP_SuccessfulOutcome_t));

    successfulOutcome = message.choice.successfulOutcome;
    successfulOutcome->procedureCode =
        NGAP_ProcedureCode_id_AMFConfigurationUpdate;
    successfulOutcome->criticality = NGAP_Criticality_reject;
    successfulOutcome->value.present =
        NGAP_SuccessfulOutcome__value_PR_AMFConfigurationUpdateAcknowledge;

    acknowledge = ogs_calloc(1, sizeof(*acknowledge));
    ogs_assert(acknowledge);
    successfulOutcome->value.choice.AMFConfigurationUpdateAcknowledge =
        acknowledge;

    acknowledge->protocolIEs = ogs_asn_calloc_protocol_ies(
            &asn_DEF_NGAP_AMFConfigurationUpdateAcknowledge);
    ogs_assert(acknowledge->protocolIEs);

    ngap_handle_amf_configuration_update_ack(gnb, &message);

    /* An acknowledgement is only logged; it sets no back-off. */
    ABTS_TRUE(tc, gnb->amf_config_update_wait_until == 0);

    ogs_ngap_free(&message);
    test_gnb_free(gnb);
}

abts_suite *test_amf_config_update(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, failure_backoff_func, NULL);
    abts_run_test(suite, failure_no_cause_func, NULL);
    abts_run_test(suite, ack_func, NULL);

    return suite;
}
