/*
 * Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>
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

#include "ogs-gtp.h"
#include "ogs-nas-eps.h"
#include "core/abts.h"

static void gtp1_imsi_test(abts_case *tc, void *data)
{
    uint8_t buf[] = { 0x00, 0x01, 0x01, 0x21, 0x43, 0x65, 0x87, 0xf9 };
    ogs_tlv_octet_t imsi;
    char bcd[OGS_MAX_IMSI_BCD_LEN+1];
    int len = 0;
    int id = ogs_log_get_domain_id("gtp");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    memset(&imsi, 0, sizeof(imsi));
    imsi.data = buf;
    imsi.len = sizeof(buf);

    /* 15, 14 and 13 digits */
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    ABTS_STR_EQUAL(tc, "001010123456789", bcd);
    ABTS_INT_EQUAL(tc, 8, len);
    buf[7] = 0xff;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    ABTS_STR_EQUAL(tc, "00101012345678", bcd);
    ABTS_INT_EQUAL(tc, 7, len);
    buf[6] = 0xf7;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    ABTS_STR_EQUAL(tc, "0010101234567", bcd);
    ABTS_INT_EQUAL(tc, 7, len);

    /* Suppress only the errors deliberately triggered by this test. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);

    /* Digits after the padding, wrong length, and padding only */
    buf[6] = 0xff;
    buf[7] = 0xf9;
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    imsi.len = sizeof(buf) - 1;
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    imsi.len = sizeof(buf);
    memset(buf, 0xff, sizeof(buf));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp1_parse_imsi(&imsi, bcd, &len));
    ogs_log_set_domain_level(id, level);

    /* Unchanged by the failures */
    ABTS_STR_EQUAL(tc, "0010101234567", bcd);
    ABTS_INT_EQUAL(tc, 7, len);
}

static void gtp1_pdp_context_qos_test(abts_case *tc, void *data)
{
    ogs_gtp1_pdp_context_decoded_t dec;
    ogs_gtp1_tlv_pdp_context_t octet;
    uint8_t buf[1024];
    int rv, i, pos;

    memset(&dec, 0, sizeof(dec));
    memset(&octet, 0, sizeof(octet));
    dec.pdp_type_num[0] = OGS_PDU_SESSION_TYPE_IPV4;
    dec.pdp_address[0].ipv4 = 1;
    ogs_cpystrn(dec.apn, "internet", sizeof(dec.apn));
    dec.qos_sub.qos_profile.arp = 1;
    dec.qos_req.qos_profile.arp = 2;
    dec.qos_neg.qos_profile.arp = 3;

    rv = ogs_gtp1_build_pdp_context(&octet, &dec, buf, sizeof(buf));
    ABTS_INT_EQUAL(tc, OGS_OK, rv);
    if (rv != OGS_OK)
        return;

    /* NSAPI and SAPI precede the three length-prefixed QoS profiles.
     * Each profile starts with its own Allocation/Retention Priority. */
    pos = 2;
    for (i = 1; i <= 3; i++) {
        ABTS_INT_EQUAL(tc, i, buf[pos + 1]);
        pos += 1 + buf[pos];
    }
}

