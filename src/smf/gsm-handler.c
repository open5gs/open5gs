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

#include "gsm-handler.h"
#include "sbi-path.h"
#include "pfcp-path.h"

#include "ipfw/ipfw2.h"

#undef OGS_LOG_DOMAIN
#define OGS_LOG_DOMAIN __gsm_log_domain

#define QOS_FLOW_DESCRIPTION_MIN_LEN 3

uint8_t *gsm_decode_base64(const char *src, int *out_len)
{
    int len, decoded;
    uint8_t *buf = NULL;

    ogs_assert(out_len);

    *out_len = 0;

    if (!src) {
        ogs_error("No base64 data");
        return NULL;
    }

    len = ogs_base64_decoded_size(src);
    if (len <= 0) {
        ogs_error("Invalid base64 data");
        return NULL;
    }

    buf = ogs_calloc(1, len);
    if (!buf) {
        ogs_error("ogs_calloc() failed [%d]", len);
        return NULL;
    }

    decoded = ogs_base64_decode_to_buffer(buf, len, src);
    if (decoded <= 0) {
        ogs_error("Invalid base64 data");
        ogs_free(buf);
        return NULL;
    }
    if (decoded > 0xffff) {
        ogs_error("Base64 data too long [%d]", decoded);
        ogs_free(buf);
        return NULL;
    }

    *out_len = decoded;

    return buf;
}

uint8_t *gsm_decode_qos_flow_description_ie(const char *src, int *len)
{
    int value_len;
    uint8_t *buf = gsm_decode_base64(src, len);

    if (!buf)
        return NULL;

    if (*len < GSM_QOS_FLOW_DESCRIPTION_IE_HEADER_LEN +
                   QOS_FLOW_DESCRIPTION_MIN_LEN ||
        buf[0] != GSM_QOS_FLOW_DESCRIPTION_IEI)
        goto invalid;

    value_len = (buf[1] << 8) | buf[2];
    if (value_len != *len - GSM_QOS_FLOW_DESCRIPTION_IE_HEADER_LEN)
        goto invalid;

    memmove(buf, buf + GSM_QOS_FLOW_DESCRIPTION_IE_HEADER_LEN, value_len);
    *len = value_len;
    return buf;

invalid:
    ogs_free(buf);
    *len = 0;
    return NULL;
}

bool gsm_qos_flow_description_ie_is_valid(const char *src)
{
    int len;
    uint8_t *buf = gsm_decode_qos_flow_description_ie(src, &len);

    if (!buf)
        return false;

    ogs_free(buf);
    return true;
}

int gsm_parse_qos_flow_description_ie(
        ogs_nas_qos_flow_description_t *description, const char *src)
{
    ogs_nas_qos_flow_descriptions_t descriptions;
    ogs_nas_qos_flow_description_t parsed[OGS_NAS_MAX_NUM_OF_QOS_FLOW_DESCRIPTION];
    int len, count;

    descriptions.buffer = gsm_decode_qos_flow_description_ie(src, &len);
    if (!descriptions.buffer)
        return OGS_ERROR;

    descriptions.length = len;
    count = ogs_nas_parse_qos_flow_descriptions(parsed, &descriptions);
    ogs_free(descriptions.buffer);
    if (count != 1)
        return OGS_ERROR;

    *description = parsed[0];
    return OGS_OK;
}

/*
 * Each QoS flow item carries the qosRules for that one flow.
 * ogs_nas_parse_qos_rules() may fill up to OGS_NAS_MAX_NUM_OF_QOS_RULE
 * entries, so parse into a full-size array and return a single rule.
 */
int gsm_parse_qos_rule_ie(ogs_nas_qos_rule_t *rule, const char *src)
{
    ogs_nas_qos_rules_t rules;
    ogs_nas_qos_rule_t parsed[OGS_NAS_MAX_NUM_OF_QOS_RULE];
    int len, count;

    rules.buffer = gsm_decode_base64(src, &len);
    if (!rules.buffer)
        return OGS_ERROR;

    if (len > OGS_NAS_MAX_QOS_RULES_LEN) {
        ogs_free(rules.buffer);
        return OGS_ERROR;
    }

    rules.length = len;
    count = ogs_nas_parse_qos_rules(parsed, &rules);
    ogs_free(rules.buffer);
    if (count != 1)
        return OGS_ERROR;

    *rule = parsed[0];
    return OGS_OK;
}

/*
 * Returns the PDU session type that the UE requested. The IE is optional, so
 * returns SMF_UE_SESSION_TYPE_NOT_REQUESTED if the UE did not request a type.
 */
uint8_t gsm_get_requested_session_type(
        ogs_nas_5gs_pdu_session_establishment_request_t *
            pdu_session_establishment_request)
{
    uint8_t value = 0;

    ogs_assert(pdu_session_establishment_request);

    if (!(pdu_session_establishment_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_PDU_SESSION_TYPE_PRESENT))
        return SMF_UE_SESSION_TYPE_NOT_REQUESTED;

    value = pdu_session_establishment_request->pdu_session_type.value;

    switch (value) {
    case 0:
    case 6:
        /*
         * TS 24.501 Table 9.11.4.11.1: the unused values shall be
         * interpreted as IPv4v6.
         */
        return OGS_PDU_SESSION_TYPE_IPV4V6;
    case 7:
        /*
         * TS 24.501 Table 9.11.4.11.1: 7 is reserved.
         * TS 24.007 11.4.2: an IE with a reserved value is syntactically
         * incorrect.
         * TS 24.501 7.7.1: treat such an optional IE as not present.
         */
        ogs_warn("Ignore the reserved PDU session type [%d]", value);
        return SMF_UE_SESSION_TYPE_NOT_REQUESTED;
    default:
        return value;
    }
}

