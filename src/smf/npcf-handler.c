/*
 * Copyright (C) 2019-2025 by Sukchan Lee <acetcom@gmail.com>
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
#include "pfcp-path.h"
#include "nas-path.h"
#include "local-path.h"
#include "binding.h"

#include "npcf-handler.h"

/*
 * Check PCC identifiers before replacing the current policy. NULL values
 * represent removals and must have unique keys too. Keep the check bounded
 * by the number of PCC rules the SMF can store.
 */
static bool validate_pcc_rule_ids(
        OpenAPI_sm_policy_decision_t *SmPolicyDecision)
{
    OpenAPI_lnode_t *node = NULL;
    const char *ids[OGS_MAX_NUM_OF_PCC_RULE];
    int i, num_of_ids = 0;

    ogs_assert(SmPolicyDecision);

    OpenAPI_list_for_each(SmPolicyDecision->pcc_rules, node) {
        OpenAPI_map_t *PccRuleMap = node->data;
        OpenAPI_pcc_rule_t *PccRule = NULL;

        if (num_of_ids >= OGS_MAX_NUM_OF_PCC_RULE) {
            ogs_error("Too many PccRules [%d:%d]",
                    num_of_ids + 1, OGS_MAX_NUM_OF_PCC_RULE);
            return false;
        }

        if (!PccRuleMap || !PccRuleMap->key || !PccRuleMap->key[0]) {
            ogs_error("No PccRule->id");
            return false;
        }

        PccRule = PccRuleMap->value;
        if (PccRule &&
            (!PccRule->pcc_rule_id ||
             strcmp(PccRuleMap->key, PccRule->pcc_rule_id) != 0)) {
            ogs_error("Inconsistent PCC Rule Id [%s]", PccRuleMap->key);
            return false;
        }

        for (i = 0; i < num_of_ids; i++) {
            if (strcmp(ids[i], PccRuleMap->key) == 0) {
                ogs_error("Duplicate PCC Rule Id [%s]", PccRuleMap->key);
                return false;
            }
        }
        ids[num_of_ids++] = PccRuleMap->key;
    }

    return true;
}

/*
 * Convert the MBR/GBR of a QosData (TS 29.512 5.6.2.8).
 * With 'qos' set to NULL, the rates are only validated.
 */
static bool parse_qos_data_bitrates(ogs_qos_t *qos, OpenAPI_qos_data_t *QosData)
{
    ogs_assert(QosData);

    if (QosData->maxbr_ul &&
        !ogs_sbi_parse_bitrate(qos ? &qos->mbr.uplink : NULL,
            QosData->maxbr_ul)) {
        ogs_error("Invalid maxbrUl [%s] in QosData [%s]",
                QosData->maxbr_ul,
                QosData->qos_id ? QosData->qos_id : "Unknown");
        return false;
    }
    if (QosData->maxbr_dl &&
        !ogs_sbi_parse_bitrate(qos ? &qos->mbr.downlink : NULL,
            QosData->maxbr_dl)) {
        ogs_error("Invalid maxbrDl [%s] in QosData [%s]",
                QosData->maxbr_dl,
                QosData->qos_id ? QosData->qos_id : "Unknown");
        return false;
    }
    if (QosData->gbr_ul &&
        !ogs_sbi_parse_bitrate(qos ? &qos->gbr.uplink : NULL,
            QosData->gbr_ul)) {
        ogs_error("Invalid gbrUl [%s] in QosData [%s]",
                QosData->gbr_ul,
                QosData->qos_id ? QosData->qos_id : "Unknown");
        return false;
    }
    if (QosData->gbr_dl &&
        !ogs_sbi_parse_bitrate(qos ? &qos->gbr.downlink : NULL,
            QosData->gbr_dl)) {
        ogs_error("Invalid gbrDl [%s] in QosData [%s]",
                QosData->gbr_dl,
                QosData->qos_id ? QosData->qos_id : "Unknown");
        return false;
    }

    return true;
}

/*
 * Issue #5327: check the rates of every QoS decision before
 * update_authorized_pcc_rule_and_qos() releases the installed PCC rules.
 * A malformed rate rejects the whole SmPolicyDecision, so the session
 * keeps its previous rules instead of a partly applied decision.
 */
static bool validate_qos_data_bitrates(
        OpenAPI_sm_policy_decision_t *SmPolicyDecision)
{
    OpenAPI_lnode_t *node = NULL;

    ogs_assert(SmPolicyDecision);

    OpenAPI_list_for_each(SmPolicyDecision->qos_decs, node) {
        OpenAPI_map_t *QosDecisionMap = node->data;

        /* A NULL value removes the QoS decision and has no rate */
        if (!QosDecisionMap || !QosDecisionMap->value)
            continue;

        if (!parse_qos_data_bitrates(NULL, QosDecisionMap->value)) {
            ogs_error("Invalid bit rate in QosData [%s]",
                    QosDecisionMap->key ? QosDecisionMap->key : "Unknown");
            return false;
        }
    }

    return true;
}