static void gtp_message_test1(abts_case *tc, void *data)
{
    int rv;
    /* Create Session Request */
    const char *_payload =
        "0100080055153011 340010f44c000600 9471527600414b00 0800536120009178"
        "840056000d001855 f501102255f50100 019d015300030055 f501520001000657"
        "0009008a80000084 0a32360a57000901 87000000000a3236 254700220005766f"
        "6c7465036e673204 6d6e6574066d6e63 303130066d636335 3535046770727380"
        "000100fc63000100 014f000500010000 00007f0001000048 000800000003e800"
        "0007d04e001a0080 8021100100001081 0600000000830600 000000000d00000a"
        "005d001f00490001 0005500016004505 0000000000000000 0000000000000000"
        "0000000072000200 40005f0002005400";
    char *_value = NULL;
    char hexbuf[OGS_HUGE_LEN];

    ogs_gtp2_create_session_request_t req;
    ogs_gtp2_uli_t uli;
    char ulibuf[OGS_GTP2_MAX_ULI_LEN];
    ogs_plmn_id_t serving_network;
    char apnbuf[34];
    ogs_gtp2_f_teid_t s11, s5;
    ogs_paa_t paa;
    ogs_gtp2_ambr_t ambr;
    ogs_pco_t pco;
    unsigned char pcobuf[OGS_MAX_PCO_LEN];
    ogs_gtp2_bearer_qos_t bearer_qos;
    char bearer_qos_buf[GTP2_BEARER_QOS_LEN];
    ogs_gtp2_ue_timezone_t ue_timezone;
    int size = 0;

    ogs_pkbuf_t *pkbuf = NULL;
    ogs_sockaddr_t sa;

    memset(&req, 0, sizeof(ogs_gtp2_create_session_request_t));

    req.imsi.presence = 1;
    req.imsi.data = (uint8_t *)"\x55\x15\x30\x11\x34\x00\x10\xf4";
    req.imsi.len = 8;

    req.msisdn.presence = 1;
    req.msisdn.data = (uint8_t *)"\x94\x71\x52\x76\x00\x41";
    req.msisdn.len = 6;

    req.me_identity.presence = 1;
    req.me_identity.data = (uint8_t *)"\x53\x61\x20\x00\x91\x78\x84\x00";
    req.me_identity.len = 8;

    memset(&uli, 0, sizeof(ogs_gtp2_uli_t));
    uli.flags.e_cgi = 1;
    uli.flags.tai = 1;
    ogs_plmn_id_build(&uli.tai.nas_plmn_id, 555, 10, 2);
    uli.tai.tac = 4130;
    ogs_plmn_id_build(&uli.e_cgi.nas_plmn_id, 555, 10, 2);
    uli.e_cgi.cell_id = 105729;
    req.user_location_information.presence = 1;
    size = ogs_gtp2_build_uli(&req.user_location_information, &uli,
            ulibuf, OGS_GTP2_MAX_ULI_LEN);
    ABTS_INT_EQUAL(tc, 13, req.user_location_information.len);

    req.serving_network.presence = 1;
    req.serving_network.data = ogs_plmn_id_build(&serving_network, 555, 10, 2);
    req.serving_network.len = sizeof(serving_network);

    req.rat_type.presence = 1;
    req.rat_type.u8 = OGS_GTP2_RAT_TYPE_EUTRAN;

    memset(&s11, 0, sizeof(ogs_gtp2_f_teid_t));
    s11.ipv4 = 1;
    s11.interface_type = OGS_GTP2_F_TEID_S11_MME_GTP_C;
    s11.teid = htonl(0x80000084);
    ogs_inet_pton(AF_INET, "10.50.54.10", &sa);
    s11.addr = sa.sin.sin_addr.s_addr;
    req.sender_f_teid_for_control_plane.presence = 1;
    req.sender_f_teid_for_control_plane.data = &s11;
    req.sender_f_teid_for_control_plane.len = OGS_GTP2_F_TEID_IPV4_LEN;

    memset(&s5, 0, sizeof(ogs_gtp2_f_teid_t));
    s5.ipv4 = 1;
    s5.interface_type = OGS_GTP2_F_TEID_S5_S8_PGW_GTP_C;
    ogs_inet_pton(AF_INET, "10.50.54.37", &sa);
    s5.addr = sa.sin.sin_addr.s_addr;
    req.pgw_s5_s8_address_for_control_plane_or_pmip.presence = 1;
    req.pgw_s5_s8_address_for_control_plane_or_pmip.data = &s5;
    req.pgw_s5_s8_address_for_control_plane_or_pmip.len =
        OGS_GTP2_F_TEID_IPV4_LEN;

    _value = (char*)"05766f6c7465036e 6732046d6e657406 6d6e63303130066d 6363353535046770 7273";
    req.access_point_name.presence = 1;
    req.access_point_name.data =
        ogs_hex_from_string(_value, apnbuf, sizeof(apnbuf));
    req.access_point_name.len = sizeof(apnbuf);

    req.selection_mode.presence = 1;
    req.selection_mode.u8 =
        OGS_GTP2_SELECTION_MODE_MS_OR_NETWORK_PROVIDED_APN | 0xfc;

    req.pdn_type.presence = 1;
    req.pdn_type.u8 = OGS_PDU_SESSION_TYPE_IPV4;

    memset(&paa, 0, sizeof(ogs_paa_t));
    paa.session_type = OGS_PDU_SESSION_TYPE_IPV4;
    req.pdn_address_allocation.presence = 1;
    req.pdn_address_allocation.data = &paa;
    req.pdn_address_allocation.len = OGS_PAA_IPV4_LEN;

    req.maximum_apn_restriction.presence = 1;
    req.maximum_apn_restriction.u8 = OGS_GTP2_APN_NO_RESTRICTION;

    memset(&ambr, 0, sizeof(ogs_gtp2_ambr_t));
    ambr.uplink = htonl(1000);
    ambr.downlink = htonl(2000);
    req.aggregate_maximum_bit_rate.presence = 1;
    req.aggregate_maximum_bit_rate.data = &ambr;
    req.aggregate_maximum_bit_rate.len = sizeof(ambr);

    memset(&pco, 0, sizeof(ogs_pco_t));
    pco.ext = 1;
    pco.configuration_protocol =
        OGS_PCO_PPP_FOR_USE_WITH_IP_PDP_TYPE_OR_IP_PDN_TYPE;
    pco.num_of_id = 3;
    pco.ids[0].id = OGS_PCO_ID_INTERNET_PROTOCOL_CONTROL_PROTOCOL;
    pco.ids[0].data = (uint8_t *)"\x01\x00\x00\x10\x81\x06\x00\x00\x00\x00\x83\x06\x00\x00\x00\x00";
    pco.ids[0].len = 16;
    pco.ids[1].id = OGS_PCO_ID_DNS_SERVER_IPV4_ADDRESS_REQUEST;
    pco.ids[1].len = 0;
    pco.ids[2].id = OGS_PCO_ID_IP_ADDRESS_ALLOCATION_VIA_NAS_SIGNALLING;
    pco.ids[2].len = 0;

    rv = ogs_pco_build(pcobuf, OGS_MAX_PCO_LEN, &pco);
    ogs_assert(rv > 0);
    req.protocol_configuration_options.presence = 1;
    req.protocol_configuration_options.data = &pcobuf;
    req.protocol_configuration_options.len = rv;

    req.bearer_contexts_to_be_created[0].presence = 1;
    req.bearer_contexts_to_be_created[0].eps_bearer_id.presence = 1;
    req.bearer_contexts_to_be_created[0].eps_bearer_id.u8 = 5;

    memset(&bearer_qos, 0, sizeof(bearer_qos));
    bearer_qos.pre_emption_vulnerability = 1;
    bearer_qos.priority_level = 1;
    bearer_qos.pre_emption_capability = 1;
    bearer_qos.qci = 5;
    req.bearer_contexts_to_be_created[0].bearer_level_qos.presence = 1;
    size = ogs_gtp2_build_bearer_qos(
            &req.bearer_contexts_to_be_created[0].bearer_level_qos,
            &bearer_qos, bearer_qos_buf, GTP2_BEARER_QOS_LEN);

    memset(&ue_timezone, 0, sizeof(ue_timezone));
    ue_timezone.timezone = 0x40;
    ue_timezone.daylight_saving_time =
        OGS_GTP2_UE_TIME_ZONE_NO_ADJUSTMENT_FOR_DAYLIGHT_SAVING_TIME;
    req.ue_time_zone.presence = 1;
    req.ue_time_zone.data = &ue_timezone;
    req.ue_time_zone.len = sizeof(ue_timezone);

    req.charging_characteristics.presence = 1;
    req.charging_characteristics.data = (uint8_t *)"\x54\x00";
    req.charging_characteristics.len = 2;

    pkbuf = ogs_tlv_build_msg(&ogs_gtp2_tlv_desc_create_session_request,
            &req, OGS_TLV_MODE_T1_L2_I1);
    ABTS_PTR_NOTNULL(tc, pkbuf);

    ABTS_TRUE(tc, memcmp(pkbuf->data, ogs_hex_from_string(
                    _payload, hexbuf, sizeof(hexbuf)), pkbuf->len) == 0);

    memset(&req, 0, sizeof(req));
    rv = ogs_tlv_parse_msg(&req, &ogs_gtp2_tlv_desc_create_session_request,
            pkbuf, OGS_TLV_MODE_T1_L2_I1);
    ABTS_INT_EQUAL(tc, OGS_OK, rv);

    ABTS_INT_EQUAL(tc, 1, req.imsi.presence);
    ABTS_INT_EQUAL(tc, 8, req.imsi.len);
    _value = (char*)"55153011 340010f4";
    ABTS_TRUE(tc, memcmp(ogs_hex_from_string(_value, hexbuf, sizeof(hexbuf)),
                req.imsi.data, req.imsi.len) == 0);

    ABTS_INT_EQUAL(tc, 1, req.msisdn.presence);
    ABTS_INT_EQUAL(tc, 6, req.msisdn.len);
    _value = (char*)"94715276 0041";
    ABTS_TRUE(tc, memcmp(ogs_hex_from_string(_value, hexbuf, sizeof(hexbuf)),
                req.msisdn.data, req.msisdn.len) == 0);

    ABTS_INT_EQUAL(tc, 1, req.me_identity.presence);
    ABTS_INT_EQUAL(tc, 8, req.me_identity.len);
    _value = (char*)"53612000 91788400";
    ABTS_TRUE(tc, memcmp(ogs_hex_from_string(_value, hexbuf, sizeof(hexbuf)),
        req.me_identity.data, req.me_identity.len) == 0);

    ABTS_INT_EQUAL(tc, 1, req.user_location_information.presence);
    size = ogs_gtp2_parse_uli(&uli, &req.user_location_information);
    ABTS_INT_EQUAL(tc, 13, size);
    ABTS_INT_EQUAL(tc, 0, uli.flags.lai);
    ABTS_INT_EQUAL(tc, 1, uli.flags.e_cgi);
    ABTS_INT_EQUAL(tc, 105729, uli.e_cgi.cell_id);
    ABTS_INT_EQUAL(tc, 1, uli.flags.tai);
    ABTS_INT_EQUAL(tc, 4130, uli.tai.tac);
    ABTS_INT_EQUAL(tc, 0, uli.flags.rai);
    ABTS_INT_EQUAL(tc, 0, uli.flags.sai);
    ABTS_INT_EQUAL(tc, 0, uli.flags.cgi);

    ABTS_INT_EQUAL(tc, 1, req.serving_network.presence);
    ABTS_INT_EQUAL(tc, 1, req.rat_type.presence);
    ABTS_INT_EQUAL(tc, 0, req.indication_flags.presence);
    ABTS_INT_EQUAL(tc, 1, req.sender_f_teid_for_control_plane.presence);
    ABTS_INT_EQUAL(tc, 1, req.pgw_s5_s8_address_for_control_plane_or_pmip.
            presence);
    ABTS_INT_EQUAL(tc, 1, req.access_point_name.presence);
    ABTS_INT_EQUAL(tc, 1, req.selection_mode.presence);
    ABTS_INT_EQUAL(tc, 1, req.pdn_type.presence);
    ABTS_INT_EQUAL(tc, 1, req.pdn_address_allocation.presence);
    ABTS_INT_EQUAL(tc, 1, req.maximum_apn_restriction.presence);
    ABTS_INT_EQUAL(tc, 1, req.aggregate_maximum_bit_rate.presence);
    ABTS_INT_EQUAL(tc, 0, req.linked_eps_bearer_id.presence);
    ABTS_INT_EQUAL(tc, 0, req.trusted_wlan_mode_indication.presence);
    ABTS_INT_EQUAL(tc, 1, req.protocol_configuration_options.presence);
    size = ogs_pco_parse(&pco, req.protocol_configuration_options.data,
                        req.protocol_configuration_options.len);
    ABTS_INT_EQUAL(tc, 26, size);
    ABTS_INT_EQUAL(tc, 1, pco.ext);
    ABTS_INT_EQUAL(tc, 0, pco.configuration_protocol);
    ABTS_INT_EQUAL(tc, 3, pco.num_of_id);
    ABTS_INT_EQUAL(tc,
        OGS_PCO_ID_INTERNET_PROTOCOL_CONTROL_PROTOCOL,
        pco.ids[0].id);
    ABTS_INT_EQUAL(tc, 16, pco.ids[0].len);
    ABTS_TRUE(tc, memcmp(
        "\x01\x00\x00\x10\x81\x06\x00\x00\x00\x00\x83\x06\x00\x00\x00\x00",
        pco.ids[0].data, pco.ids[0].len) == 0);
    ABTS_INT_EQUAL(tc,
        OGS_PCO_ID_DNS_SERVER_IPV4_ADDRESS_REQUEST,
        pco.ids[1].id);
    ABTS_INT_EQUAL(tc, 0, pco.ids[1].len);
    ABTS_INT_EQUAL(tc,
        OGS_PCO_ID_IP_ADDRESS_ALLOCATION_VIA_NAS_SIGNALLING,
        pco.ids[2].id);
    ABTS_INT_EQUAL(tc, 0, pco.ids[2].len);
    ABTS_INT_EQUAL(tc, 1, req.bearer_contexts_to_be_created[0].presence);
    ABTS_INT_EQUAL(tc, 0, req.bearer_contexts_to_be_created[1].presence);
    ABTS_INT_EQUAL(tc, 1, req.
                bearer_contexts_to_be_created[0].eps_bearer_id.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[1].eps_bearer_id.presence);
    ABTS_INT_EQUAL(tc, 0x05,
            req.bearer_contexts_to_be_created[0].eps_bearer_id.u8);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].tft.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].s1_u_enodeb_f_teid.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].s2b_u_epdg_f_teid_5.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].s2a_u_twan_f_teid_6.presence);
    ABTS_INT_EQUAL(tc, 1, req.
                bearer_contexts_to_be_created[0].bearer_level_qos.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[1].bearer_level_qos.presence);
    ABTS_INT_EQUAL(tc, 22,
            req.bearer_contexts_to_be_created[0].bearer_level_qos.len);
    size = ogs_gtp2_parse_bearer_qos(&bearer_qos,
            &req.bearer_contexts_to_be_created[0].bearer_level_qos);
    ABTS_INT_EQUAL(tc, 22, size);
    ABTS_INT_EQUAL(tc, 1, bearer_qos.pre_emption_vulnerability);
    ABTS_INT_EQUAL(tc, 1, bearer_qos.priority_level);
    ABTS_INT_EQUAL(tc, 1, bearer_qos.pre_emption_capability);
    ABTS_INT_EQUAL(tc, 5, bearer_qos.qci);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].s11_u_mme_f_teid.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].cause.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].transaction_identifier.presence);
    ABTS_INT_EQUAL(tc, 0, req.
                bearer_contexts_to_be_created[0].packet_flow_id.presence);
    ABTS_INT_EQUAL(tc, 0, req.bearer_contexts_to_be_removed.presence);
    ABTS_INT_EQUAL(tc, 0, req.recovery.presence);
    ABTS_INT_EQUAL(tc, 0, req.mme_fq_csid.presence);
    ABTS_INT_EQUAL(tc, 0, req.sgw_fq_csid.presence);
    ABTS_INT_EQUAL(tc, 0, req.epdg_fq_csid.presence);
    ABTS_INT_EQUAL(tc, 0, req.twan_fq_csid.presence);
    ABTS_INT_EQUAL(tc, 1, req.ue_time_zone.presence);
    ABTS_INT_EQUAL(tc, 0, req.user_csg_information.presence);
    ABTS_INT_EQUAL(tc, 1, req.charging_characteristics.presence);
    ABTS_INT_EQUAL(tc, 0, req.mme_s4_sgsn_ldn.presence);
    ABTS_INT_EQUAL(tc, 0, req.sgw_ldn.presence);
    ABTS_INT_EQUAL(tc, 0, req.epdg_ldn.presence);
    ABTS_INT_EQUAL(tc, 0, req.mo_exception_data_counter.presence);
    ABTS_INT_EQUAL(tc, 0, req.ue_tcp_port.presence);

    ogs_pkbuf_free(pkbuf);
}

