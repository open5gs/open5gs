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

#include "ogs-dbi.h"
#include "core/abts.h"

#define SECURITY \
    "    security:\n" \
    "      k: 465B5CE8B199B49FAA5F0A2EE238A6BC\n" \
    "      opc: E8ED289DEBA952E4283B54E88E6183CA\n" \
    "      amf: 8000\n" \
    "      sqn: 64\n"

#define AMBR(indent) \
    indent "ambr:\n" \
    indent "  downlink: { value: 1, unit: 3 }\n" \
    indent "  uplink: { value: 2, unit: 2 }\n"

#define SESSION(name) \
    "          - name: " name "\n" \
    "            type: 3\n" \
    AMBR("            ") \
    "            qos:\n" \
    "              index: 9\n" \
    "              arp:\n" \
    "                priority_level: 8\n" \
    "                pre_emption_vulnerability: 1\n" \
    "                pre_emption_capability: 1\n"

#define SLICE \
    "    slice:\n" \
    "      - sst: 1\n" \
    "        sd: 000001\n" \
    "        default_indicator: true\n" \
    "        session:\n" \
    SESSION("internet")

/* These follow SESSION(), as they are keys of the session */
#define PCC_RULE(index) \
    "              - qos:\n" \
    "                  index: " index "\n" \
    "                  arp:\n" \
    "                    priority_level: 2\n" \
    "                    pre_emption_vulnerability: 2\n" \
    "                    pre_emption_capability: 1\n"

#define SUBSCRIBER(supi) \
    "  - supi: " supi "\n" SECURITY AMBR("    ") SLICE

/* Load a subscriber file with this content. Return what
 * ogs_dbi_subscriber_file_init() returns. The caller calls unload(). */
static int load(abts_case *tc,
        yaml_document_t *document, const char *content, int expected)
{
    yaml_parser_t parser;
    ogs_log_level_e dbi_level = ogs_log_get_domain_level(__ogs_dbi_domain);
    ogs_log_level_e app_level = ogs_log_get_domain_level(__ogs_app_domain);
    int rv;

    rv = yaml_parser_initialize(&parser);
    ABTS_TRUE(tc, rv);
    yaml_parser_set_input_string(&parser,
            (const unsigned char *)content, strlen(content));
    rv = yaml_parser_load(&parser, document);
    yaml_parser_delete(&parser);
    ABTS_TRUE(tc, rv);
    if (!rv)
        return OGS_ERROR;

    ogs_app()->subscriber_file = "subscriber.yaml";
    ogs_app()->subscriber_document = document;

    /* Silence only the errors that a rejected file is expected to log */
    if (expected != OGS_OK) {
        ogs_log_set_domain_level(__ogs_dbi_domain, OGS_LOG_NONE);
        ogs_log_set_domain_level(__ogs_app_domain, OGS_LOG_NONE);
    }
    rv = ogs_dbi_subscriber_file_init();
    ogs_log_set_domain_level(__ogs_dbi_domain, dbi_level);
    ogs_log_set_domain_level(__ogs_app_domain, app_level);

    ABTS_INT_EQUAL(tc, expected, rv);

    return rv;
}

static void unload(yaml_document_t *document)
{
    ogs_dbi_subscriber_file_final();

    if (ogs_app()->subscriber_document) {
        yaml_document_delete(document);
        ogs_app()->subscriber_document = NULL;
        ogs_app()->subscriber_file = NULL;
    }
}