int gsm_handle_pdu_session_establishment_request(
        smf_sess_t *sess, ogs_sbi_stream_t *stream,
        ogs_nas_5gs_pdu_session_establishment_request_t *
            pdu_session_establishment_request)
{
    ogs_nas_integrity_protection_maximum_data_rate_t *
        integrity_protection_maximum_data_rate =
            &pdu_session_establishment_request->
                integrity_protection_maximum_data_rate;
    ogs_nas_ssc_mode_t *ssc_mode = NULL;
    int r;

    ogs_assert(sess);
    ogs_assert(stream);
    ogs_assert(pdu_session_establishment_request);

    ssc_mode = &pdu_session_establishment_request->ssc_mode;

    switch (integrity_protection_maximum_data_rate->dl) {
    case OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_64KBPS:
        sess->integrity_protection.mbr_dl =
            OpenAPI_max_integrity_protected_data_rate__64_KBPS;
        break;
    case OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_FULL:
        sess->integrity_protection.mbr_dl =
            OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_FULL;
        break;
    default:
        sess->integrity_protection.mbr_dl =
            OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_NULL;
        break;
    }
    switch (integrity_protection_maximum_data_rate->ul) {
    case OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_64KBPS:
        sess->integrity_protection.mbr_ul =
            OpenAPI_max_integrity_protected_data_rate__64_KBPS;
        break;
    case OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_FULL:
        sess->integrity_protection.mbr_ul =
            OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_FULL;
        break;
    default:
        sess->integrity_protection.mbr_ul =
            OGS_NAS_INTEGRITY_PROTECTION_MAXIMUM_DATA_RATE_NULL;
        break;
    }

    sess->ue_session_type =
        gsm_get_requested_session_type(pdu_session_establishment_request);

    if (pdu_session_establishment_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_SSC_MODE_PRESENT)
        sess->ue_ssc_mode = ssc_mode->value;

    if (pdu_session_establishment_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_ESTABLISHMENT_REQUEST_EXTENDED_PROTOCOL_CONFIGURATION_OPTIONS_PRESENT) {
        OGS_NAS_STORE_DATA(&sess->nas.ue_epco,
            &pdu_session_establishment_request->
                extended_protocol_configuration_options);
    }

    r = smf_sbi_discover_and_send(OpenAPI_service_name_nudm_sdm, NULL,
            smf_nudm_sdm_build_get,
            sess, stream, 0, (char *)OGS_SBI_RESOURCE_NAME_SM_DATA);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    return OGS_OK;
}

static int reconfigure_packet_filter(
        smf_pf_t *pf, ogs_nas_qos_rule_t *qos_rule, int i)
{
    int j;

    ogs_assert(pf);
    ogs_assert(qos_rule);

    memset(&pf->ipfw_rule, 0, sizeof(ogs_ipfw_rule_t));
    pf->direction = qos_rule->pf[i].direction;

    /*
     * TS 24.501 9.11.4.13: the packet filter direction is two bits,
     * 00 is reserved, 01 downlink only, 10 uplink only and 11
     * bi-directional.  A reserved value is UE input; store only the
     * three defined values.  smf_bearer_tft_update() has no branch
     * for the reserved value and aborts the SMF on it.
     */
    if (pf->direction != OGS_FLOW_DOWNLINK_ONLY &&
            pf->direction != OGS_FLOW_UPLINK_ONLY &&
            pf->direction != OGS_FLOW_BIDIRECTIONAL) {
        ogs_error("Reserved packet filter direction [%d]", pf->direction);
        return OGS_ERROR;
    }

    for (j = 0; j < qos_rule->pf[i].content.num_of_component; j++) {
        switch(qos_rule->pf[i].content.component[j].type) {
        case OGS_PACKET_FILTER_MATCH_ALL:
            break;
        case OGS_PACKET_FILTER_PROTOCOL_IDENTIFIER_NEXT_HEADER_TYPE:
            pf->ipfw_rule.proto = qos_rule->pf[i].content.component[j].proto;
            break;
        case OGS_PACKET_FILTER_IPV4_REMOTE_ADDRESS_TYPE:
            pf->ipfw_rule.ipv4_dst = 1;
            pf->ipfw_rule.ip.dst.addr[0] =
                qos_rule->pf[i].content.component[j].ipv4.addr;
            pf->ipfw_rule.ip.dst.mask[0] =
                qos_rule->pf[i].content.component[j].ipv4.mask;
            break;
        case OGS_PACKET_FILTER_IPV4_LOCAL_ADDRESS_TYPE:
            pf->ipfw_rule.ipv4_src = 1;
            pf->ipfw_rule.ip.src.addr[0] =
                qos_rule->pf[i].content.component[j].ipv4.addr;
            pf->ipfw_rule.ip.src.mask[0] =
                qos_rule->pf[i].content.component[j].ipv4.mask;
            break;
        case OGS_PACKET_FILTER_IPV6_REMOTE_ADDRESS_TYPE:
            pf->ipfw_rule.ipv6_dst = 1;
            memcpy(pf->ipfw_rule.ip.dst.addr,
                qos_rule->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.dst.addr));
            memcpy(pf->ipfw_rule.ip.dst.mask,
                qos_rule->pf[i].content.component[j].ipv6_mask.mask,
                sizeof(pf->ipfw_rule.ip.dst.mask));
            break;
        case OGS_PACKET_FILTER_IPV6_REMOTE_ADDRESS_PREFIX_LENGTH_TYPE:
            pf->ipfw_rule.ipv6_dst = 1;
            memcpy(pf->ipfw_rule.ip.dst.addr,
                qos_rule->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.dst.addr));
            n2mask((struct in6_addr *)pf->ipfw_rule.ip.dst.mask,
                qos_rule->pf[i].content.component[j].ipv6.prefixlen);
            break;
        case OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_TYPE:
            pf->ipfw_rule.ipv6_src = 1;
            memcpy(pf->ipfw_rule.ip.src.addr,
                qos_rule->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.src.addr));
            memcpy(pf->ipfw_rule.ip.src.mask,
                qos_rule->pf[i].content.component[j].ipv6_mask.mask,
                sizeof(pf->ipfw_rule.ip.src.mask));
            break;
        case OGS_PACKET_FILTER_IPV6_LOCAL_ADDRESS_PREFIX_LENGTH_TYPE:
            pf->ipfw_rule.ipv6_src = 1;
            memcpy(pf->ipfw_rule.ip.src.addr,
                qos_rule->pf[i].content.component[j].ipv6_mask.addr,
                sizeof(pf->ipfw_rule.ip.src.addr));
            n2mask((struct in6_addr *)pf->ipfw_rule.ip.src.mask,
                qos_rule->pf[i].content.component[j].ipv6.prefixlen);
            break;
        case OGS_PACKET_FILTER_SINGLE_LOCAL_PORT_TYPE:
            pf->ipfw_rule.port.src.low = pf->ipfw_rule.port.src.high =
                    qos_rule->pf[i].content.component[j].port.low;
            break;
        case OGS_PACKET_FILTER_SINGLE_REMOTE_PORT_TYPE:
            pf->ipfw_rule.port.dst.low = pf->ipfw_rule.port.dst.high =
                    qos_rule->pf[i].content.component[j].port.low;
            break;
        case OGS_PACKET_FILTER_LOCAL_PORT_RANGE_TYPE:
            pf->ipfw_rule.port.src.low =
                qos_rule->pf[i].content.component[j].port.low;
            pf->ipfw_rule.port.src.high =
                qos_rule->pf[i].content.component[j].port.high;
            break;
        case OGS_PACKET_FILTER_REMOTE_PORT_RANGE_TYPE:
            pf->ipfw_rule.port.dst.low =
                qos_rule->pf[i].content.component[j].port.low;
            pf->ipfw_rule.port.dst.high =
                qos_rule->pf[i].content.component[j].port.high;
            break;
        default:
            ogs_error("Unknown Packet Filter Type(%d)",
                    qos_rule->pf[i].content.component[j].type);
            return OGS_ERROR;
        }
    }

    return j;
}

