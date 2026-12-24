/*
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

#include "ogs-dbi.h"
#include "core/abts.h"

#define SESSION_HEAD \
    "policy:\n" \
    "  - supi_range: 999700000000001-999709999999999\n" \
    "    session:\n" \
    "      - name: internet\n" \
    "        type: 3\n" \
    "        ambr:\n" \
    "          downlink: { value: 1, unit: 3 }\n" \
    "          uplink: { value: 1, unit: 3 }\n" \
    "        qos:\n" \
    "          index: 9\n" \
    "          arp: { priority_level: 8, pre_emption_vulnerability: 1, " \
                "pre_emption_capability: 1 }\n" \
    "        pcc_rule:\n"

#define FULL_ARP \
    "arp: { priority_level: 1, pre_emption_vulnerability: 1, " \
          "pre_emption_capability: 1 }"

/* An incomplete rule or flow is an error. It must not be skipped, because the
 * session would then start without it. */
static const char *const invalid_rules[] = {
    /* A rule without arp, before a complete rule */
    SESSION_HEAD
    "          - qos:\n"
    "              index: 1\n"
    "          - qos:\n"
    "              index: 5\n"
    "              " FULL_ARP "\n",
    /* A rule without index */
    SESSION_HEAD
    "          - qos:\n"
    "              " FULL_ARP "\n",
    /* The direction and the description are in two flows */
    SESSION_HEAD
    "          - qos:\n"
    "              index: 5\n"
    "              " FULL_ARP "\n"
    "            flow:\n"
    "              - direction: 2\n"
    "              - description: permit out udp from any to assigned\n",
    /* An unknown key in the rule, and one in arp */
    SESSION_HEAD
    "          - name: rule\n"
    "            qos:\n"
    "              index: 5\n"
    "              " FULL_ARP "\n",
    SESSION_HEAD
    "          - qos:\n"
    "              index: 5\n"
    "              arp: { priority_levle: 1, pre_emption_vulnerability: 1,\n"
    "                  pre_emption_capability: 1 }\n",
};

/* Each value of the first rule is different, to find values that are mixed up.
 * The second rule must not have anything from the first. */
static const char *complete_rules =
    SESSION_HEAD
    "          - qos:\n"
    "              index: 1\n"
    "              arp: { priority_level: 3, pre_emption_vulnerability: 2,\n"
    "                  pre_emption_capability: 1 }\n"
    "              mbr:\n"
    "                downlink: { value: 82, unit: 1 }\n"
    "                uplink: { value: 81, unit: 1 }\n"
    "              gbr:\n"
    "                downlink: { value: 64, unit: 1 }\n"
    "                uplink: { value: 63, unit: 1 }\n"
    "            flow:\n"
    "              - direction: 1\n"
    "                description: permit out udp from 10.0.0.1 to assigned\n"
    "              - direction: 3\n"
    "                description: permit out udp from 10.0.0.2 to assigned\n"
    "          - qos:\n"
    "              index: 5\n"
    "              " FULL_ARP "\n";