/* The values must be the same as for this subscriber in MongoDB */
static void subscriber_data_test(abts_case *tc, void *data)
{
    static const char *content =
        "subscriber:\n"
        "  - supi: 999700000000001\n"
        SECURITY
        "    msisdn: [ 491725670014, 491725670015 ]\n"
        AMBR("    ")
        SLICE
        "            ue: { ipv4: 10.45.0.5, ipv6: \"2001:db8:cafe::5\" }\n"
        "            lbo_roaming_allowed: true\n"
        SESSION("ims")
        SUBSCRIBER("999700000000002");
    char supi[] = "imsi-999700000000001";
    char msisdn[] = "491725670015";
    yaml_document_t document;
    ogs_dbi_auth_info_t auth_info;
    ogs_subscription_data_t subscription_data;
    ogs_msisdn_data_t msisdn_data;
    uint8_t k[OGS_KEY_LEN];
    uint8_t opc[OGS_KEY_LEN];

    if (load(tc, &document, content, OGS_OK) != OGS_OK) {
        unload(&document);
        return;
    }

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_auth_info(supi, &auth_info));
    ogs_hex_from_string("465B5CE8B199B49FAA5F0A2EE238A6BC", k, sizeof(k));
    ogs_hex_from_string("E8ED289DEBA952E4283B54E88E6183CA", opc, sizeof(opc));
    ABTS_TRUE(tc, memcmp(auth_info.k, k, sizeof(k)) == 0);
    ABTS_TRUE(tc, memcmp(auth_info.opc, opc, sizeof(opc)) == 0);
    ABTS_INT_EQUAL(tc, 1, auth_info.use_opc);
    ABTS_INT_EQUAL(tc, 0x80, auth_info.amf[0]);
    ABTS_TRUE(tc, auth_info.sqn == 64);

    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_dbi_subscription_data(supi, &subscription_data));
    ABTS_STR_EQUAL(tc, "999700000000001", subscription_data.imsi);
    ABTS_TRUE(tc, subscription_data.ambr.downlink == 1000000000);
    ABTS_TRUE(tc, subscription_data.ambr.uplink == 2000000);
    ABTS_INT_EQUAL(tc, 2, subscription_data.num_of_msisdn);
    ABTS_STR_EQUAL(tc, "491725670014", subscription_data.msisdn[0].bcd);

    /* Not in the file, so these have the default values */
    ABTS_INT_EQUAL(tc, 32, subscription_data.access_restriction_data);
    ABTS_INT_EQUAL(tc, 12, subscription_data.subscribed_rau_tau_timer);

    ABTS_INT_EQUAL(tc, 1, subscription_data.num_of_slice);
    ABTS_INT_EQUAL(tc, 1, subscription_data.slice[0].s_nssai.sst);
    ABTS_INT_EQUAL(tc, 1, subscription_data.slice[0].s_nssai.sd.v);
    ABTS_TRUE(tc, subscription_data.slice[0].default_indicator);
    ABTS_INT_EQUAL(tc, 2, subscription_data.slice[0].num_of_session);
    ABTS_STR_EQUAL(tc, "internet",
            subscription_data.slice[0].session[0].name);
    ABTS_TRUE(tc, subscription_data.slice[0].session[0].ue_ip.ipv4);
    ABTS_TRUE(tc, subscription_data.slice[0].session[0].ue_ip.ipv6);
    ABTS_TRUE(tc, subscription_data.slice[0].session[0].lbo_roaming_allowed);
    ABTS_TRUE(tc, !subscription_data.slice[0].session[1].ue_ip.ipv4);
    ABTS_TRUE(tc, !subscription_data.slice[0].session[1].lbo_roaming_allowed);
    ogs_subscription_data_free(&subscription_data);

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_msisdn_data(msisdn, &msisdn_data));
    ABTS_STR_EQUAL(tc, "999700000000001", msisdn_data.imsi.bcd);

    unload(&document);
}