/*
 * What an accepted PDU Session Modification Request will change.
 *
 * The validate functions fill this in without touching the session. The apply
 * functions change the session afterwards and cannot fail, so a rejected
 * request leaves the session exactly as it was (Issue #5357).
 */
typedef struct qos_modification_s {
    uint64_t pfcp_flags;            /* OGS_PFCP_MODIFY_XXX */
    uint64_t qfi_bitmap;            /* Bit N: the QoS flow with QFI N */
    int num_of_qos_flow;            /* Number of bits set in qfi_bitmap */
} qos_modification_t;

/* Record a change of qos_flow. A QoS flow changed twice is counted once. */
static void qos_modification_add(qos_modification_t *modification,
        smf_bearer_t *qos_flow, uint64_t pfcp_flags)
{
    uint64_t qfi_bit = 0;

    ogs_assert(modification);
    ogs_assert(qos_flow);
    ogs_assert(qos_flow->qfi <= OGS_MAX_QOS_FLOW_ID);

    qfi_bit = (uint64_t)1 << qos_flow->qfi;

    modification->pfcp_flags |= pfcp_flags;
    if (!(modification->qfi_bitmap & qfi_bit)) {
        modification->qfi_bitmap |= qfi_bit;
        modification->num_of_qos_flow++;
    }
}

/*
 * Fill in pf from the packet filter 'i' of qos_rule.
 *
 * On success, pf->flow_description is allocated and owned by pf.
 * On failure, OGS_ERROR is returned and pf->flow_description is NULL.
 *
 * The result depends only on qos_rule. A packet filter that was built once
 * during validation can therefore be built again when it is applied.
 */
static int build_packet_filter(
        smf_pf_t *pf, ogs_nas_qos_rule_t *qos_rule, int i)
{
    ogs_assert(pf);
    ogs_assert(qos_rule);

    pf->flow_description = NULL;

    if (reconfigure_packet_filter(pf, qos_rule, i) <= 0) {
        ogs_error("Invalid packet filter [QRI/QFI:%d index:%d]",
                qos_rule->identifier, i);
        return OGS_ERROR;
    }

/*
 * Refer to lib/ipfw/ogs-ipfw.h
 * Issue #338
 *
 * <DOWNLINK/BI-DIRECTIONAL>
 * TFT : Local <UE_IP> <UE_PORT> REMOTE <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
 *
 * <UPLINK>
 * TFT : Local <UE_IP> <UE_PORT> REMOTE <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 */
    if (pf->direction == OGS_FLOW_DOWNLINK_ONLY)
        ogs_ipfw_rule_swap(&pf->ipfw_rule);

/*
 * Issue #338
 *
 * <DOWNLINK/BI-DIRECTIONAL>
 * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
 * -->
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * PFCP : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 *
 * <UPLINK>
 * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 * -->
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * PFCP : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 */
    if (pf->direction == OGS_FLOW_UPLINK_ONLY) {
        ogs_ipfw_rule_t tmp;
        ogs_ipfw_copy_and_swap(&tmp, &pf->ipfw_rule);
        pf->flow_description = ogs_ipfw_encode_flow_description(&tmp);
    } else {
        pf->flow_description =
            ogs_ipfw_encode_flow_description(&pf->ipfw_rule);
    }

    if (!pf->flow_description) {
        ogs_error("Cannot encode packet filter "
                "[QRI/QFI:%d index:%d pf-direction:%d]",
                qos_rule->identifier, i, pf->direction);
        return OGS_ERROR;
    }

    return OGS_OK;
}

#define qos_flow_find_or_add(list, node, member)        \
    do {                                                \
        smf_bearer_t *iter = NULL;                      \
        bool found = false;                             \
                                                        \
        ogs_assert(node);                               \
                                                        \
        ogs_list_for_each_entry(list, iter, member) {   \
            if (iter->qfi == node->qfi) {               \
                found = true;                           \
                break;                                  \
            }                                           \
        }                                               \
        if (found == false) {                           \
            ogs_list_add(list, &node->member);          \
        }                                               \
    } while(0);

/*
 * Return how many packet filters qos_flow will have after the first
 * num_of_rule entries of qos_rule[] have been applied. Nothing is changed.
 *
 * One request can carry several rules for the same QoS flow. For example,
 * a flow with 10 packet filters accepts a rule that adds 5, but a second rule
 * in the same request that adds 1 more exceeds the limit of 15.
 *
 * The SMF assigns the identifier of a new packet filter, so the UE cannot
 * know it yet. A delete rule therefore deletes only packet filters that
 * existed before the request, here and in apply_qos_rules().
 */