static ogs_session_data_t *parse_rv(abts_case *tc, const char *yaml,
        yaml_document_t *document, int expected)
{
    yaml_parser_t parser;
    ogs_yaml_iter_t iter;
    ogs_app_policy_conf_t *policy_conf = NULL;
    ogs_app_slice_conf_t *slice_conf = NULL;
    ogs_app_session_conf_t *session_conf = NULL;
    ogs_log_level_e app_level = ogs_log_get_domain_level(__ogs_app_domain);
    ogs_log_level_e dbi_level = ogs_log_get_domain_level(__ogs_dbi_domain);
    int rv;

    rv = yaml_parser_initialize(&parser);
    ABTS_TRUE(tc, rv);
    yaml_parser_set_input_string(&parser,
            (const unsigned char *)yaml, strlen(yaml));
    rv = yaml_parser_load(&parser, document);
    yaml_parser_delete(&parser);
    ABTS_TRUE(tc, rv);
    if (!rv)
        return NULL;

    ogs_yaml_iter_init(&iter, document);
    rv = ogs_yaml_iter_next(&iter);
    ABTS_TRUE(tc, rv);

    /* Silence only the errors that a rejected policy is expected to log */
    if (expected != OGS_OK) {
        ogs_log_set_domain_level(__ogs_app_domain, OGS_LOG_NONE);
        ogs_log_set_domain_level(__ogs_dbi_domain, OGS_LOG_NONE);
    }
    rv = ogs_dbi_parse_pcrf_policy_conf(&iter);
    ogs_log_set_domain_level(__ogs_app_domain, app_level);
    ogs_log_set_domain_level(__ogs_dbi_domain, dbi_level);
    ABTS_INT_EQUAL(tc, expected, rv);
    if (rv != OGS_OK)
        return NULL;

    policy_conf = ogs_app_policy_conf_find("imsi-999700000000001", NULL);
    ABTS_PTR_NOTNULL(tc, policy_conf);
    if (!policy_conf)
        return NULL;

    slice_conf = ogs_list_first(&policy_conf->slice_list);
    ABTS_PTR_NOTNULL(tc, slice_conf);
    if (!slice_conf)
        return NULL;

    session_conf = ogs_app_session_conf_find_by_dnn(slice_conf, "internet");
    ABTS_PTR_NOTNULL(tc, session_conf);
    return session_conf ? &session_conf->data : NULL;
}

static ogs_session_data_t *parse(abts_case *tc, const char *yaml,
        yaml_document_t *document)
{
    return parse_rv(tc, yaml, document, OGS_OK);
}

/* A session with num_of_rule complete rules, the first with num_of_flow
 * flows */
static char *rules_yaml(int num_of_rule, int num_of_flow)
{
    char *yaml = ogs_strdup(SESSION_HEAD);
    int i, j;

    for (i = 0; i < num_of_rule; i++) {
        yaml = ogs_mstrcatf(yaml,
                "          - qos:\n"
                "              index: 5\n"
                "              " FULL_ARP "\n");
        if (i == 0 && num_of_flow) {
            yaml = ogs_mstrcatf(yaml, "        flow:\n");
            for (j = 0; j < num_of_flow; j++)
                yaml = ogs_mstrcatf(yaml,
                        "              - direction: 2\n"
                        "                description: "
                        "\"permit out udp from 10.0.0.%d to assigned\"\n",
                        j + 1);
        }
    }

    return yaml;
}

static void pcc_rule_complete_rules(abts_case *tc, void *data)
{
    yaml_document_t document;
    ogs_session_data_t *session_data;

    ogs_app_config_init();
    session_data = parse(tc, complete_rules, &document);
    if (session_data) {
        ogs_pcc_rule_t *pcc_rule = &session_data->pcc_rule[0];

        ABTS_INT_EQUAL(tc, 3, session_data->session.session_type);
        ABTS_INT_EQUAL(tc, 9, session_data->session.qos.index);
        ABTS_TRUE(tc, session_data->session.ambr.downlink == 1000000000);

        ABTS_INT_EQUAL(tc, 2, session_data->num_of_pcc_rule);
        ABTS_STR_EQUAL(tc, "internet-g1", pcc_rule->name);
        ABTS_STR_EQUAL(tc, "internet-n1", pcc_rule->id);
        ABTS_INT_EQUAL(tc, 1, pcc_rule->precedence);
        ABTS_INT_EQUAL(tc, 1, pcc_rule->qos.index);
        ABTS_INT_EQUAL(tc, 3, pcc_rule->qos.arp.priority_level);
        ABTS_INT_EQUAL(tc, 2, pcc_rule->qos.arp.pre_emption_vulnerability);
        ABTS_INT_EQUAL(tc, 1, pcc_rule->qos.arp.pre_emption_capability);
        ABTS_TRUE(tc, pcc_rule->qos.mbr.downlink == 82000);
        ABTS_TRUE(tc, pcc_rule->qos.mbr.uplink == 81000);
        ABTS_TRUE(tc, pcc_rule->qos.gbr.downlink == 64000);
        ABTS_TRUE(tc, pcc_rule->qos.gbr.uplink == 63000);
        ABTS_INT_EQUAL(tc, 2, pcc_rule->num_of_flow);
        ABTS_INT_EQUAL(tc, OGS_FLOW_DOWNLINK_ONLY,
                pcc_rule->flow[0].direction);
        ABTS_INT_EQUAL(tc, OGS_FLOW_BIDIRECTIONAL,
                pcc_rule->flow[1].direction);
        ABTS_STR_EQUAL(tc, "permit out udp from 10.0.0.2 to assigned",
                pcc_rule->flow[1].description);

        pcc_rule = &session_data->pcc_rule[1];
        ABTS_STR_EQUAL(tc, "internet-g2", pcc_rule->name);
        ABTS_INT_EQUAL(tc, 5, pcc_rule->qos.index);
        ABTS_TRUE(tc, pcc_rule->qos.mbr.downlink == 0);
        ABTS_INT_EQUAL(tc, 0, pcc_rule->num_of_flow);
    }
    yaml_document_delete(&document);
    ogs_app_config_final();
}