/* PCC rules are most of what the tests set for each subscriber */
static void session_data_test(abts_case *tc, void *data)
{
    static const char *content =
        "subscriber:\n" SUBSCRIBER("999700000000001")
        "            ipv4_framed_routes: [ 10.45.33.0/24, 10.45.35.0/24 ]\n"
        "            ipv6_framed_routes: [ \"2001:db8:face::/48\" ]\n"
        "            pcc_rule:\n"
        PCC_RULE("1")
        "                  mbr:\n"
        "                    downlink: { value: 82, unit: 1 }\n"
        "                    uplink: { value: 81, unit: 1 }\n"
        "                  gbr:\n"
        "                    downlink: { value: 64, unit: 1 }\n"
        "                    uplink: { value: 63, unit: 1 }\n"
        "                flow:\n"
        "                  - direction: 1\n"
        "                    description: permit out ip from any to assigned\n"
        "                  - direction: 2\n"
        "                    description: permit out udp from any to assigned\n"
        PCC_RULE("5");
    char supi[] = "imsi-999700000000001";
    yaml_document_t document;
    ogs_s_nssai_t s_nssai;
    ogs_session_data_t session_data;
    ogs_pcc_rule_t *pcc_rule = NULL;

    if (load(tc, &document, content, OGS_OK) != OGS_OK) {
        unload(&document);
        return;
    }

    memset(&s_nssai, 0, sizeof(s_nssai));
    s_nssai.sst = 1;
    s_nssai.sd.v = 1;

    memset(&session_data, 0, sizeof(session_data));
    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_dbi_session_data(supi, &s_nssai, "internet", &session_data));
    ABTS_STR_EQUAL(tc, "internet", session_data.session.name);
    ABTS_INT_EQUAL(tc, 9, session_data.session.qos.index);

    ABTS_PTR_NOTNULL(tc, session_data.session.ipv4_framed_routes);
    if (session_data.session.ipv4_framed_routes)
        ABTS_STR_EQUAL(tc, "10.45.35.0/24",
                session_data.session.ipv4_framed_routes[1]);
    ABTS_PTR_NOTNULL(tc, session_data.session.ipv6_framed_routes);
    if (session_data.session.ipv6_framed_routes)
        ABTS_STR_EQUAL(tc, "2001:db8:face::/48",
                session_data.session.ipv6_framed_routes[0]);

    ABTS_INT_EQUAL(tc, 2, session_data.num_of_pcc_rule);
    pcc_rule = &session_data.pcc_rule[0];
    ABTS_INT_EQUAL(tc, 1, pcc_rule->qos.index);
    ABTS_INT_EQUAL(tc, 2, pcc_rule->qos.arp.priority_level);
    ABTS_INT_EQUAL(tc, 1, pcc_rule->qos.arp.pre_emption_capability);
    ABTS_INT_EQUAL(tc, 2, pcc_rule->qos.arp.pre_emption_vulnerability);
    ABTS_TRUE(tc, pcc_rule->qos.mbr.downlink == 82000);
    ABTS_TRUE(tc, pcc_rule->qos.mbr.uplink == 81000);
    ABTS_TRUE(tc, pcc_rule->qos.gbr.downlink == 64000);
    ABTS_TRUE(tc, pcc_rule->qos.gbr.uplink == 63000);
    ABTS_INT_EQUAL(tc, 2, pcc_rule->num_of_flow);
    ABTS_INT_EQUAL(tc, OGS_FLOW_UPLINK_ONLY, pcc_rule->flow[1].direction);
    ABTS_STR_EQUAL(tc, "permit out udp from any to assigned",
            pcc_rule->flow[1].description);

    pcc_rule = &session_data.pcc_rule[1];
    ABTS_INT_EQUAL(tc, 5, pcc_rule->qos.index);
    ABTS_TRUE(tc, pcc_rule->qos.gbr.downlink == 0);
    ABTS_INT_EQUAL(tc, 0, pcc_rule->num_of_flow);

    OGS_SESSION_DATA_FREE(&session_data);
    unload(&document);
}