static int count_packet_filters_after_rules(smf_bearer_t *qos_flow,
        ogs_nas_qos_rule_t *qos_rule, int num_of_rule)
{
    smf_pf_t *pf = NULL;
    bool is_kept[OGS_MAX_NUM_OF_FLOW_IN_BEARER + 1];
    int num_of_added = 0, num_of_kept = 0;
    int i, j;

    ogs_assert(qos_flow);
    ogs_assert(qos_rule);

    /* Packet filter identifiers are 1..OGS_MAX_NUM_OF_FLOW_IN_BEARER */
    memset(is_kept, 0, sizeof(is_kept));
    ogs_list_for_each(&qos_flow->pf_list, pf)
        is_kept[pf->identifier] = true;

    for (i = 0; i < num_of_rule; i++) {
        if (qos_rule[i].identifier != qos_flow->qfi)
            continue;

        switch (qos_rule[i].code) {
        case OGS_NAS_QOS_CODE_DELETE_EXISTING_QOS_RULE:
            memset(is_kept, 0, sizeof(is_kept));
            num_of_added = 0;
            break;
        case OGS_NAS_QOS_CODE_CREATE_NEW_QOS_RULE:
        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_REPLACE_ALL_PACKET_FILTERS:
            memset(is_kept, 0, sizeof(is_kept));
            num_of_added = qos_rule[i].num_of_packet_filter;
            break;
        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_ADD_PACKET_FILTERS:
            num_of_added += qos_rule[i].num_of_packet_filter;
            break;
        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_DELETE_PACKET_FILTERS:
            for (j = 0; j < qos_rule[i].num_of_packet_filter; j++)
                is_kept[qos_rule[i].pf[j].identifier] = false;
            break;
        default:
            /* The packet filters are not modified */
            break;
        }
    }

    for (i = 0; i <= OGS_MAX_NUM_OF_FLOW_IN_BEARER; i++) {
        if (is_kept[i])
            num_of_kept++;
    }

    return num_of_kept + num_of_added;
}

/*
 * Check every requested QoS rule and record the changes in modification.
 *
 * The session is not changed, whether this returns OGS_OK or OGS_ERROR.
 * After OGS_OK, apply_qos_rules() cannot fail for the same rules.
 */
static int validate_qos_rules(smf_sess_t *sess,
        ogs_nas_qos_rule_t *qos_rule, int num_of_rule,
        qos_modification_t *modification)
{
    smf_ue_t *smf_ue = NULL;
    int i, j;

    ogs_assert(qos_rule);
    ogs_assert(modification);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    for (i = 0; i < num_of_rule; i++) {
        int num_of_pf = 0;
        smf_bearer_t *qos_flow =
            smf_qos_flow_find_by_qfi(sess, qos_rule[i].identifier);

        ogs_info("[%s:%d] Requested QoS rule "
                "[code:%d id:%d num_of_packet_filter:%d]",
                smf_ue->supi, sess->psi,
                qos_rule[i].code, qos_rule[i].identifier,
                qos_rule[i].num_of_packet_filter);

        if (!qos_flow) {
            ogs_error("[%s:%d] No QoS flow [QRI/QFI:%d]",
                    smf_ue->supi, sess->psi, qos_rule[i].identifier);
            continue;
        }

        num_of_pf = count_packet_filters_after_rules(
                qos_flow, qos_rule, i + 1);

        /*
         * The per-flow packet filter pool is limited to
         * OGS_MAX_NUM_OF_FLOW_IN_BEARER, but the UE can keep adding
         * packet filters to the same QoS flow -- either with several
         * rules in one request or with repeated requests -- since
         * "modify existing QoS rule and add packet filters" does not
         * remove the previous ones. Exhausting the pool is therefore
         * UE input, not an internal error: reject the request.
         */
        if (num_of_pf > OGS_MAX_NUM_OF_FLOW_IN_BEARER) {
            ogs_error("[%s:%d] Overflow: PacketFilter in QoS flow "
                    "[QRI/QFI:%d num:%d max:%d]",
                    smf_ue->supi, sess->psi, qos_rule[i].identifier,
                    num_of_pf, OGS_MAX_NUM_OF_FLOW_IN_BEARER);
            return OGS_ERROR;
        }

        switch (qos_rule[i].code) {
        case OGS_NAS_QOS_CODE_DELETE_EXISTING_QOS_RULE:
            /*
             * Keep the default QoS flow for the PDU session lifetime.
             * Use the stored flow rather than the UE-provided DQR bit.
             */
            if (qos_flow == smf_default_bearer_in_sess(sess)) {
                ogs_error("[%s:%d] Cannot delete default QoS rule [QRI/QFI:%d]",
                        smf_ue->supi, sess->psi, qos_rule[i].identifier);
                return OGS_ERROR;
            }

            qos_modification_add(
                    modification, qos_flow, OGS_PFCP_MODIFY_REMOVE);
            break;

        case OGS_NAS_QOS_CODE_CREATE_NEW_QOS_RULE:
        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_ADD_PACKET_FILTERS:
        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_REPLACE_ALL_PACKET_FILTERS:
            for (j = 0; j < qos_rule[i].num_of_packet_filter; j++) {
                smf_pf_t pf;

                /* Build it only to find out whether it is valid */
                memset(&pf, 0, sizeof(pf));
                if (build_packet_filter(&pf, &qos_rule[i], j) != OGS_OK) {
                    ogs_error("[%s:%d] Invalid packet filter "
                            "[QRI/QFI:%d index:%d]",
                            smf_ue->supi, sess->psi,
                            qos_rule[i].identifier, j);
                    return OGS_ERROR;
                }
                ogs_free(pf.flow_description);

                if (qos_rule[i].code ==
                        OGS_NAS_QOS_CODE_CREATE_NEW_QOS_RULE)
                    qos_modification_add(modification, qos_flow,
                            OGS_PFCP_MODIFY_TFT_NEW);
                else if (qos_rule[i].code ==
                        OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_ADD_PACKET_FILTERS)
                    qos_modification_add(modification, qos_flow,
                            OGS_PFCP_MODIFY_TFT_ADD);
                else
                    qos_modification_add(modification, qos_flow,
                            OGS_PFCP_MODIFY_TFT_REPLACE);
            }
            break;

        case OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_DELETE_PACKET_FILTERS:
            /*
             * Deleting the last packet filter removes the QoS flow.
             *
             * Decide this from the result of all rules, not of this rule
             * alone. For example, a flow has packet filters 8 and 9. "Delete
             * 8" and "delete 9" in two rules must give the same result as
             * "delete 8 and 9" in one rule. "Delete 8 and 9" followed by
             * "add" keeps the flow with the new packet filter.
             */
            if (count_packet_filters_after_rules(
                        qos_flow, qos_rule, num_of_rule) > 0) {
                qos_modification_add(
                        modification, qos_flow, OGS_PFCP_MODIFY_TFT_DELETE);
                break;
            }

            /* The default QoS flow must not be removed in this way, either */
            if (qos_flow == smf_default_bearer_in_sess(sess)) {
                ogs_error("[%s:%d] Cannot delete all packet filters of "
                        "default QoS rule [QRI/QFI:%d]",
                        smf_ue->supi, sess->psi, qos_rule[i].identifier);
                return OGS_ERROR;
            }

            qos_modification_add(
                    modification, qos_flow, OGS_PFCP_MODIFY_REMOVE);
            break;

        default:
            /* The packet filters are not modified */
            break;
        }
    }

    return OGS_OK;
}