/* 7.7.28 MM Context: header up to and including the DRX parameter,
 * Security Mode = UMTS keys and quintuplets with no vector. */
static unsigned int mm_context_head(uint8_t *ie)
{
    unsigned int i, n = 0;

    ie[n++] = 0xc0; /* GUPII=1, UGIPAI=1, protection algo=0, KSI=0 */
    ie[n++] = 0x87; /* Security Mode=2, No of Vectors=0, Used Cipher=7 */
    for (i = 0; i < 16; i++)
        ie[n++] = 0x11; /* CK */
    for (i = 0; i < 16; i++)
        ie[n++] = 0x22; /* IK */
    ie[n++] = 0x00;
    ie[n++] = 0x00; /* Quintuplet Length */
    ie[n++] = 0x00;
    ie[n++] = 0x00; /* DRX parameter */

    return n;
}

static void gtp1_mm_context_test(abts_case *tc, void *data)
{
    ogs_gtp1_mm_context_decoded_t dec, redec;
    ogs_gtp1_tlv_mm_context_t mm_context;
    ogs_tlv_octet_t octet;
    uint8_t ie[1024];
    uint8_t buf[512];
    unsigned int i, n;
    int id = ogs_log_get_domain_id("gtp");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    /* MS Network Capability longer than the decoded buffer is rejected. */
    n = mm_context_head(ie);
    ie[n++] = sizeof(dec.ms_network_capability) + 1;
    for (i = 0; i < sizeof(dec.ms_network_capability) + 1; i++)
        ie[n++] = 0x41;
    /* Container Length */
    ie[n++] = 0x00;
    ie[n++] = 0x00;
    ie[n++] = 0x00; /* Length of Access Restriction Data */
    octet.data = ie;
    octet.len = n;
    /* Keep expected errors quiet unless debug/trace logging is requested. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp1_parse_mm_context(&dec, &octet));

    /* IMEISV longer than the decoded buffer is rejected. */
    n = mm_context_head(ie);
    ie[n++] = 0x03; /* MS Network Capability Length */
    ie[n++] = 0xe5;
    ie[n++] = 0xe0;
    ie[n++] = 0x00;
    /* Container Length */
    ie[n++] = 0x00;
    ie[n++] = 2 + sizeof(dec.imeisv) + 1;
    ie[n++] = 0x23; /* Mobile Identity IMEISV */
    ie[n++] = sizeof(dec.imeisv) + 1;
    for (i = 0; i < sizeof(dec.imeisv) + 1; i++)
        ie[n++] = 0x5a;
    ie[n++] = 0x00; /* Length of Access Restriction Data */
    octet.data = ie;
    octet.len = n;
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp1_parse_mm_context(&dec, &octet));
    ogs_log_set_domain_level(id, level);

    /* The largest MS Network Capability and IMEISV a peer may send survive
     * a parse/build round trip unchanged. */
    n = mm_context_head(ie);
    ie[n++] = sizeof(dec.ms_network_capability);
    for (i = 0; i < sizeof(dec.ms_network_capability); i++)
        ie[n++] = 0xa0 + i;
    /* Container Length */
    ie[n++] = 0x00;
    ie[n++] = 2 + sizeof(ogs_nas_mobile_identity_imeisv_t);
    ie[n++] = 0x23; /* Mobile Identity IMEISV */
    ie[n++] = sizeof(ogs_nas_mobile_identity_imeisv_t);
    for (i = 0; i < sizeof(ogs_nas_mobile_identity_imeisv_t); i++)
        ie[n++] = 0x30 + i;
    ie[n++] = 0x00; /* Length of Access Restriction Data */
    octet.data = ie;
    octet.len = n;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp1_parse_mm_context(&dec, &octet));
    ABTS_INT_EQUAL(tc, sizeof(dec.ms_network_capability),
            dec.ms_network_capability_len);
    ABTS_INT_EQUAL(tc, sizeof(ogs_nas_mobile_identity_imeisv_t),
            dec.imeisv_len);
    for (i = 0; i < sizeof(dec.ms_network_capability); i++)
        ABTS_INT_EQUAL(tc, 0xa0 + i, dec.ms_network_capability[i]);
    for (i = 0; i < sizeof(ogs_nas_mobile_identity_imeisv_t); i++)
        ABTS_INT_EQUAL(tc, 0x30 + i, dec.imeisv[i]);

    memset(&mm_context, 0, sizeof(mm_context));
    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_gtp1_build_mm_context(&mm_context, &dec, buf, sizeof(buf)));
    ABTS_INT_EQUAL(tc, n, mm_context.len);

    octet.data = mm_context.data;
    octet.len = mm_context.len;
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp1_parse_mm_context(&redec, &octet));
    ABTS_INT_EQUAL(tc, 0, memcmp(redec.ms_network_capability,
            dec.ms_network_capability, dec.ms_network_capability_len));
    ABTS_INT_EQUAL(tc, 0,
            memcmp(redec.imeisv, dec.imeisv, dec.imeisv_len));
}