static void update_authorized_pcc_rule_and_qos(
        smf_sess_t *sess, OpenAPI_sm_policy_decision_t *SmPolicyDecision)
{
    OpenAPI_lnode_t *node = NULL, *node2 = NULL;

    ogs_assert(sess);
    ogs_assert(SmPolicyDecision);

    /*
     * TS29.512
     * 4.2.6 Provisioning and Enforcement of Policy Decisions
     *
     *
     * If no other rules are defined for specific data types
     * within the SmPolicyDecision data structure, the encoding of changes
     * of the policies decisions in the SmPolicyDecision data structure
     * shall follow the following principles:
     *
     * 1) To modify an attribute with a value of type map
     * (e.g. the "sessRules" attribute, the "pccRules" attribute,
     * the "qosDecs" attribute, the "traffContDecs" attribute,
     * the "umDecs" attribute, and the "conds" attribute) the attribute
     * shall be provided with a value containing a map with entries
     * according to the following principles:
     *
     * - A new entry shall be added by supplying a new identifier
     *   (e.g. rule / decision identifier) as key and the corresponding
     *   structured data type instance (e.g. PCC rule) with complete contents
     *   as value as an entry within the map.
     * - An existing entry shall be modified by supplying the existing
     *   identifier as key and the corresponding structured data type instance
     *   with the same existing identifier (e.g. set the "qosId"
     *   to the same existing QoS data decision identifier),
     *   which shall describe the modifications following bullets 1 to 6,
     *   as value as an entry within the map.
     * - An existing entry shall be deleted by supplying the existing
     *   identifier as key and "NULL" as value as an entry within the map.
     * - For an unmodified entry, no entry needs to be provided within the map.
     *
     * 2) To modify an attribute with a structured data type instance as value,
     * the attribute shall be provided with a value containing a structured data
     * type instance with entries according to bullets 1 to 6.
     *
     * 3) To modify an attribute with another type than map or structured data
     * type as value, the attribute shall be provided with a complete
     * representation of its value that shall replace the previous value.
     *
     * 4) To create an attribute of any type, the attribute shall be provided
     * with a complete representation of its value.
     *
     * 5) To delete an attribute of any type, the attribute shall be provided
     * with NULL as value.
     * NOTE 1: Attributes that are allowed to be deleted need to be marked as
     * "nullable" within the OpenAPI file in Annex A.
     *
     * 6) Attributes that are not added, modified, or deleted do not need to be
     * provided.
     * NOTE 2: In related data structures no attrib
     */

    if (SmPolicyDecision->pcc_rules) {
        OpenAPI_map_t *PccRuleMap = NULL;
        OpenAPI_pcc_rule_t *PccRule = NULL;
        OpenAPI_flow_information_t *FlowInformation = NULL;
        OpenAPI_qos_data_t *QosData = NULL;
        char *QosId = NULL;
        int i;

        for (i = 0; i < sess->policy.num_of_pcc_rule; i++)
            OGS_PCC_RULE_FREE(&sess->policy.pcc_rule[i]);
        sess->policy.num_of_pcc_rule = 0;

        OpenAPI_list_for_each(SmPolicyDecision->pcc_rules, node) {
            ogs_pcc_rule_t *pcc_rule = NULL;
            smf_bearer_t *qos_flow = NULL;
            bool same_qos_decision = false;

            if (sess->policy.num_of_pcc_rule >= OGS_MAX_NUM_OF_PCC_RULE) {
                ogs_error("Too many PccRules [%d:%d]",
                        sess->policy.num_of_pcc_rule + 1,
                        OGS_MAX_NUM_OF_PCC_RULE);
                break;
            }

            QosData = NULL;
            pcc_rule =
                &sess->policy.pcc_rule[sess->policy.num_of_pcc_rule];
            ogs_assert(pcc_rule);

            PccRuleMap = node->data;
            if (!PccRuleMap) {
                ogs_error("No PccRuleMap");
                continue;
            }

            if (!PccRuleMap->key) {
                ogs_error("No PccRule->id");
                continue;
            }

            PccRule = PccRuleMap->value;
            if (!PccRule) {
                pcc_rule->type = OGS_PCC_RULE_TYPE_REMOVE;
                pcc_rule->id = ogs_strdup(PccRuleMap->key);
                ogs_assert(pcc_rule->id);

                sess->policy.num_of_pcc_rule++;
                continue;
            }

            if (!PccRule->ref_qos_data) {
                ogs_error("No RefQosData");
                continue;
            }

            if (!PccRule->ref_qos_data->first) {
                ogs_error("No RefQosData->first");
                continue;
            }

            QosId = PccRule->ref_qos_data->first->data;
            if (!QosId) {
                ogs_error("no QosId");
                continue;
            }

            if (SmPolicyDecision->qos_decs) {
                OpenAPI_map_t *QosDecisionMap = NULL;
                OpenAPI_qos_data_t *QosDataIter = NULL;

                OpenAPI_list_for_each(SmPolicyDecision->qos_decs, node2) {
                    QosDecisionMap = node2->data;
                    if (!QosDecisionMap) {
                        ogs_error("No QosDecisionMap");
                        continue;
                    }

                    QosDataIter = QosDecisionMap->value;
                    if (!QosDataIter) {
                        ogs_error("No QosData");
                        continue;
                    }

                    if (!QosDataIter->qos_id) {
                        ogs_error("No QosId");
                        continue;

                    }

                    if (strcmp(QosId, QosDataIter->qos_id) == 0) {
                        QosData = QosDataIter;
                        break;
                    }
                }
            }

            if (!QosData) {
                ogs_error("no qosData");
                continue;
            }

            if (!PccRule->pcc_rule_id) {
                ogs_error("No PccRule->pcc_rule_id");
                continue;
            }

            /*
             * TS 29.512 4.2.6.2.10 requires binding to the default
             * flow. Do not install a dedicated flow for this rule.
             */
            if (QosData->def_qos_flow_indication) {
                ogs_error("Default QoS Flow binding not supported [QosId:%s]",
                        QosId);
                continue;
            }

            /*
             * TS 29.512 4.2.6.2.1 and Table 5.6.2.8-1:
             * A partial update may omit unchanged 5QI and ARP. Only
             * reuse them for the same QoS decision. The PCC rule alone
             * does not identify it, as refQosData may have changed.
             */
            qos_flow = smf_qos_flow_find_by_pcc_rule_id(
                    sess, PccRule->pcc_rule_id);
            if (qos_flow && qos_flow->pcc_rule.qos_id &&
                strcmp(qos_flow->pcc_rule.qos_id, QosId) == 0)
                same_qos_decision = true;

            if (!QosData->arp && !same_qos_decision) {
                ogs_error("No ARP [QosId:%s]", QosId);
                continue;
            }
            /* TS 38.413 9.3.1.19, Priority Level ARP */
            if (QosData->arp &&
                (QosData->arp->priority_level < 1 ||
                 QosData->arp->priority_level > 15)) {
                ogs_error("Invalid ARP priority level [%d] [QosId:%s]",
                        QosData->arp->priority_level, QosId);
                continue;
            }

            if (!QosData->is__5qi && !same_qos_decision) {
                ogs_error("No 5QI [QosId:%s]", QosId);
                continue;
            }
            if (QosData->is__5qi &&
                (QosData->_5qi < 0 || QosData->_5qi > UINT8_MAX)) {
                ogs_error("Invalid 5QI [%d] [QosId:%s]", QosData->_5qi, QosId);
                continue;
            }

            pcc_rule->type = OGS_PCC_RULE_TYPE_INSTALL;
            pcc_rule->id = ogs_strdup(PccRule->pcc_rule_id);
            ogs_assert(pcc_rule->id);
            pcc_rule->qos_id = ogs_strdup(QosId);
            ogs_assert(pcc_rule->qos_id);
            pcc_rule->precedence = PccRule->precedence;

            if (PccRule->flow_infos) {
                ogs_assert(pcc_rule->num_of_flow == 0);
                OpenAPI_list_for_each(PccRule->flow_infos, node2) {
                    ogs_flow_t *flow = NULL;

                    if (pcc_rule->num_of_flow >=
                            OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE) {
                        ogs_error("Too many FlowInfos [%d:%d]",
                                pcc_rule->num_of_flow + 1,
                                OGS_MAX_NUM_OF_FLOW_IN_PCC_RULE);
                        break;
                    }

                    flow = &pcc_rule->flow[pcc_rule->num_of_flow];
                    ogs_assert(flow);

                    FlowInformation = node2->data;
                    if (!FlowInformation) {
                        ogs_error("No FlowInformation");
                        continue;
                    }

                    if (FlowInformation->flow_direction ==
                        OpenAPI_flow_direction_UPLINK)
                        flow->direction = OGS_FLOW_UPLINK_ONLY;
                    else if (FlowInformation->flow_direction ==
                        OpenAPI_flow_direction_DOWNLINK)
                        flow->direction = OGS_FLOW_DOWNLINK_ONLY;
                    else if (FlowInformation->flow_direction ==
                        OpenAPI_flow_direction_BIDIRECTIONAL)
                        flow->direction = OGS_FLOW_BIDIRECTIONAL;
                    else {
                        ogs_error("Unsupported direction [%d]",
                                FlowInformation->flow_direction);
                        continue;
                    }

                    if (!FlowInformation->flow_description) {
                        ogs_error("No FlowDescription");
                        continue;
                    }

                    flow->description =
                        ogs_strdup(FlowInformation->flow_description);
                    ogs_assert(flow->description);

                    pcc_rule->num_of_flow++;
                }
            }

            if (QosData->is__5qi)
                pcc_rule->qos.index = QosData->_5qi;
            else
                pcc_rule->qos.index = qos_flow->qos.index;

            /* QoS priorityLevel is not the ARP priority level. */
            if (QosData->arp) {
                pcc_rule->qos.arp.priority_level = QosData->arp->priority_level;
                if (QosData->arp->preempt_cap ==
                    OpenAPI_preemption_capability_NOT_PREEMPT)
                    pcc_rule->qos.arp.pre_emption_capability =
                        OGS_5GC_PRE_EMPTION_DISABLED;
                else if (QosData->arp->preempt_cap ==
                    OpenAPI_preemption_capability_MAY_PREEMPT)
                    pcc_rule->qos.arp.pre_emption_capability =
                        OGS_5GC_PRE_EMPTION_ENABLED;
                else {
                    ogs_error("Unknown preemptCap [%d], "
                            "fall back to NOT_PREEMPT",
                            (int)QosData->arp->preempt_cap);
                    pcc_rule->qos.arp.pre_emption_capability =
                        OGS_5GC_PRE_EMPTION_DISABLED;
                }

                if (QosData->arp->preempt_vuln ==
                    OpenAPI_preemption_vulnerability_NOT_PREEMPTABLE)
                    pcc_rule->qos.arp.pre_emption_vulnerability =
                        OGS_5GC_PRE_EMPTION_DISABLED;
                else if (QosData->arp->preempt_vuln ==
                    OpenAPI_preemption_vulnerability_PREEMPTABLE)
                    pcc_rule->qos.arp.pre_emption_vulnerability =
                        OGS_5GC_PRE_EMPTION_ENABLED;
                else {
                    ogs_error("Unknown preemptVuln [%d], "
                            "fall back to NOT_PREEMPTABLE",
                            (int)QosData->arp->preempt_vuln);
                    pcc_rule->qos.arp.pre_emption_vulnerability =
                        OGS_5GC_PRE_EMPTION_DISABLED;
                }
            } else {
                memcpy(&pcc_rule->qos.arp, &qos_flow->qos.arp,
                        sizeof(pcc_rule->qos.arp));
            }

            /*
             * The rates were checked by validate_qos_data_bitrates()
             * before any PCC rule was released, so this cannot fail.
             */
            ogs_expect(parse_qos_data_bitrates(&pcc_rule->qos, QosData));

            if (ogs_qos_index_is_non_gbr(pcc_rule->qos.index)) {
                /*
                 * TS 23.501 5.7.2.5: GFBR and MFBR exist for GBR QoS
                 * Flows only. Do not make up a GBR; keep the MBR of the
                 * PCC rule.
                 */
                pcc_rule->qos.gbr.downlink = 0;
                pcc_rule->qos.gbr.uplink = 0;
                if (pcc_rule->qos.mbr.downlink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.mbr.downlink = OGS_MAX_BITRATE_NGAP;
                if (pcc_rule->qos.mbr.uplink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.mbr.uplink = OGS_MAX_BITRATE_NGAP;
            } else if (pcc_rule->qos.mbr.downlink ||
                pcc_rule->qos.mbr.uplink ||
                pcc_rule->qos.gbr.downlink || pcc_rule->qos.gbr.uplink) {
                if (pcc_rule->qos.mbr.downlink == 0 ||
                    pcc_rule->qos.mbr.downlink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.mbr.downlink = OGS_MAX_BITRATE_NGAP;
                if (pcc_rule->qos.mbr.uplink == 0 ||
                    pcc_rule->qos.mbr.uplink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.mbr.uplink = OGS_MAX_BITRATE_NGAP;
                if (pcc_rule->qos.gbr.downlink == 0 ||
                    pcc_rule->qos.gbr.downlink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.gbr.downlink = OGS_MAX_BITRATE_NGAP;
                if (pcc_rule->qos.gbr.uplink == 0 ||
                    pcc_rule->qos.gbr.uplink > OGS_MAX_BITRATE_NGAP)
                    pcc_rule->qos.gbr.uplink = OGS_MAX_BITRATE_NGAP;
            }

            sess->policy.num_of_pcc_rule++;
        }
    }
}

bool smf_npcf_smpolicycontrol_handle_create(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    int rv;
    char buf1[OGS_ADDRSTRLEN];
    char buf2[OGS_ADDRSTRLEN];

    smf_ue_t *smf_ue = NULL;
    smf_bearer_t *qos_flow = NULL;
    ogs_pfcp_pdr_t *dl_pdr = NULL;
    ogs_pfcp_pdr_t *ul_pdr = NULL;
    ogs_pfcp_pdr_t *cp2up_pdr = NULL;
    ogs_pfcp_pdr_t *up2cp_pdr = NULL;
    ogs_pfcp_far_t *dl_far = NULL;
    ogs_pfcp_far_t *up2cp_far = NULL;
    ogs_pfcp_qer_t *qer = NULL;

    OpenAPI_sm_policy_decision_t *SmPolicyDecision = NULL;
    OpenAPI_lnode_t *node = NULL;

#define MAX_TRIGGER_ID 128
    bool trigger_results[MAX_TRIGGER_ID];

    ogs_bitrate_t session_ambr = { 0, 0 };
    bool session_ambr_authorized = false;

    ogs_sbi_message_t message;
    ogs_sbi_header_t header;

    bool rc;
    ogs_sbi_client_t *client = NULL;
    OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
    char *fqdn = NULL;
    uint16_t fqdn_port = 0;
    ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

    ogs_assert(sess);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_assert(recvmsg);

    if (!recvmsg->http.location) {
        ogs_error("[%s:%d] No http.location", smf_ue->supi, sess->psi);
        return false;
    }

    SmPolicyDecision = recvmsg->SmPolicyDecision;
    if (!SmPolicyDecision) {
        ogs_error("[%s:%d] No SmPolicyDecision", smf_ue->supi, sess->psi);
        return false;
    }

    if (!validate_pcc_rule_ids(SmPolicyDecision)) {
        ogs_error("[%s:%d] Invalid PCC rule identifiers",
                smf_ue->supi, sess->psi);
        return false;
    }

    if (!validate_qos_data_bitrates(SmPolicyDecision)) {
        ogs_error("[%s:%d] Invalid QoS bit rate in SmPolicyDecision",
                smf_ue->supi, sess->psi);
        return false;
    }

    /* Get policy control request triggers */
    memset(&trigger_results, 0, sizeof(trigger_results));
    OpenAPI_list_for_each(SmPolicyDecision->policy_ctrl_req_triggers, node) {
        if (node->data) {
            OpenAPI_policy_control_request_trigger_e trigger_id =
                (intptr_t)node->data;

            ogs_assert(trigger_id < MAX_TRIGGER_ID);
            trigger_results[trigger_id] = true;
        }
    }

    /*
     * Issue #5327: parse the authorized Session-AMBR before the policy
     * association is stored. It used to be converted with atof() and
     * stored as is, so "nan Mbps" or "-1 Mbps" made the NGAP encoder fail
     * and the SMF abort. The triggers are collected first, because the
     * rate is used only with SE_AMBR_CH.
     */
    if (trigger_results[OpenAPI_policy_control_request_trigger_SE_AMBR_CH]) {
        OpenAPI_list_for_each(SmPolicyDecision->sess_rules, node) {
            OpenAPI_map_t *SessRuleMap = node->data;
            OpenAPI_session_rule_t *SessionRule =
                SessRuleMap ? SessRuleMap->value : NULL;
            OpenAPI_ambr_t *AuthSessAmbr =
                SessionRule ? SessionRule->auth_sess_ambr : NULL;

            if (!AuthSessAmbr)
                continue;

            if (!ogs_sbi_parse_ambr(&session_ambr,
                        AuthSessAmbr->uplink, AuthSessAmbr->downlink)) {
                ogs_error("[%s:%d] Invalid authSessAmbr in SessionRule [%s]",
                        smf_ue->supi, sess->psi,
                        SessRuleMap->key ? SessRuleMap->key : "Unknown");
                return false;
            }

            /*
             * TS 24.501 9.11.4.14: this SMF sends the Session-AMBR to the
             * UE in the PDU Session Establishment Accept, and
             * ogs_nas_bitrate_from_uint64() asserts on a zero rate.
             */
            if (!session_ambr.uplink || !session_ambr.downlink) {
                ogs_error("[%s:%d] Zero authSessAmbr [UL:%s, DL:%s] "
                        "in SessionRule [%s]", smf_ue->supi, sess->psi,
                        AuthSessAmbr->uplink, AuthSessAmbr->downlink,
                        SessRuleMap->key ? SessRuleMap->key : "Unknown");
                return false;
            }

            session_ambr_authorized = true;
        }
    }

    memset(&header, 0, sizeof(header));
    header.uri = recvmsg->http.location;

    rv = ogs_sbi_parse_header(&message, &header);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] Cannot parse http.location [%s]",
                smf_ue->supi, sess->psi, recvmsg->http.location);
        return false;
    }

    if (!message.h.resource.component[1]) {
        ogs_error("[%s:%d] No Assocication ID [%s]",
                smf_ue->supi, sess->psi, recvmsg->http.location);

        ogs_sbi_header_free(&header);
        return false;
    }

    rc = ogs_sbi_getaddr_from_uri(
            &scheme, &fqdn, &fqdn_port, &addr, &addr6, header.uri);
    if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
        ogs_error("[%s:%d] Invalid URI [%s]",
                smf_ue->supi, sess->psi, header.uri);
        ogs_sbi_header_free(&header);
        return false;
    }

    client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
    if (!client) {
        ogs_debug("[%s:%d] ogs_sbi_client_add()", smf_ue->supi, sess->psi);
        client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) {
            ogs_error("[%s:%d] ogs_sbi_client_add() failed",
                    smf_ue->supi, sess->psi);

            ogs_sbi_header_free(&header);
            ogs_free(fqdn);
            ogs_freeaddrinfo(addr);
            ogs_freeaddrinfo(addr6);

            return false;
        }
    }

    OGS_SBI_SETUP_CLIENT(&sess->policy_association, client);

    ogs_free(fqdn);
    ogs_freeaddrinfo(addr);
    ogs_freeaddrinfo(addr6);

    PCF_SM_POLICY_STORE(sess, header.uri, message.h.resource.component[1]);

    ogs_sbi_header_free(&header);

    /* SBI Features */
    if (SmPolicyDecision->supp_feat) {
        uint64_t supported_features = 0;

        /* An invalid value leaves 0, so no optional feature is used */
        if (ogs_sbi_supported_features_from_string(
                    &supported_features, SmPolicyDecision->supp_feat) == false)
            ogs_error("Invalid SmPolicyDecision->suppFeat [%s]",
                    SmPolicyDecision->supp_feat);
        sess->smpolicycontrol_features &= supported_features;
    } else {
        sess->smpolicycontrol_features = 0;
    }

    /*********************************************************************
     * Handle Policy Control Request Triggers
     *********************************************************************/

    /*
     * Update authorized session-AMBR
     *
     * Parsed and validated above. When several SessionRules carry
     * authSessAmbr, the last one is used, as before.
     */
    if (session_ambr_authorized)
        memcpy(&sess->session.ambr, &session_ambr,
                sizeof(sess->session.ambr));

    /* Update authorized default QoS */
    if (SmPolicyDecision->sess_rules) {
        OpenAPI_map_t *SessRuleMap = NULL;
        OpenAPI_session_rule_t *SessionRule = NULL;

        OpenAPI_authorized_default_qos_t *AuthDefQos = NULL;

        OpenAPI_list_for_each(SmPolicyDecision->sess_rules, node) {
            SessRuleMap = node->data;
            if (!SessRuleMap) {
                ogs_error("No SessRuleMap");
                continue;
            }

            SessionRule = SessRuleMap->value;
            if (!SessionRule) {
                ogs_error("No SessionRule");
                continue;
            }

            AuthDefQos = SessionRule->auth_def_qos;
            if (AuthDefQos && trigger_results[
                OpenAPI_policy_control_request_trigger_DEF_QOS_CH] == true) {
                sess->session.qos.index = AuthDefQos->_5qi;
                sess->session.qos.arp.priority_level =
                    AuthDefQos->priority_level;
                if (AuthDefQos->arp) {
                    sess->session.qos.arp.priority_level =
                            AuthDefQos->arp->priority_level;
                    if (AuthDefQos->arp->preempt_cap ==
                        OpenAPI_preemption_capability_NOT_PREEMPT)
                        sess->session.qos.arp.pre_emption_capability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    else if (AuthDefQos->arp->preempt_cap ==
                        OpenAPI_preemption_capability_MAY_PREEMPT)
                        sess->session.qos.arp.pre_emption_capability =
                            OGS_5GC_PRE_EMPTION_ENABLED;
                    else {
                        ogs_error("Unknown preemptCap [%d], "
                                "fall back to NOT_PREEMPT",
                                (int)AuthDefQos->arp->preempt_cap);
                        sess->session.qos.arp.pre_emption_capability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    }

                    if (AuthDefQos->arp->preempt_vuln ==
                        OpenAPI_preemption_vulnerability_NOT_PREEMPTABLE)
                        sess->session.qos.arp.pre_emption_vulnerability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    else if (AuthDefQos->arp->preempt_vuln ==
                        OpenAPI_preemption_vulnerability_PREEMPTABLE)
                        sess->session.qos.arp.pre_emption_vulnerability =
                            OGS_5GC_PRE_EMPTION_ENABLED;
                    else {
                        ogs_error("Unknown preemptVuln [%d], "
                                "fall back to NOT_PREEMPTABLE",
                                (int)AuthDefQos->arp->preempt_vuln);
                        sess->session.qos.arp.pre_emption_vulnerability =
                            OGS_5GC_PRE_EMPTION_DISABLED;
                    }
                }
            }
        }
    }

    /* Update authorized PCC rule & QoS */
    update_authorized_pcc_rule_and_qos(sess, SmPolicyDecision);

    /*********************************************************************
     * Send PFCP Session Establiashment Request to the UPF
     *********************************************************************/

    /* Select UPF based on UE Location Information */
    smf_sess_select_upf(sess);

    /* Check if UPF selection was successful */
    if (!sess->pfcp_node) {
        ogs_error("[%s:%d] No UPF available for session",
                  smf_ue->supi, sess->psi);
        return false;
    }

    /* Check if selected UPF is associated with SMF */
    if (!OGS_FSM_CHECK(&sess->pfcp_node->sm, smf_pfcp_state_associated)) {
        ogs_error("[%s:%d] No associated UPF", smf_ue->supi, sess->psi);
        return false;
    }

    /* Remove all previous QoS flow */
    smf_bearer_remove_all(sess);

    /* Setup Default QoS flow */
    qos_flow = smf_qos_flow_add(sess);
    ogs_assert(qos_flow);

    /* Setup CP/UP Data Forwarding PDR/FAR */
    smf_sess_create_cp_up_data_forwarding(sess);

    /* Copy Session QoS information to Default QoS Flow */
    memcpy(&qos_flow->qos, &sess->session.qos, sizeof(ogs_qos_t));

    /* Setup QER */
    qer = qos_flow->qer;
    ogs_assert(qer);
    qer->mbr.uplink = sess->session.ambr.uplink;
    qer->mbr.downlink = sess->session.ambr.downlink;

    /* Setup PDR */
    dl_pdr = qos_flow->dl_pdr;
    ogs_assert(dl_pdr);
    ul_pdr = qos_flow->ul_pdr;
    ogs_assert(ul_pdr);
    cp2up_pdr = sess->cp2up_pdr;
    ogs_assert(cp2up_pdr);
    up2cp_pdr = sess->up2cp_pdr;
    ogs_assert(up2cp_pdr);

    /* Setup FAR */
    dl_far = qos_flow->dl_far;
    ogs_assert(dl_far);
    up2cp_far = sess->up2cp_far;
    ogs_assert(up2cp_far);

    /* Set UE IP Address to the Default DL PDR */
    ogs_assert(OGS_OK ==
        ogs_pfcp_paa_to_ue_ip_addr(&sess->paa,
            &dl_pdr->ue_ip_addr, &dl_pdr->ue_ip_addr_len));
    dl_pdr->ue_ip_addr.sd = OGS_PFCP_UE_IP_DST;

    if (ogs_global_conf()->parameter.use_upg_vpp == true) {
        ogs_assert(OGS_OK ==
            ogs_pfcp_paa_to_ue_ip_addr(&sess->paa,
                &ul_pdr->ue_ip_addr, &ul_pdr->ue_ip_addr_len));
    }

    /*
     * Framed routes in the PDI (TS 29.244 Framed-Route / Framed-IPv6-Route)
     *
     * DL PDR: lets the UPF find this session for packets destined to the
     * routed subnet. UL PDR: lets the UPF accept packets sourced from it.
     * Only the default QoS flow's PDRs carry them. Requires FRRT in the
     * UPF's UP Function Features. The PDR holds the RFC 2865/3162 wire
     * string built from the CIDR in sess->session. The EPC path does the
     * same in src/smf/gx-handler.c.
     */
    if (sess->session.ipv4_framed_routes &&
        sess->pfcp_node->up_function_features.frrt) {
        int i = 0;
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            const char *route = sess->session.ipv4_framed_routes[i];
            if (!route) break;

            if (!dl_pdr->ipv4_framed_routes) {
                dl_pdr->ipv4_framed_routes =
                    ogs_calloc(OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                               sizeof(dl_pdr->ipv4_framed_routes[0]));
                ogs_assert(dl_pdr->ipv4_framed_routes);
            }
            dl_pdr->ipv4_framed_routes[i] = ogs_framed_route_build(route);

            if (!ul_pdr->ipv4_framed_routes) {
                ul_pdr->ipv4_framed_routes =
                    ogs_calloc(OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                               sizeof(ul_pdr->ipv4_framed_routes[0]));
                ogs_assert(ul_pdr->ipv4_framed_routes);
            }
            ul_pdr->ipv4_framed_routes[i] = ogs_framed_route_build(route);
        }
    }

    if (sess->session.ipv6_framed_routes &&
        sess->pfcp_node->up_function_features.frrt) {
        int i = 0;
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            const char *route = sess->session.ipv6_framed_routes[i];
            if (!route) break;

            if (!dl_pdr->ipv6_framed_routes) {
                dl_pdr->ipv6_framed_routes =
                    ogs_calloc(OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                               sizeof(dl_pdr->ipv6_framed_routes[0]));
                ogs_assert(dl_pdr->ipv6_framed_routes);
            }
            dl_pdr->ipv6_framed_routes[i] = ogs_framed_route_build(route);

            if (!ul_pdr->ipv6_framed_routes) {
                ul_pdr->ipv6_framed_routes =
                    ogs_calloc(OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI,
                               sizeof(ul_pdr->ipv6_framed_routes[0]));
                ogs_assert(ul_pdr->ipv6_framed_routes);
            }
            ul_pdr->ipv6_framed_routes[i] = ogs_framed_route_build(route);
        }
    }

    ogs_info("UE SUPI[%s] DNN[%s] IPv4[%s] IPv6[%s]",
        smf_ue->supi, sess->session.name,
        sess->ipv4 ? OGS_INET_NTOP(&sess->ipv4->addr, buf1) : "",
        sess->ipv6 ? OGS_INET6_NTOP(&sess->ipv6->addr, buf2) : "");

    /* Set UPF N3 DL Outer-Header-Creation */
    if (sess->remote_dl_ip.ipv4 || sess->remote_dl_ip.ipv6) {
        rv = ogs_pfcp_ip_to_outer_header_creation(
                &sess->remote_dl_ip,
                &dl_far->outer_header_creation,
                &dl_far->outer_header_creation_len);
        if (rv != OGS_OK) {
            ogs_error("[%s:%d] Invalid downlink tunnel address",
                    smf_ue->supi, sess->psi);
            return false;
        }
        dl_far->outer_header_creation.teid = sess->remote_dl_teid;
        dl_far->apply_action = OGS_PFCP_APPLY_ACTION_FORW;
    }

    /* Set UE-to-CP Flow-Description and Outer-Header-Creation */
    up2cp_pdr->flow[up2cp_pdr->num_of_flow].fd = 1;
    up2cp_pdr->flow[up2cp_pdr->num_of_flow].description =
        (char *)"permit out 58 from ff02::2/128 to assigned";
    up2cp_pdr->num_of_flow++;

    rv = ogs_pfcp_ip_to_outer_header_creation(
            &ogs_gtp_self()->gtpu_ip,
            &up2cp_far->outer_header_creation,
            &up2cp_far->outer_header_creation_len);
    if (rv != OGS_OK) {
        ogs_error("[%s:%d] No local GTP-U address", smf_ue->supi, sess->psi);
        return false;
    }
    up2cp_far->outer_header_creation.teid = sess->index;

    /* Set UPF-N3 TEID & ADDR to the Default UL PDR */
    ogs_assert(sess->pfcp_node);
    if (sess->pfcp_node->up_function_features.ftup) {

       /* TS 129 244 V16.5.0 8.2.3
        *
        * At least one of the V4 and V6 flags shall be set to "1",
        * and both may be set to "1" for both scenarios:
        *
        * - when the CP function is providing F-TEID, i.e.
        *   both IPv4 address field and IPv6 address field may be present;
        *   or
        * - when the UP function is requested to allocate the F-TEID,
        *   i.e. when CHOOSE bit is set to "1",
        *   and the IPv4 address and IPv6 address fields are not present.
        */

        ul_pdr->f_teid.ipv4 = 1;
        ul_pdr->f_teid.ipv6 = 1;
        ul_pdr->f_teid.ch = 1;
        ul_pdr->f_teid.chid = 1;
        ul_pdr->f_teid.choose_id = OGS_PFCP_DEFAULT_CHOOSE_ID;
        ul_pdr->f_teid_len = 2;

        cp2up_pdr->f_teid.ipv4 = 1;
        cp2up_pdr->f_teid.ipv6 = 1;
        cp2up_pdr->f_teid.ch = 1;
        cp2up_pdr->f_teid_len = 1;

        up2cp_pdr->f_teid.ipv4 = 1;
        up2cp_pdr->f_teid.ipv6 = 1;
        up2cp_pdr->f_teid.ch = 1;
        up2cp_pdr->f_teid.chid = 1;
        up2cp_pdr->f_teid.choose_id = OGS_PFCP_DEFAULT_CHOOSE_ID;
        up2cp_pdr->f_teid_len = 2;
    } else {
        ogs_assert(sess->pfcp_node->addr_list);
        if (sess->pfcp_node->addr_list->ogs_sa_family == AF_INET)
            ogs_assert(OGS_OK ==
                ogs_copyaddrinfo(
                    &sess->local_ul_addr, sess->pfcp_node->addr_list));
        else if (sess->pfcp_node->addr_list->ogs_sa_family == AF_INET6)
            ogs_assert(OGS_OK ==
                ogs_copyaddrinfo(
                    &sess->local_ul_addr6, sess->pfcp_node->addr_list));
        else
            ogs_assert_if_reached();

        sess->local_ul_teid = ul_pdr->teid;

        ogs_assert(OGS_OK ==
            ogs_pfcp_sockaddr_to_f_teid(
                sess->local_ul_addr, sess->local_ul_addr6,
                &ul_pdr->f_teid, &ul_pdr->f_teid_len));
        ul_pdr->f_teid.teid = sess->local_ul_teid;

        ogs_assert(OGS_OK ==
            ogs_pfcp_sockaddr_to_f_teid(
                sess->local_ul_addr, sess->local_ul_addr6,
                &cp2up_pdr->f_teid, &cp2up_pdr->f_teid_len));
        cp2up_pdr->f_teid.teid = cp2up_pdr->teid;

        ogs_assert(OGS_OK ==
            ogs_pfcp_sockaddr_to_f_teid(
                sess->local_ul_addr, sess->local_ul_addr6,
                &up2cp_pdr->f_teid, &up2cp_pdr->f_teid_len));
        up2cp_pdr->f_teid.teid = sess->local_ul_teid;
    }

    dl_pdr->precedence = OGS_PFCP_DEFAULT_PDR_PRECEDENCE;
    ul_pdr->precedence = OGS_PFCP_DEFAULT_PDR_PRECEDENCE;

    cp2up_pdr->precedence = OGS_PFCP_CP2UP_PDR_PRECEDENCE;
    up2cp_pdr->precedence = OGS_PFCP_UP2CP_PDR_PRECEDENCE;

    ogs_assert(OGS_OK ==
            smf_5gc_pfcp_send_session_establishment_request(sess, stream, 0));

    return true;
}