/*
 * Change the packet filters of the session as requested.
 *
 * The rules must have passed validate_qos_rules(). The assertions below
 * check that; they do not depend on unchecked UE input.
 *
 * pf_to_add_list and pf_to_delete tell the UE what was changed. They are used
 * to build one QoS rule per QoS flow in PDU Session Modification Command, so
 * they must collect the changes of all requested rules for that flow.
 */
static void apply_qos_rules(smf_sess_t *sess,
        ogs_nas_qos_rule_t *qos_rule, int num_of_rule)
{
    int i, j, rv;

    ogs_assert(sess);
    ogs_assert(qos_rule);

    /*
     * Clear the result of the previous request once, before the first rule.
     * Clearing it for each rule would lose the changes of an earlier rule.
     * For example, if two rules each add one packet filter to the same QoS
     * flow, the SMF and UPF would have both but the UE only the second.
     */
    for (i = 0; i < num_of_rule; i++) {
        smf_bearer_t *qos_flow =
            smf_qos_flow_find_by_qfi(sess, qos_rule[i].identifier);

        if (!qos_flow)
            continue;

        ogs_list_init(&qos_flow->pf_to_add_list);
        qos_flow->num_of_pf_to_delete = 0;
    }

    for (i = 0; i < num_of_rule; i++) {
        smf_pf_t *pf = NULL;
        smf_bearer_t *qos_flow =
            smf_qos_flow_find_by_qfi(sess, qos_rule[i].identifier);

        /* validate_qos_rules() has logged and ignored this rule */
        if (!qos_flow)
            continue;

        if (qos_rule[i].code == OGS_NAS_QOS_CODE_DELETE_EXISTING_QOS_RULE) {
            /* pf_to_add_list must not keep the packet filters freed here */
            smf_pf_remove_all(qos_flow);
            ogs_list_init(&qos_flow->pf_to_add_list);

            qos_flow_find_or_add(&sess->qos_flow_to_modify_list,
                                    qos_flow, to_modify_node);
        } else if (qos_rule[i].code ==
            OGS_NAS_QOS_CODE_CREATE_NEW_QOS_RULE ||
                    qos_rule[i].code ==
            OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_ADD_PACKET_FILTERS ||
                    qos_rule[i].code ==
            OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_REPLACE_ALL_PACKET_FILTERS) {

            if (qos_rule[i].code == OGS_NAS_QOS_CODE_CREATE_NEW_QOS_RULE ||
                qos_rule[i].code == OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_REPLACE_ALL_PACKET_FILTERS) {
                /* An earlier rule may have added a packet filter freed here */
                smf_pf_remove_all(qos_flow);
                ogs_list_init(&qos_flow->pf_to_add_list);
            }

            for (j = 0; j < qos_rule[i].num_of_packet_filter; j++) {
                /* The number of packet filters has been validated */
                pf = smf_pf_add(qos_flow);
                ogs_assert(pf);

                /* The same packet filter was built during validation */
                rv = build_packet_filter(pf, &qos_rule[i], j);
                ogs_assert(rv == OGS_OK);

                qos_flow_find_or_add(&sess->qos_flow_to_modify_list,
                                        qos_flow, to_modify_node);

                ogs_list_add(
                        &qos_flow->pf_to_add_list, &pf->to_add_node);
            }
        } else if (qos_rule[i].code ==
            OGS_NAS_QOS_CODE_MODIFY_EXISTING_QOS_RULE_AND_DELETE_PACKET_FILTERS) {

            for (j = 0; j < qos_rule[i].num_of_packet_filter; j++) {

                /*
                 * Skip a packet filter added by an earlier rule of this
                 * request. The UE does not know its identifier yet, and
                 * freeing it would leave it in pf_to_add_list.
                 */
                pf = smf_pf_find_by_identifier(
                        qos_flow, qos_rule[i].pf[j].identifier);
                if (pf && !ogs_list_exists(
                            &qos_flow->pf_to_add_list, &pf->to_add_node)) {
                    qos_flow->pf_to_delete
                        [qos_flow->num_of_pf_to_delete++] =
                            qos_rule[i].pf[j].identifier;
                    smf_pf_remove(pf);
                }
            }

            qos_flow_find_or_add(&sess->qos_flow_to_modify_list,
                                    qos_flow, to_modify_node);
        }

        /*
         * The PDRs borrow pf->flow_description. Update them after every rule,
         * including a delete, so that they never point to the description of
         * a packet filter removed above.
         */
        smf_bearer_tft_update(qos_flow);
    }
}

/*
 * Whether the request changes packet filters with more than one operation,
 * for example "add" in one QoS rule and "delete" in another.
 */
static bool has_mixed_packet_filter_changes(uint64_t pfcp_flags)
{
    int num_of_operation = 0;

    if (pfcp_flags & OGS_PFCP_MODIFY_TFT_NEW)
        num_of_operation++;
    if (pfcp_flags & OGS_PFCP_MODIFY_TFT_ADD)
        num_of_operation++;
    if (pfcp_flags & OGS_PFCP_MODIFY_TFT_REPLACE)
        num_of_operation++;
    if (pfcp_flags & OGS_PFCP_MODIFY_TFT_DELETE)
        num_of_operation++;

    return num_of_operation > 1;
}