static void gtp2_tft_ipv6_prefix_length_test(abts_case *tc, void *data)
{
    ogs_gtp2_tft_t tft;
    ogs_tlv_octet_t octet;
    uint8_t ie[64];
    unsigned int i, n = 0;
    int id = ogs_log_get_domain_id("gtp");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    /* Create new TFT, one bi-directional packet filter whose only
     * component is an IPv6 remote address/prefix length. */
    ie[n++] = (OGS_GTP2_TFT_CODE_CREATE_NEW_TFT << 5) | 1;
    ie[n++] = (OGS_FLOW_BIDIRECTIONAL << 4) | 0;
    ie[n++] = 0x00; /* Precedence */
    ie[n++] = 1 + OGS_IPV6_LEN + 1; /* Length of packet filter contents */
    ie[n++] = OGS_PACKET_FILTER_IPV6_REMOTE_ADDRESS_PREFIX_LENGTH_TYPE;
    for (i = 0; i < OGS_IPV6_LEN; i++)
        ie[n++] = 0x20 + i;
    ie[n++] = OGS_IPV6_128_PREFIX_LEN + 1;
    octet.data = ie;
    octet.len = n;

    /* A prefix length above 128 is rejected. */
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_TRUE(tc, ogs_gtp2_parse_tft(&tft, &octet) != n);
    ogs_log_set_domain_level(id, level);

    /* The largest valid prefix length is still accepted. */
    ie[n-1] = OGS_IPV6_128_PREFIX_LEN;
    ABTS_INT_EQUAL(tc, n, ogs_gtp2_parse_tft(&tft, &octet));
    ABTS_INT_EQUAL(tc, OGS_IPV6_128_PREFIX_LEN,
            tft.pf[0].content.component[0].ipv6.prefixlen);
}