static void ims_data_test(abts_case *tc, void *data)
{
    static const char *content =
        "subscriber:\n" SUBSCRIBER("999700000000001")
        "    msisdn: [ 491725670014 ]\n"
        "    ifc:\n"
        "      - priority: 3\n"
        "        trigger_point:\n"
        "          condition_type_cnf: 1\n"
        "          spt:\n"
        "            - { group: 1, method: INVITE }\n"
        "            - { condition_negated: 1, session_case: 2 }\n"
        "            - sip_header: { header: Accept, content: text }\n"
        "        application_server:\n"
        "          server_name: sip:as.example.org:5060\n"
        "          include_register_request: true\n";
    char supi[] = "imsi-999700000000001";
    yaml_document_t document;
    ogs_ims_data_t ims_data;
    ogs_ifc_t *ifc = NULL;

    if (load(tc, &document, content, OGS_OK) != OGS_OK) {
        unload(&document);
        return;
    }

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_ims_data(supi, &ims_data));
    ABTS_INT_EQUAL(tc, 1, ims_data.num_of_msisdn);
    ABTS_INT_EQUAL(tc, 1, ims_data.num_of_ifc);

    ifc = &ims_data.ifc[0];
    ABTS_INT_EQUAL(tc, 3, ifc->priority);
    ABTS_INT_EQUAL(tc, OGS_CONJUNCTIVE_NORMAL_FORMAT,
            ifc->trigger_point.condition_type_cnf);
    ABTS_INT_EQUAL(tc, 3, ifc->trigger_point.num_of_spt);
    ABTS_INT_EQUAL(tc, 1, ifc->trigger_point.spt[0].group);
    ABTS_STR_EQUAL(tc, "INVITE", ifc->trigger_point.spt[0].method);
    ABTS_INT_EQUAL(tc, 1, ifc->trigger_point.spt[1].condition_negated);
    ABTS_INT_EQUAL(tc, 2, ifc->trigger_point.spt[1].session_case);
    ABTS_STR_EQUAL(tc, "Accept", ifc->trigger_point.spt[2].header);
    ABTS_STR_EQUAL(tc, "text", ifc->trigger_point.spt[2].header_content);
    ABTS_STR_EQUAL(tc, "sip:as.example.org:5060",
            ifc->application_server.server_name);
    ABTS_TRUE(tc, ifc->application_server.include_register_request);
    ABTS_TRUE(tc, !ifc->application_server.include_register_response);

    ogs_ims_data_free(&ims_data);
    unload(&document);
}

/* Without db_uri, a subscriber that is not in the file is not found. MongoDB
 * is not initialized, so it must not be used. */
static void not_found_test(abts_case *tc, void *data)
{
    char supi[] = "imsi-999700000000003";
    char imeisv[] = "4370816125816151";
    char host[] = "mme.example.org", realm[] = "example.org";
    ogs_log_level_e level = ogs_log_get_domain_level(__ogs_dbi_domain);
    yaml_document_t document;
    ogs_dbi_auth_info_t auth_info;
    ogs_subscription_data_t subscription_data;

    if (load(tc, &document,
            "subscriber:\n" SUBSCRIBER("999700000000001"), OGS_OK) == OGS_OK) {
        ogs_log_set_domain_level(__ogs_dbi_domain, OGS_LOG_NONE);
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_auth_info(supi, &auth_info));
        ABTS_INT_EQUAL(tc, OGS_ERROR,
                ogs_dbi_subscription_data(supi, &subscription_data));
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_update_sqn(supi, 1));
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_increment_sqn(supi));
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_update_imeisv(supi, imeisv));
        ABTS_INT_EQUAL(tc, OGS_ERROR,
                ogs_dbi_update_mme(supi, host, realm, false));
        ogs_log_set_domain_level(__ogs_dbi_domain, level);
    }

    unload(&document);
}

/* A document from MongoDB is not used if its IMSI is in the file, even if it
 * was found by an MSISDN that is not in the file. */
static void hidden_document_test(abts_case *tc, void *data)
{
    yaml_document_t document;
    bson_t *hidden = BCON_NEW("imsi", BCON_UTF8("999700000000001"),
            "msisdn", "[", BCON_UTF8("2001"), "]");
    bson_t *other = BCON_NEW("imsi", BCON_UTF8("999700000000003"),
            "msisdn", "[", BCON_UTF8("2001"), "]");

    if (load(tc, &document, "subscriber:\n"
                SUBSCRIBER("999700000000001") "    msisdn: [ 1001 ]\n",
                OGS_OK) == OGS_OK) {
        ABTS_PTR_NOTNULL(tc, ogs_dbi_file_subscriber_find_by_imsi_or_msisdn(
                    "1001"));
        ABTS_PTR_EQUAL(tc, NULL,
                ogs_dbi_file_subscriber_find_by_imsi_or_msisdn("2001"));

        ABTS_PTR_NOTNULL(tc,
                ogs_dbi_file_subscriber_find_by_document(hidden));
        ABTS_PTR_EQUAL(tc, NULL,
                ogs_dbi_file_subscriber_find_by_document(other));
    }

    bson_destroy(hidden);
    bson_destroy(other);
    unload(&document);
}