/*
 * Tell the UE to replace all packet filters of the modified QoS flows with
 * those that the SMF has now. Call this after apply_qos_rules().
 *
 * PDU Session Modification Command carries one QoS rule per QoS flow, and a
 * QoS rule has only one operation code. Mixed operations do not fit in it.
 * For example, a flow has A and B, and the UE requests "add C" and "delete A".
 * The SMF then has B and C. Sending only "add C" would leave A in the UE.
 * "Replace all with B and C" gives the UE the same packet filters.
 *
 * This changes only what is sent to the UE. PFCP handles every
 * OGS_PFCP_MODIFY_TFT_XXX flag in the same way, by sending the whole PDI.
 */
static void replace_all_packet_filters_in_ue(
        smf_sess_t *sess, qos_modification_t *modification)
{
    smf_bearer_t *qos_flow = NULL;
    smf_pf_t *pf = NULL;

    ogs_assert(sess);
    ogs_assert(modification);

    ogs_list_for_each_entry(
            &sess->qos_flow_to_modify_list, qos_flow, to_modify_node) {
        ogs_list_init(&qos_flow->pf_to_add_list);
        ogs_list_for_each(&qos_flow->pf_list, pf)
            ogs_list_add(&qos_flow->pf_to_add_list, &pf->to_add_node);
    }

    modification->pfcp_flags &=
        ~(OGS_PFCP_MODIFY_TFT_NEW|OGS_PFCP_MODIFY_TFT_ADD|
        OGS_PFCP_MODIFY_TFT_DELETE);
    modification->pfcp_flags |= OGS_PFCP_MODIFY_TFT_REPLACE;
}

/*
 * Validate and apply the Requested QoS rules IE.
 * If OGS_ERROR is returned, the session and *pfcp_flags are not changed.
 */
int gsm_handle_pdu_session_modification_qos_rules(
        smf_sess_t *sess,
        ogs_nas_qos_rules_t *requested_qos_rules,
        uint64_t *pfcp_flags)
{
    smf_ue_t *smf_ue = NULL;
    int num_of_rule = 0;

    ogs_nas_qos_rule_t qos_rule[OGS_NAS_MAX_NUM_OF_QOS_RULE];
    qos_modification_t modification;

    ogs_assert(requested_qos_rules);
    ogs_assert(pfcp_flags);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    num_of_rule = ogs_nas_parse_qos_rules(qos_rule, requested_qos_rules);
    if (!num_of_rule) {
        ogs_error("[%s:%d] Cannot parse requested QoS rules",
                smf_ue->supi, sess->psi);
        return OGS_ERROR;
    }

    memset(&modification, 0, sizeof(modification));
    if (validate_qos_rules(
                sess, qos_rule, num_of_rule, &modification) != OGS_OK) {
        ogs_error("[%s:%d] Invalid requested QoS rules",
                smf_ue->supi, sess->psi);
        return OGS_ERROR;
    }

    apply_qos_rules(sess, qos_rule, num_of_rule);
    if (has_mixed_packet_filter_changes(modification.pfcp_flags))
        replace_all_packet_filters_in_ue(sess, &modification);

    *pfcp_flags |= modification.pfcp_flags;

    return OGS_OK;
}

static uint64_t gsm_qos_flow_bitrate(ogs_nas_bitrate_t *nas_bitrate)
{
    uint64_t bitrate = ogs_nas_bitrate_to_uint64(nas_bitrate);

    /* Keep the rate representable in the N2 QoS flow parameters. */
    return ogs_min(bitrate, OGS_MAX_BITRATE_NGAP);
}

/*
 * Check every requested QoS flow description and record the changes in
 * modification.
 *
 * The session is not changed, whether this returns OGS_OK or OGS_ERROR.
 * After OGS_OK, apply_qos_flow_descriptions() cannot fail for the same
 * descriptions.
 */
static int validate_qos_flow_descriptions(smf_sess_t *sess,
        ogs_nas_qos_flow_description_t *qos_flow_description,
        int num_of_description, qos_modification_t *modification)
{
    smf_ue_t *smf_ue = NULL;
    int i, j;

    ogs_assert(qos_flow_description);
    ogs_assert(modification);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    for (i = 0; i < num_of_description; i++) {

        smf_bearer_t *qos_flow =
            smf_qos_flow_find_by_qfi(
                    sess, qos_flow_description[i].identifier);

        ogs_info("[%s:%d] Requested QoS flow description "
                "[code:%d qfi:%d E_bit:%d num_of_parameter:%d]",
                smf_ue->supi, sess->psi,
                qos_flow_description[i].code,
                qos_flow_description[i].identifier,
                qos_flow_description[i].E_bit,
                qos_flow_description[i].num_of_parameter);

        if (!qos_flow) {
            ogs_error("[%s:%d] No QoS flow [QFI:%d]",
                    smf_ue->supi, sess->psi,
                    qos_flow_description[i].identifier);
            continue;
        }

        if (qos_flow_description[i].code ==
                OGS_NAS_DELETE_NEW_QOS_FLOW_DESCRIPTION) {
            /*
             * Issue #4672: smfd aborted while tearing down a VoNR call.
             *
             * Root cause
             * ----------
             * The QoS rules IE (TS24.501 9.11.4.13) and the QoS flow
             * descriptions IE (9.11.4.12) are independent IEs, each with
             * its own operation codes. Deleting a QoS flow therefore has
             * three valid encodings:
             *   1) QoS rule delete only,
             *   2) QoS flow description delete only,
             *   3) QoS rule delete + QoS flow description delete, paired
             *      on the same QFI.
             * For a GBR QoS flow (e.g. VoNR voice, 5QI 1) form 3) is the
             * one conformant UEs use: per 9.11.4.13/9.11.4.12 leaving a
             * GBR QoS rule whose QFI has no associated QoS flow
             * description (or vice versa) is a syntactical error in the
             * QoS operation, so the rule and the flow description must be
             * deleted together.
             *
             * In Open5GS, removal of a QoS flow is driven solely by
             * OGS_PFCP_MODIFY_REMOVE, which only the QoS rules handler
             * sets (via smf_pf_remove_all() + adding the flow to
             * qos_flow_to_modify_list; the flow is finally freed by
             * smf_bearer_remove() in the N4 handler once REMOVE is set).
             * Previously this handler ignored the operation code and set
             * OGS_PFCP_MODIFY_QOS_MODIFY for every flow description. On
             * the paired delete (form 3) that left both REMOVE (from the
             * rule) and QOS_MODIFY (from this description) set for the
             * same flow, tripping the invariant asserted in
             * gsm_handle_pdu_session_modification_request()
             * (pfcp_flags 0x8080 = REMOVE | QOS_MODIFY) and aborting the
             * SMF on an otherwise standards-compliant request.
             *
             * Fix
             * ---
             * A "Delete existing QoS flow description" carries no
             * parameters (E bit = 0, number of parameters = 0), so there
             * is nothing to modify here. Skip it and let the paired QoS
             * rule delete drive the removal. This keeps forms 1) and 3)
             * working and no longer manufactures QOS_MODIFY out of a
             * delete.
             *
             * Note on form 2) (flow description delete without the paired
             * rule delete): with this skip, no QoS flow is counted as
             * modified, so the caller's count check rejects the request. We deliberately do not treat a lone
             * flow description delete as a removal: removal in Open5GS is
             * keyed off the QoS rule, and for a GBR flow a lone flow
             * description delete is itself a syntactical error under
             * 9.11.4.12. If future requirements need form 2) to actually
             * remove the flow, this branch would instead set
             * OGS_PFCP_MODIFY_REMOVE and add the flow to the modify list.
             */
            continue;
        }

        for (j = 0; j < qos_flow_description[i].num_of_parameter; j++) {
            switch(qos_flow_description[i].param[j].identifier) {
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_5QI:
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_GFBR_UPLINK:
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_GFBR_DOWNLINK:
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_MFBR_UPLINK:
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_MFBR_DOWNLINK:
                break;
            default:
                ogs_error("[%s:%d] Unknown qos_flow parameter identifier "
                        "[%d] [QFI:%d]", smf_ue->supi, sess->psi,
                        qos_flow_description[i].param[j].identifier,
                        qos_flow_description[i].identifier);
                return OGS_ERROR;
            }
        }

        qos_modification_add(
                modification, qos_flow, OGS_PFCP_MODIFY_QOS_MODIFY);
    }

    return OGS_OK;
}