static void gtp2_f_teid_length_test(abts_case *tc, void *data)
{
    ogs_gtp2_f_teid_t f_teid;
    ogs_tlv_octet_t octet;
    ogs_ip_t ip;
    int i, len = 0;
    int id = ogs_log_get_domain_id("gtp");
    ogs_log_level_e level = ogs_log_get_domain_level(id);

    for (i = 0; i < 3; i++) {
        memset(&ip, 0, sizeof(ip));
        ip.ipv4 = (i != 1);
        ip.ipv6 = (i != 0);
        ip.addr = htobe32(0x0a000001);
        ip.addr6[0] = 0x20;

        memset(&f_teid, 0, sizeof(f_teid));
        f_teid.interface_type = OGS_GTP2_F_TEID_S5_S8_SGW_GTP_C;
        f_teid.teid = htobe32(0x11223344);
        ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp2_ip_to_f_teid(&ip, &f_teid, &len));

        memset(&octet, 0, sizeof(octet));
        octet.presence = 1;
        octet.data = &f_teid;

        /* Flags, TEID and every announced address are present */
        octet.len = len;
        ABTS_INT_EQUAL(tc, OGS_OK, ogs_gtp2_f_teid_check(&octet));

        if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
            ogs_log_set_domain_level(id, OGS_LOG_FATAL);

        /* The IE ends inside the last address, the TEID or the flags */
        octet.len = len - 1;
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp2_f_teid_check(&octet));
        octet.len = OGS_GTP2_F_TEID_HDR_LEN;
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp2_f_teid_check(&octet));
        octet.len = 1;
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp2_f_teid_check(&octet));
        octet.len = 0;
        ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp2_f_teid_check(&octet));

        ogs_log_set_domain_level(id, level);
    }

    /* Neither the V4 nor the V6 flag is set */
    f_teid.ipv4 = 0;
    f_teid.ipv6 = 0;
    octet.len = OGS_GTP2_F_TEID_IPV4V6_LEN;
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_gtp2_f_teid_check(&octet));
    ogs_log_set_domain_level(id, level);
}