bool smf_npcf_smpolicycontrol_handle_update_notify(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    char *strerror = NULL;
    smf_ue_t *smf_ue = NULL;

    OpenAPI_sm_policy_notification_t *SmPolicyNotification = NULL;
    OpenAPI_sm_policy_decision_t *SmPolicyDecision = NULL;

    ogs_assert(sess);
    ogs_assert(stream);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_assert(recvmsg);

    SmPolicyNotification = recvmsg->SmPolicyNotification;
    if (!SmPolicyNotification) {
        strerror = ogs_msprintf("[%s:%d] No SmPolicyNotification",
                smf_ue->supi, sess->psi);
        goto cleanup;
    }

    SmPolicyDecision = SmPolicyNotification->sm_policy_decision;
    if (!SmPolicyDecision) {
        strerror = ogs_msprintf("[%s:%d] No SmPolicyDecision",
                smf_ue->supi, sess->psi);
        goto cleanup;
    }

    if (!validate_pcc_rule_ids(SmPolicyDecision)) {
        strerror = ogs_msprintf("[%s:%d] Invalid PCC rule identifiers",
                smf_ue->supi, sess->psi);
        goto cleanup;
    }

    /* Issue #5327: see validate_qos_data_bitrates() */
    if (!validate_qos_data_bitrates(SmPolicyDecision)) {
        strerror = ogs_msprintf(
                "[%s:%d] Invalid QoS bit rate in SmPolicyDecision",
                smf_ue->supi, sess->psi);
        goto cleanup;
    }

    /* Update authorized PCC rule & QoS */
    update_authorized_pcc_rule_and_qos(sess, SmPolicyDecision);

    ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));

    smf_qos_flow_binding(sess);

    return true;

cleanup:
    ogs_assert(strerror);

    ogs_error("%s", strerror);
    ogs_assert(true ==
        ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
            recvmsg, strerror, NULL, NULL));
    ogs_free(strerror);

    return false;
}

bool smf_npcf_smpolicycontrol_handle_terminate_notify(
        smf_sess_t *sess, ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    smf_ue_t *smf_ue = NULL;

    ogs_assert(sess);
    ogs_assert(stream);
    smf_ue = smf_ue_find_by_id(sess->smf_ue_id);
    ogs_assert(smf_ue);

    ogs_assert(recvmsg);

    ogs_assert(true == ogs_sbi_send_http_status_no_content(stream));

    smf_trigger_session_release(
            sess, NULL, OGS_PFCP_DELETE_TRIGGER_PCF_INITIATED);

    return true;
}