/*
 * Change the QoS flows of the session as requested.
 *
 * The descriptions must have passed validate_qos_flow_descriptions().
 */
static void apply_qos_flow_descriptions(smf_sess_t *sess,
        ogs_nas_qos_flow_description_t *qos_flow_description,
        int num_of_description)
{
    int i, j;

    ogs_assert(sess);
    ogs_assert(qos_flow_description);

    for (i = 0; i < num_of_description; i++) {

        smf_bearer_t *qos_flow =
            smf_qos_flow_find_by_qfi(
                    sess, qos_flow_description[i].identifier);

        /* validate_qos_flow_descriptions() has logged and ignored this */
        if (!qos_flow)
            continue;

        /* The paired QoS rule delete drives the removal. See Issue #4672 in
         * validate_qos_flow_descriptions(). */
        if (qos_flow_description[i].code ==
                OGS_NAS_DELETE_NEW_QOS_FLOW_DESCRIPTION)
            continue;

        for (j = 0; j < qos_flow_description[i].num_of_parameter; j++) {
            switch(qos_flow_description[i].param[j].identifier) {
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_5QI:
                /* Nothing */
                break;
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_GFBR_UPLINK:
                qos_flow->qos.gbr.uplink = gsm_qos_flow_bitrate(
                        &qos_flow_description[i].param[j].br);
                break;
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_GFBR_DOWNLINK:
                qos_flow->qos.gbr.downlink = gsm_qos_flow_bitrate(
                        &qos_flow_description[i].param[j].br);
                break;
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_MFBR_UPLINK:
                qos_flow->qos.mbr.uplink = gsm_qos_flow_bitrate(
                        &qos_flow_description[i].param[j].br);
                break;
            case OGS_NAX_QOS_FLOW_PARAMETER_ID_MFBR_DOWNLINK:
                qos_flow->qos.mbr.downlink = gsm_qos_flow_bitrate(
                        &qos_flow_description[i].param[j].br);
                break;
            default:
                /* Rejected by validate_qos_flow_descriptions() */
                ogs_assert_if_reached();
            }
        }

        qos_flow_find_or_add(&sess->qos_flow_to_modify_list,
                                qos_flow, to_modify_node);

        smf_bearer_qos_update(qos_flow);
    }
}

/*
 * Validate and apply the Requested QoS flow descriptions IE.
 * If OGS_ERROR is returned, the session and *pfcp_flags are not changed.
 */
int gsm_handle_pdu_session_modification_qos_flow_descriptions(
        smf_sess_t *sess,
        ogs_nas_qos_flow_descriptions_t *requested_qos_flow_descriptions,
        uint64_t *pfcp_flags)
{
    smf_ue_t *smf_ue = NULL;
    int num_of_description = 0;

    ogs_nas_qos_flow_description_t
        qos_flow_description[OGS_NAS_MAX_NUM_OF_QOS_FLOW_DESCRIPTION];
    qos_modification_t modification;

    ogs_assert(requested_qos_flow_descriptions);
    ogs_assert(pfcp_flags);

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    num_of_description = ogs_nas_parse_qos_flow_descriptions(
            qos_flow_description, requested_qos_flow_descriptions);
    if (!num_of_description) {
        ogs_error("[%s:%d] Cannot parse requested QoS flow descriptions",
                smf_ue->supi, sess->psi);
        return OGS_ERROR;
    }

    memset(&modification, 0, sizeof(modification));
    if (validate_qos_flow_descriptions(sess, qos_flow_description,
                num_of_description, &modification) != OGS_OK) {
        ogs_error("[%s:%d] Invalid requested QoS flow descriptions",
                smf_ue->supi, sess->psi);
        return OGS_ERROR;
    }

    apply_qos_flow_descriptions(
            sess, qos_flow_description, num_of_description);
    *pfcp_flags |= modification.pfcp_flags;

    return OGS_OK;
}

/*
 * Handle a UE-requested QoS modification.
 *
 * Both IEs are parsed and validated before either is applied. A request is
 * rejected with PDU Session Modification Reject and OGS_ERROR, and the
 * session then stays as it was, so the caller can keep it operational.
 */