/* Parse the IEs of a Create Session Response. The caller frees the result. */
static ogs_pkbuf_t *parse_create_session_response(abts_case *tc,
        ogs_gtp2_create_session_response_t *rsp, const uint8_t *data, int len)
{
    ogs_pkbuf_t *pkbuf = NULL;

    pkbuf = ogs_pkbuf_alloc(NULL, len);
    ogs_assert(pkbuf);
    ogs_pkbuf_put_data(pkbuf, data, len);

    memset(rsp, 0, sizeof(*rsp));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_tlv_parse_msg(rsp,
                &ogs_gtp2_tlv_desc_create_session_response, pkbuf,
                OGS_TLV_MODE_T1_L2_I1));

    return pkbuf;
}

/*
 * A Cause needs at least the cause value and the flags octet
 * (TS 29.274 Figure 8.4-1). The parser leaves a shorter one absent.
 *
 * IE types: Cause (0x02), EPS Bearer ID (0x49), Bearer Context (0x5d)
 */
static void gtp2_cause_length_test(abts_case *tc, void *data)
{
    /* The octet after the empty Cause belongs to the next IE. */
    const uint8_t empty[] = {
        0x02, 0x00, 0x00, 0x00,
        0x5d, 0x00, 0x05, 0x00,
            0x49, 0x00, 0x01, 0x00, 0x05,
    };
    const uint8_t one_octet[] = {
        0x02, 0x00, 0x01, 0x00, 0x10,
    };
    const uint8_t two_octets[] = {
        0x02, 0x00, 0x02, 0x00, 0x10, 0x00,
    };
    /* Rejected, with the type and instance of the offending IE */
    const uint8_t six_octets[] = {
        0x02, 0x00, 0x06, 0x00, 0x46, 0x00, 0x57, 0x00, 0x00, 0x00,
    };
    /* Only the first of repeated IEs counts, even if it is too short. */
    const uint8_t repeated[] = {
        0x02, 0x00, 0x01, 0x00, 0x10,
        0x02, 0x00, 0x02, 0x00, 0x10, 0x00,
    };
    /* The session Cause is valid, the Bearer Cause is too short. */
    const uint8_t short_bearer_cause[] = {
        0x02, 0x00, 0x02, 0x00, 0x10, 0x00,
        0x5d, 0x00, 0x0a, 0x00,
            0x02, 0x00, 0x01, 0x00, 0x49,
            0x49, 0x00, 0x01, 0x00, 0x05,
    };
    ogs_gtp2_create_session_response_t rsp;
    ogs_pkbuf_t *pkbuf = NULL;

    pkbuf = parse_create_session_response(tc, &rsp, empty, sizeof(empty));
    ABTS_INT_EQUAL(tc, 0, rsp.cause.presence);
    ABTS_INT_EQUAL(tc, OGS_GTP2_CAUSE_UNDEFINED_VALUE,
            ogs_gtp2_cause_value(&rsp.cause));
    /* The IE after the short one is still parsed. */
    ABTS_INT_EQUAL(tc, 1, rsp.bearer_contexts_created[0].presence);
    ABTS_INT_EQUAL(tc, 5, rsp.bearer_contexts_created[0].eps_bearer_id.u8);
    ogs_pkbuf_free(pkbuf);

    pkbuf = parse_create_session_response(
            tc, &rsp, one_octet, sizeof(one_octet));
    ABTS_INT_EQUAL(tc, 0, rsp.cause.presence);
    ogs_pkbuf_free(pkbuf);

    pkbuf = parse_create_session_response(
            tc, &rsp, two_octets, sizeof(two_octets));
    ABTS_INT_EQUAL(tc, 1, rsp.cause.presence);
    ABTS_INT_EQUAL(tc, OGS_GTP2_CAUSE_REQUEST_ACCEPTED,
            ogs_gtp2_cause_value(&rsp.cause));
    ogs_pkbuf_free(pkbuf);

    pkbuf = parse_create_session_response(
            tc, &rsp, six_octets, sizeof(six_octets));
    ABTS_INT_EQUAL(tc, 1, rsp.cause.presence);
    ABTS_INT_EQUAL(tc, OGS_GTP2_CAUSE_MANDATORY_IE_MISSING,
            ogs_gtp2_cause_value(&rsp.cause));
    ogs_pkbuf_free(pkbuf);

    pkbuf = parse_create_session_response(
            tc, &rsp, repeated, sizeof(repeated));
    ABTS_INT_EQUAL(tc, 0, rsp.cause.presence);
    ogs_pkbuf_free(pkbuf);

    pkbuf = parse_create_session_response(
            tc, &rsp, short_bearer_cause, sizeof(short_bearer_cause));
    ABTS_INT_EQUAL(tc, 1, rsp.cause.presence);
    ABTS_INT_EQUAL(tc, 1, rsp.bearer_contexts_created[0].presence);
    ABTS_INT_EQUAL(tc, 0, rsp.bearer_contexts_created[0].cause.presence);
    ABTS_INT_EQUAL(tc, 5, rsp.bearer_contexts_created[0].eps_bearer_id.u8);
    ogs_pkbuf_free(pkbuf);
}