/* Values that change at runtime are kept in memory for each subscriber */
static void runtime_update_test(abts_case *tc, void *data)
{
    char supi[] = "imsi-999700000000001";
    char other[] = "imsi-999700000000002";
    char host1[] = "mme1.example.org", host2[] = "mme-2.example.org";
    char realm[] = "example.org";
    yaml_document_t document;
    ogs_dbi_auth_info_t auth_info;
    ogs_subscription_data_t subscription_data;

    if (load(tc, &document, "subscriber:\n"
                SUBSCRIBER("999700000000001") SUBSCRIBER("999700000000002"),
                OGS_OK) != OGS_OK) {
        unload(&document);
        return;
    }

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_update_sqn(supi, 128));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_increment_sqn(supi));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_auth_info(supi, &auth_info));
    ABTS_TRUE(tc, auth_info.sqn == 160);

    /* The SQN has 48 bits */
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_update_sqn(supi, OGS_MAX_SQN));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_increment_sqn(supi));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_auth_info(supi, &auth_info));
    ABTS_TRUE(tc, auth_info.sqn == 31);

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_update_mme(supi, host1, realm, false));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_update_mme(supi, host2, realm, true));
    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_dbi_subscription_data(supi, &subscription_data));
    ABTS_STR_EQUAL(tc, host2, subscription_data.mme_host);
    ABTS_STR_EQUAL(tc, realm, subscription_data.mme_realm);
    ABTS_TRUE(tc, subscription_data.purge_flag);
    ogs_subscription_data_free(&subscription_data);

    /* Storing the MME must not reset the SQN */
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_auth_info(supi, &auth_info));
    ABTS_TRUE(tc, auth_info.sqn == 31);

    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_auth_info(other, &auth_info));
    ABTS_TRUE(tc, auth_info.sqn == 64);

    unload(&document);
}

static void invalid_subscriber_test(abts_case *tc, void *data)
{
    const char *content = data;
    yaml_document_t document;

    load(tc, &document, content, OGS_ERROR);
    unload(&document);
}