static void pcc_rule_invalid(abts_case *tc, void *data)
{
    yaml_document_t document;

    ogs_app_config_init();
    parse_rv(tc, data, &document, OGS_ERROR);
    yaml_document_delete(&document);
    ogs_app_config_final();
}

/* OGS_MAX_NUM_OF_PCC_RULE rules are accepted */
static void pcc_rule_max_rules(abts_case *tc, void *data)
{
    yaml_document_t document;
    ogs_session_data_t *session_data;
    char *yaml = rules_yaml(OGS_MAX_NUM_OF_PCC_RULE, 0);

    ogs_app_config_init();
    session_data = parse(tc, yaml, &document);
    if (session_data) {
        ABTS_INT_EQUAL(tc, OGS_MAX_NUM_OF_PCC_RULE,
                session_data->num_of_pcc_rule);
        ABTS_STR_EQUAL(tc, "internet-g8",
                session_data->pcc_rule[OGS_MAX_NUM_OF_PCC_RULE-1].name);
    }
    yaml_document_delete(&document);
    ogs_app_config_final();
    ogs_free(yaml);
}

/* One rule more than OGS_MAX_NUM_OF_PCC_RULE is a config error */
static void pcc_rule_too_many_rules(abts_case *tc, void *data)
{
    yaml_document_t document;
    char *yaml = rules_yaml(OGS_MAX_NUM_OF_PCC_RULE+1, 0);

    ogs_app_config_init();
    parse_rv(tc, yaml, &document, OGS_ERROR);
    yaml_document_delete(&document);
    ogs_app_config_final();
    ogs_free(yaml);
}

/* OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE flows are accepted */
static void pcc_rule_max_flows(abts_case *tc, void *data)
{
    yaml_document_t document;
    ogs_session_data_t *session_data;
    char *yaml = rules_yaml(1, OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE);

    ogs_app_config_init();
    session_data = parse(tc, yaml, &document);
    if (session_data) {
        ABTS_INT_EQUAL(tc, 1, session_data->num_of_pcc_rule);
        ABTS_INT_EQUAL(tc, OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE,
                session_data->pcc_rule[0].num_of_flow);
    }
    yaml_document_delete(&document);
    ogs_app_config_final();
    ogs_free(yaml);
}

/* One flow more than OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE is a config error */
static void pcc_rule_too_many_flows(abts_case *tc, void *data)
{
    yaml_document_t document;
    char *yaml = rules_yaml(1, OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE+1);

    ogs_app_config_init();
    parse_rv(tc, yaml, &document, OGS_ERROR);
    yaml_document_delete(&document);
    ogs_app_config_final();
    ogs_free(yaml);
}

abts_suite *test_pcc_rule_config(abts_suite *suite)
{
    unsigned int i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, pcc_rule_complete_rules, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_rules); i++)
        abts_run_test(suite, pcc_rule_invalid, (void *)invalid_rules[i]);
    abts_run_test(suite, pcc_rule_max_rules, NULL);
    abts_run_test(suite, pcc_rule_too_many_rules, NULL);
    abts_run_test(suite, pcc_rule_max_flows, NULL);
    abts_run_test(suite, pcc_rule_too_many_flows, NULL);

    return suite;
}