/*
 * The peer sends a Request from port 50000. Our Response goes back to 50000,
 * but our own Request goes to port 2123 (TS 29.274 4.2.1.1 and 4.2.1.2).
 */
static void gtp2_request_port_test(abts_case *tc, void *data)
{
    uint64_t saved_pool = ogs_runtime()->pool.gtp_node;
    ogs_list_t list;
    ogs_sockaddr_t *addr = NULL;
    ogs_gtp_node_t *source = NULL, *node = NULL;

    ogs_runtime()->pool.gtp_node = 2;
    ogs_gtp_context_init(1);
    ogs_list_init(&list);

    ogs_assert(OGS_OK == ogs_getaddrinfo(
                &addr, AF_INET, "127.0.0.3", 50000, 0));
    source = ogs_gtp_node_add_by_addr(&list, addr);
    ogs_assert(source);

    node = ogs_gtp2_node_for_request(&list, source);
    ABTS_INT_EQUAL(tc, 50000, OGS_PORT(&source->addr));
    ABTS_INT_EQUAL(tc, OGS_GTPV2_C_UDP_PORT, OGS_PORT(&node->addr));
    ABTS_TRUE(tc, ogs_sockaddr_is_equal_addr(&node->addr, addr));

    /* The next Request uses the same node. */
    ABTS_PTR_EQUAL(tc, node, ogs_gtp2_node_for_request(&list, source));

    /* If the peer sends from port 2123, one node is enough. */
    ABTS_PTR_EQUAL(tc, node, ogs_gtp2_node_for_request(&list, node));
    ABTS_INT_EQUAL(tc, 2, ogs_list_count(&list));

    ogs_gtp_node_remove_all(&list);
    ogs_freeaddrinfo(addr);
    ogs_gtp_context_final();
    ogs_runtime()->pool.gtp_node = saved_pool;
}