abts_suite *test_dbi_subscriber_file(abts_suite *suite)
{
    static const char *const invalid_subscribers[] = {
        /* No supi, a supi with a prefix, and a repeated supi */
        "subscriber:\n  -\n" SECURITY AMBR("    ") SLICE,
        "subscriber:\n" SUBSCRIBER("imsi-999700000000001"),
        "subscriber:\n"
            SUBSCRIBER("999700000000001") SUBSCRIBER("999700000000001"),
        /* No security, no slice, and no UE-AMBR */
        "subscriber:\n  - supi: 999700000000001\n" AMBR("    ") SLICE,
        "subscriber:\n  - supi: 999700000000001\n" SECURITY AMBR("    "),
        "subscriber:\n  - supi: 999700000000001\n" SECURITY SLICE,
        /* Unknown and repeated keys */
        "subscriber:\n" SUBSCRIBER("999700000000001") "    unknown: 1\n",
        "subscriber:\n" SUBSCRIBER("999700000000001") AMBR("    "),
        /* A short key, both opc and op, and neither */
        "subscriber:\n  - supi: 999700000000001\n"
            "    security: { k: 465B, opc: 465B, amf: 8000 }\n"
            AMBR("    ") SLICE,
        "subscriber:\n  - supi: 999700000000001\n"
            SECURITY "      op: E8ED289DEBA952E4283B54E88E6183CA\n"
            AMBR("    ") SLICE,
        "subscriber:\n  - supi: 999700000000001\n"
            "    security:\n"
            "      k: 465B5CE8B199B49FAA5F0A2EE238A6BC\n"
            "      amf: 8000\n"
            AMBR("    ") SLICE,
        /* A session of type Unstructured, which the UDR and HSS do not
         * support */
        "subscriber:\n  - supi: 999700000000001\n" SECURITY AMBR("    ")
            "    slice:\n"
            "      - sst: 1\n"
            "        default_indicator: true\n"
            "        session:\n"
            "          - name: internet\n"
            "            type: 4\n"
            AMBR("            ")
            "            qos: { index: 9, arp: { priority_level: 8,\n"
            "                pre_emption_vulnerability: 1,\n"
            "                pre_emption_capability: 1 } }\n",
        /* A 5QI/QCI that is not supported */
        "subscriber:\n  - supi: 999700000000001\n" SECURITY AMBR("    ")
            "    slice:\n"
            "      - sst: 1\n"
            "        default_indicator: true\n"
            "        session:\n"
            "          - name: internet\n"
            "            type: 3\n"
            AMBR("            ")
            "            qos: { index: 10, arp: { priority_level: 8,\n"
            "                pre_emption_vulnerability: 1,\n"
            "                pre_emption_capability: 1 } }\n",
        /* An SQN of 49 bits */
        "subscriber:\n  - supi: 999700000000001\n"
            "    security:\n"
            "      k: 465B5CE8B199B49FAA5F0A2EE238A6BC\n"
            "      opc: E8ED289DEBA952E4283B54E88E6183CA\n"
            "      amf: 8000\n"
            "      sqn: 281474976710656\n"
            AMBR("    ") SLICE,
        /* No default slice, and a slice without a session */
        "subscriber:\n  - supi: 999700000000001\n" SECURITY AMBR("    ")
            "    slice:\n"
            "      - sst: 1\n"
            "        session:\n"
            SESSION("internet"),
        "subscriber:\n  - supi: 999700000000001\n" SECURITY AMBR("    ")
            "    slice:\n"
            "      - { sst: 1, default_indicator: true, session: [] }\n",
        /* A short IPv4 address, an IPv6 address as ipv4, and a value that is
         * not a boolean */
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            ue: { ipv4: \"10.45\" }\n",
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            ue: { ipv4: \"2001:db8:cafe::5\" }\n",
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            lbo_roaming_allowed: maybe\n",
        /* A PCC rule without qos, one with an invalid flow direction, and a
         * framed route without a prefix length */
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            pcc_rule: [ { flow: [] } ]\n",
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            pcc_rule:\n"
            PCC_RULE("1")
            "                flow: [ { direction: 0, description: any } ]\n",
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "            ipv4_framed_routes: [ 10.45.33.0 ]\n",
        /* A service point trigger with two conditions */
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "    ifc:\n"
            "      - priority: 0\n"
            "        trigger_point:\n"
            "          condition_type_cnf: 0\n"
            "          spt: [ { method: INVITE, session_case: 0 } ]\n"
            "        application_server: { server_name: as.example.org }\n",
        /* Three MSISDNs, one more than OGS_MAX_NUM_OF_MSISDN */
        "subscriber:\n" SUBSCRIBER("999700000000001")
            "    msisdn: [ 1, 2, 3 ]\n",
    };
    unsigned int i;

    suite = ADD_SUITE(suite)

    abts_run_test(suite, subscriber_data_test, NULL);
    abts_run_test(suite, session_data_test, NULL);
    abts_run_test(suite, ims_data_test, NULL);
    abts_run_test(suite, not_found_test, NULL);
    abts_run_test(suite, hidden_document_test, NULL);
    abts_run_test(suite, runtime_update_test, NULL);
    for (i = 0; i < OGS_ARRAY_SIZE(invalid_subscribers); i++)
        abts_run_test(suite,
                invalid_subscriber_test, (void *)invalid_subscribers[i]);

    return suite;
}