int gsm_handle_pdu_session_modification_request(
        smf_sess_t *sess, ogs_sbi_stream_t *stream,
        ogs_nas_5gs_pdu_session_modification_request_t *
            pdu_session_modification_request)
{
    int num_of_rule = 0, num_of_description = 0;
    uint64_t pfcp_flags = 0;

    ogs_nas_qos_rule_t qos_rule[OGS_NAS_MAX_NUM_OF_QOS_RULE];
    ogs_nas_qos_flow_description_t
        qos_flow_description[OGS_NAS_MAX_NUM_OF_QOS_FLOW_DESCRIPTION];
    qos_modification_t modification;

    ogs_nas_qos_rules_t *requested_qos_rules =
        &pdu_session_modification_request->requested_qos_rules;
    ogs_nas_qos_flow_descriptions_t *requested_qos_flow_descriptions =
        &pdu_session_modification_request->requested_qos_flow_descriptions;

    smf_ue_t *smf_ue = NULL;
    ogs_pkbuf_t *n1smbuf = NULL;

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);
    ogs_assert(stream);
    ogs_assert(pdu_session_modification_request);

    memset(&modification, 0, sizeof(modification));

    if (pdu_session_modification_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_5GSM_CAUSE_PRESENT) {
        /* Nothing to do */
    }

    if (pdu_session_modification_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_RULES_PRESENT) {
        num_of_rule = ogs_nas_parse_qos_rules(qos_rule, requested_qos_rules);
        if (!num_of_rule) {
            ogs_error("[%s:%d] Cannot parse requested QoS rules",
                    smf_ue->supi, sess->psi);
            goto cleanup;
        }

        if (validate_qos_rules(
                    sess, qos_rule, num_of_rule, &modification) != OGS_OK) {
            ogs_error("[%s:%d] Invalid requested QoS rules",
                    smf_ue->supi, sess->psi);
            goto cleanup;
        }
    }

    if (pdu_session_modification_request->presencemask &
        OGS_NAS_5GS_PDU_SESSION_MODIFICATION_REQUEST_REQUESTED_QOS_FLOW_DESCRIPTIONS_PRESENT) {
        num_of_description = ogs_nas_parse_qos_flow_descriptions(
                qos_flow_description, requested_qos_flow_descriptions);
        if (!num_of_description) {
            ogs_error("[%s:%d] Cannot parse requested QoS flow descriptions",
                    smf_ue->supi, sess->psi);
            goto cleanup;
        }

        if (validate_qos_flow_descriptions(sess, qos_flow_description,
                    num_of_description, &modification) != OGS_OK) {
            ogs_error("[%s:%d] Invalid requested QoS flow descriptions",
                    smf_ue->supi, sess->psi);
            goto cleanup;
        }
    }

    if (modification.num_of_qos_flow != 1) {
        ogs_error("[%s:%d] Invalid modification request [modify:%d]",
                smf_ue->supi, sess->psi,
                modification.num_of_qos_flow);
        goto cleanup;
    }

    pfcp_flags = modification.pfcp_flags;

    if (pfcp_flags & OGS_PFCP_MODIFY_REMOVE) {
        /*
         * Issue #4672
         *
         * pfcp_flags is derived from the content of the UE's
         * PDU Session Modification Request, so a misbehaving UE can
         * request a removal combined with a TFT/QoS modification for
         * the same QoS flow. This is invalid input, not an internal
         * error: log the exact flag combination and reject the
         * request instead of aborting the SMF.
         */
        if (pfcp_flags &
                (OGS_PFCP_MODIFY_TFT_NEW|OGS_PFCP_MODIFY_TFT_ADD|
                OGS_PFCP_MODIFY_TFT_REPLACE|OGS_PFCP_MODIFY_TFT_DELETE|
                OGS_PFCP_MODIFY_QOS_MODIFY)) {
            ogs_error("[%s:%d] Invalid modification request "
                    "[REMOVE combined with TFT/QOS-MODIFY "
                    "pfcp_flags:0x%llx]",
                    smf_ue->supi, sess->psi, (long long)pfcp_flags);
            goto cleanup;
        }

    } else if (pfcp_flags &
                (OGS_PFCP_MODIFY_TFT_NEW|OGS_PFCP_MODIFY_TFT_ADD|
                OGS_PFCP_MODIFY_TFT_REPLACE|OGS_PFCP_MODIFY_TFT_DELETE|
                OGS_PFCP_MODIFY_QOS_MODIFY)) {

        /* TFT/QoS modification without removal */
        if (pfcp_flags & OGS_PFCP_MODIFY_REMOVE) {
            ogs_error("[%s:%d] Invalid modification request "
                    "[TFT/QOS-MODIFY combined with REMOVE "
                    "pfcp_flags:0x%llx]",
                    smf_ue->supi, sess->psi, (long long)pfcp_flags);
            ogs_assert_if_reached();
        }

    } else {
        ogs_error("[%s:%d] Invalid modification request "
                "[Unknown pfcp_flags:0x%llx]",
                smf_ue->supi, sess->psi, (long long)pfcp_flags);
        ogs_assert_if_reached();
    }

    /* The request is accepted. Nothing below can reject it. */
    ogs_list_init(&sess->qos_flow_to_modify_list);
    if (num_of_rule) {
        apply_qos_rules(sess, qos_rule, num_of_rule);
        if (has_mixed_packet_filter_changes(modification.pfcp_flags))
            replace_all_packet_filters_in_ue(sess, &modification);
    }
    if (num_of_description)
        apply_qos_flow_descriptions(
                sess, qos_flow_description, num_of_description);

    ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_qos_flow_list_modification_request(
                sess, stream,
                OGS_PFCP_MODIFY_UE_REQUESTED|modification.pfcp_flags, 0));

    return OGS_OK;

cleanup:
    n1smbuf = gsm_build_pdu_session_modification_reject(sess,
        OGS_5GSM_CAUSE_INVALID_MANDATORY_INFORMATION);
    ogs_assert(n1smbuf);

    smf_sbi_send_sm_context_update_error_n1_n2_message(
            stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
            n1smbuf, OpenAPI_n2_sm_info_type_NULL, NULL);

    return OGS_ERROR;
}