/* There is no room for the node with port 2123. */
static void gtp2_request_port_pool_full_test(abts_case *tc, void *data)
{
    uint64_t saved_pool = ogs_runtime()->pool.gtp_node;
    ogs_log_level_e level;
    int id;
    ogs_list_t list;
    ogs_sockaddr_t *addr = NULL;
    ogs_gtp_node_t *source = NULL;

    ogs_runtime()->pool.gtp_node = 1;
    ogs_gtp_context_init(1);
    ogs_list_init(&list);

    ogs_assert(OGS_OK == ogs_getaddrinfo(
                &addr, AF_INET, "127.0.0.3", 50000, 0));
    source = ogs_gtp_node_add_by_addr(&list, addr);
    ogs_assert(source);

    /* Suppress only the errors deliberately triggered by this test. */
    id = ogs_log_get_domain_id("gtp");
    level = ogs_log_get_domain_level(id);
    if (level >= OGS_LOG_ERROR && level < OGS_LOG_DEBUG)
        ogs_log_set_domain_level(id, OGS_LOG_FATAL);

    ABTS_PTR_EQUAL(tc, NULL, ogs_gtp2_node_for_request(&list, source));

    ogs_log_set_domain_level(id, level);

    /* The node for our Response is not changed. */
    ABTS_INT_EQUAL(tc, 50000, OGS_PORT(&source->addr));
    ABTS_INT_EQUAL(tc, 1, ogs_list_count(&list));

    ogs_gtp_node_remove_all(&list);
    ogs_freeaddrinfo(addr);
    ogs_gtp_context_final();
    ogs_runtime()->pool.gtp_node = saved_pool;
}

abts_suite *test_gtp_message(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, gtp1_imsi_test, NULL);
    abts_run_test(suite, gtp1_pdp_context_qos_test, NULL);
    abts_run_test(suite, gtp_message_test1, NULL);
    abts_run_test(suite, gtp1_mm_context_test, NULL);
    abts_run_test(suite, gtp2_tft_ipv6_prefix_length_test, NULL);
    abts_run_test(suite, gtp2_f_teid_length_test, NULL);
    abts_run_test(suite, gtp2_cause_length_test, NULL);
    abts_run_test(suite, gtp2_request_port_test, NULL);
    abts_run_test(suite, gtp2_request_port_pool_full_test, NULL);

    return suite;
}
