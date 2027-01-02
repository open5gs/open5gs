/*
 * Copyright (C) 2019-2026 by Sukchan Lee <acetcom@gmail.com>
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

#include "ogs-pfcp.h"

bool ogs_pfcp_handle_heartbeat_request(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_heartbeat_request_t *req)
{
    int rv;
    ogs_assert(node);
    ogs_assert(xact);
    ogs_assert(req);

    if (req->recovery_time_stamp.presence == 0) {
        ogs_error("No Recovery Time Stamp");
        return false;
    }

    if (node->remote_recovery == 0 ||
        node->remote_recovery == req->recovery_time_stamp.u32) {
    } else if (node->remote_recovery < req->recovery_time_stamp.u32) {
        ogs_error("Remote PFCP restarted [%u<%u] in Heartbeat REQ",
            node->remote_recovery, req->recovery_time_stamp.u32);
        node->restoration_required = true;
    } else if (node->remote_recovery > req->recovery_time_stamp.u32) {
        ogs_error("Invalid Recovery Time Stamp [%u>%u] in Heartbeat REQ",
        node->remote_recovery, req->recovery_time_stamp.u32);
    }

    /*
     * TS 23.007 19A: an older Recovery Time Stamp may be a delayed message.
     * Keep the newer value already stored for the peer.
     */
    if (node->remote_recovery < req->recovery_time_stamp.u32)
        node->remote_recovery = req->recovery_time_stamp.u32;

    rv = ogs_pfcp_send_heartbeat_response(xact);
    if (rv != OGS_OK) {
        ogs_error("ogs_pfcp_send_heartbeat_response() failed");
        return false;
    }

    return true;
}

bool ogs_pfcp_handle_heartbeat_response(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_heartbeat_response_t *rsp)
{
    ogs_assert(node);
    ogs_assert(xact);
    ogs_assert(rsp);

    ogs_pfcp_xact_commit(xact);

    if (rsp->recovery_time_stamp.presence == 0) {
        ogs_error("No Recovery Time Stamp");
        return false;
    }

    if (node->remote_recovery == 0 ||
        node->remote_recovery == rsp->recovery_time_stamp.u32) {
    } else if (node->remote_recovery < rsp->recovery_time_stamp.u32) {
        ogs_error("Remote PFCP restarted [%u<%u] in Heartbeat RSP",
            node->remote_recovery, rsp->recovery_time_stamp.u32);
        node->restoration_required = true;
    } else if (node->remote_recovery > rsp->recovery_time_stamp.u32) {
        ogs_error("Invalid Recovery Time Stamp [%u>%u] in Heartbeat RSP",
        node->remote_recovery, rsp->recovery_time_stamp.u32);
    }

    /*
     * TS 23.007 19A: an older Recovery Time Stamp may be a delayed message.
     * Keep the newer value already stored for the peer.
     */
    if (node->remote_recovery < rsp->recovery_time_stamp.u32)
        node->remote_recovery = rsp->recovery_time_stamp.u32;

    ogs_timer_start(node->t_no_heartbeat,
            ogs_local_conf()->time.message.pfcp.no_heartbeat_duration);

    return true;
}

bool ogs_pfcp_cp_handle_association_setup_request(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_association_setup_request_t *req)
{
    ogs_assert(xact);
    ogs_assert(node);
    ogs_assert(req);

    /*
     * TS 29.244 7.6.6: Reject a request without a mandatory IE. The response
     * has no IE for the type of the missing IE (Table 7.4.4.2-1). A request
     * without the Node ID is discarded before it gets here.
     */
    if (req->recovery_time_stamp.presence == 0) {
        ogs_error("No Recovery Time Stamp in Association Setup Request "
                "from %s", ogs_sockaddr_to_string_static(node->addr_list));
        ogs_pfcp_send_error_message(xact, 0,
                OGS_PFCP_ASSOCIATION_SETUP_RESPONSE_TYPE,
                OGS_PFCP_CAUSE_MANDATORY_IE_MISSING, 0);
        return false;
    }

    ogs_pfcp_cp_send_association_setup_response(
            xact, OGS_PFCP_CAUSE_REQUEST_ACCEPTED);

    if (req->up_function_features.presence) {
        if (req->up_function_features.data && req->up_function_features.len) {
            node->up_function_features_len =
                ogs_min(req->up_function_features.len,
                        sizeof(node->up_function_features));
            memcpy(&node->up_function_features, req->up_function_features.data,
                    node->up_function_features_len);
        }
    }

    if (node->up_function_features.ftup == 0)
        ogs_warn("F-TEID allocation/release not supported with peer %s",
                ogs_sockaddr_to_string_static(node->addr_list));

    return true;
}

bool ogs_pfcp_cp_handle_association_setup_response(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_association_setup_response_t *rsp)
{
    ogs_assert(xact);
    ogs_pfcp_xact_commit(xact);

    ogs_assert(node);
    ogs_assert(rsp);

    if (rsp->up_function_features.presence) {
        if (rsp->up_function_features.data && rsp->up_function_features.len) {
            node->up_function_features_len =
                ogs_min(rsp->up_function_features.len,
                        sizeof(node->up_function_features));
            memcpy(&node->up_function_features, rsp->up_function_features.data,
                    node->up_function_features_len);
        }
    }

    if (node->up_function_features.ftup == 0)
        ogs_warn("F-TEID allocation/release not supported with peer %s",
                ogs_sockaddr_to_string_static(node->addr_list));

    return true;
}

bool ogs_pfcp_up_handle_association_setup_request(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_association_setup_request_t *req)
{
    ogs_assert(xact);
    ogs_assert(node);
    ogs_assert(req);

    /*
     * TS 29.244 7.6.6: Reject a request without a mandatory IE. The response
     * has no IE for the type of the missing IE (Table 7.4.4.2-1). A request
     * without the Node ID is discarded before it gets here.
     */
    if (req->recovery_time_stamp.presence == 0) {
        ogs_error("No Recovery Time Stamp in Association Setup Request "
                "from %s", ogs_sockaddr_to_string_static(node->addr_list));
        ogs_pfcp_send_error_message(xact, 0,
                OGS_PFCP_ASSOCIATION_SETUP_RESPONSE_TYPE,
                OGS_PFCP_CAUSE_MANDATORY_IE_MISSING, 0);
        return false;
    }

    ogs_pfcp_up_send_association_setup_response(
            xact, OGS_PFCP_CAUSE_REQUEST_ACCEPTED);

    if (req->cp_function_features.presence) {
        ogs_pfcp_self()->cp_function_features.octet5 =
            req->cp_function_features.u8;
    }

    return true;
}

bool ogs_pfcp_up_handle_association_setup_response(
        ogs_pfcp_node_t *node, ogs_pfcp_xact_t *xact,
        ogs_pfcp_association_setup_response_t *rsp)
{
    ogs_assert(xact);
    ogs_pfcp_xact_commit(xact);

    if (rsp->cp_function_features.presence) {
        ogs_pfcp_self()->cp_function_features.octet5 =
            rsp->cp_function_features.u8;
    }

    return true;
}

bool ogs_pfcp_up_handle_pdr(
        ogs_pfcp_pdr_t *pdr, uint8_t type, int len,
        ogs_gtp2_header_desc_t *recvhdr, ogs_pkbuf_t *sendbuf,
        ogs_pfcp_user_plane_report_t *report)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_gtp2_header_desc_t sendhdr;
    bool buffering;

    ogs_assert(sendbuf);
    ogs_assert(type);
    ogs_assert(pdr);
    ogs_assert(report);

    far = pdr->far;
    ogs_assert(far);

    buffering = false;

    memset(report, 0, sizeof(*report));

    if ((pdr->src_if == OGS_PFCP_INTERFACE_CORE &&
         pdr->src_if_type_presence == true &&
         pdr->src_if_type ==
             OGS_PFCP_3GPP_INTERFACE_TYPE_N9_FOR_ROAMING) ||
        (far->dst_if == OGS_PFCP_INTERFACE_CORE &&
         far->dst_if_type_presence == true &&
         far->dst_if_type ==
             OGS_PFCP_3GPP_INTERFACE_TYPE_N9_FOR_ROAMING)) {
    /*
     * <Home Routed Roaming>
     * - VPLMN
     * o DL
     *  PDR->src : Core/N9-for-roaming
     *  FAT->dst : Access/N3
     * o UL
     *  PDR->src : Access/N3
     *  FAT->dst : Core/N9-for-roaming
     * - HPLMN
     * o DL
     *  PDR->src : Core/N6
     *  FAT->dst : Access/N9-for-roaming
     * o UL
     *  PDR->src : Access/N9-for-roaming
     *  FAT->dst : Core/N6
     */

    /*
     * For Home Routed Roaming, when the UPF is located in the VPLMN,
     * only the TEID in the GTP header is modified. Since the TEID
     * can only exist in the Outer Header Creator during the Activation
     * process, it is not filled in at this stage.
     *
     * The TEID might be determined later due to buffering, so it is
     * filled in during the GPDU transmission stage.
     */
        ogs_pkbuf_push(sendbuf, len);

    } else {
    /*
     * <Normal>
     * o DL
     *  PDR->src : Core/N6
     *  FAT->dst : Access/N3
     * o UL
     *  PDR->src : Access/N3
     *  FAT->dst : Core/N6
     * o CP2UP
     *  PDR->src : CP-function
     *  FAT->dst : Access/N3
     * o UP2CP
     *  PDR->src : Access/N3
     *  FAT->dst : CP-function
     *
     * <Indirect>
     *  PDR->src : Access/UL-Forwarding
     *  FAT->dst : Access/DL-Forwarding
     */
        memset(&sendhdr, 0, sizeof(sendhdr));

        sendhdr.type = type;
        sendhdr.teid = far->outer_header_creation.teid;

        if (pdr->qer && pdr->qer->qfi) {
            sendhdr.pdu_type =
                OGS_GTP2_EXTENSION_HEADER_PDU_TYPE_DL_PDU_SESSION_INFORMATION;
            sendhdr.qos_flow_identifier = pdr->qer->qfi;
        } else if (pdr->src_if == OGS_PFCP_INTERFACE_ACCESS &&
                far->dst_if == OGS_PFCP_INTERFACE_ACCESS &&
                recvhdr->qos_flow_identifier) {
/*
 * HR Indirect Forwarding (source gNB -> V-UPF -> target gNB)
 *
 * Context:
 * - Home-Routed roaming: the V-UPF is controlled by the V-SMF, which
 *   typically does not provision QER/QFI for the indirect path.
 * - During Xn/N2 handover the source gNB may forward remaining DL data
 *   to the core using UL PDU Session Information (PSC PDU type = UL).
 *
 * Goal:
 * - Preserve the PDU Session Container across the V-UPF hop and deliver
 *   it to the target gNB with PDU type = DL while keeping the same QFI.
 *
 * What we do here:
 * - If this PDR has no QER/QFI and the path is Access->Access, derive
 *   PSC fields from the received header (recvhdr).
 * - Force sendhdr.pdu_type = DL PDU Session Information.
 * - Copy recvhdr->qos_flow_identifier into sendhdr.qos_flow_identifier.
 * - The encapsulation routine will build a fresh GTP-U header and
 *   generate the PSC extension from sendhdr fields. This converts UL
 *   PSC to DL PSC and preserves the QFI for the target gNB.
 *
 * Why this is needed in HR:
 * - With OHR+OHC, the incoming GTP-U (extensions included) is removed
 *   and a new one is created. Without recreating PSC from sendhdr.*, the
 *   extension header would be lost when QER is absent on the V-UPF.
 */
            sendhdr.pdu_type =
                OGS_GTP2_EXTENSION_HEADER_PDU_TYPE_DL_PDU_SESSION_INFORMATION;
            sendhdr.qos_flow_identifier = recvhdr->qos_flow_identifier;
        }

        if (recvhdr) {
            /*
             * Issue #2584
             * Discussion #2477
             *
             * Forward PDCP Number via Indirect Tunnel during Handover
             */
            if (recvhdr->pdcp_number_presence == true) {
                sendhdr.pdcp_number_presence = recvhdr->pdcp_number_presence;
                sendhdr.pdcp_number = recvhdr->pdcp_number;
            }

            if (recvhdr->udp.presence == true) {
                sendhdr.udp.presence = recvhdr->udp.presence;
                sendhdr.udp.port = recvhdr->udp.port;
            }
        }

        ogs_gtp2_encapsulate_header(&sendhdr, sendbuf);

        ogs_trace("ENCAP GTP-U[%d], TEID[0x%x]", sendhdr.type, sendhdr.teid);
    }

    if (!far->gnode) {

        buffering = true;

    } else {
        if (far->apply_action & OGS_PFCP_APPLY_ACTION_FORW) {

            ogs_pfcp_send_gtpu(pdr, sendbuf);

        } else if (far->apply_action & OGS_PFCP_APPLY_ACTION_BUFF) {

            buffering = true;

        } else {
            ogs_error("Not implemented = %d", far->apply_action);
            ogs_pkbuf_free(sendbuf);
        }
    }

    if (buffering == true) {

        if (far->num_of_buffered_gtpu == 0) {
            /* Only the first time a packet is buffered,
             * it reports downlink notifications. */
            report->type.downlink_data_report = 1;
        }

        if (far->num_of_buffered_gtpu < OGS_MAX_NUM_OF_GTPU_BUFFER) {
            far->buffered_gtpu[far->num_of_buffered_gtpu++] = sendbuf;
        } else {
            ogs_pkbuf_free(sendbuf);
        }
    }

    return true;
}

bool ogs_pfcp_up_handle_error_indication(
        ogs_pfcp_far_t *far, ogs_pfcp_user_plane_report_t *report)
{
    uint16_t len;

    ogs_assert(far);
    ogs_assert(far->hash.f_teid.len);

    ogs_assert(report);

    memset(report, 0, sizeof(*report));

    /* Remove TEID size, Only use ADDR size */
    len = far->hash.f_teid.len - 4;

    report->error_indication.remote_f_teid_len = 5 + len;
    report->error_indication.remote_f_teid.teid =
        htobe32(far->hash.f_teid.key.teid);
    if (len == OGS_IPV4_LEN) {
        report->error_indication.remote_f_teid.ipv4 = 1;
        memcpy(&report->error_indication.remote_f_teid.addr,
            far->hash.f_teid.key.addr,
            ogs_min(sizeof(report->error_indication.remote_f_teid.addr), len));
    } else if (len == OGS_IPV6_LEN) {
        report->error_indication.remote_f_teid.ipv6 = 1;
        memcpy(report->error_indication.remote_f_teid.addr6,
            far->hash.f_teid.key.addr,
            ogs_min(sizeof(report->error_indication.remote_f_teid.addr6), len));
    } else {
        ogs_error("Invalid Length [%d]", len);
        return false;
    }

    report->type.error_indication_report = 1;

    return true;
}

static bool duplicate_rule_id(const char *name, uint8_t type, uint32_t id,
        uint8_t *failed_rule_type, uint32_t *failed_rule_id)
{
    ogs_error("Reject duplicate Create %s: %s-ID[%u] Cause[%u]",
            name, name, id,
            OGS_PFCP_CAUSE_RULE_CREATION_MODIFICATION_FAILURE);
    *failed_rule_type = type;
    *failed_rule_id = id;
    return false;
}

/*
 * A Create PDR/FAR/URR/QER IE must create a new rule. Validate all of these
 * IDs first, so cleanup never has to undo changes to an existing rule.
 * Check both existing session IDs and earlier Create IEs in this request.
 * This runs before Create PDR can allocate its referenced FAR/URR/QER,
 * which would otherwise look like a duplicate in the later Create loop.
 */
bool ogs_pfcp_validate_create_rules(ogs_pfcp_sess_t *sess,
        const ogs_pfcp_session_modification_request_t *req,
        uint8_t *failed_rule_type, uint32_t *failed_rule_id)
{
    uint32_t id;
    bool duplicate;
    int i, j;

    ogs_assert(sess);
    ogs_assert(req);
    ogs_assert(failed_rule_type);
    ogs_assert(failed_rule_id);

    for (i = 0; i < OGS_ARRAY_SIZE(req->create_pdr); i++) {
        if (!req->create_pdr[i].presence)
            break;
        if (!req->create_pdr[i].pdr_id.presence)
            continue;

        id = req->create_pdr[i].pdr_id.u16;
        duplicate = (ogs_pfcp_pdr_find(sess, id) != NULL);
        for (j = 0; !duplicate && j < i; j++) {
            duplicate = req->create_pdr[j].pdr_id.presence &&
                req->create_pdr[j].pdr_id.u16 == id;
        }
        if (duplicate)
            return duplicate_rule_id("PDR", OGS_PFCP_RULE_TYPE_PDR, id,
                    failed_rule_type, failed_rule_id);
    }

    for (i = 0; i < OGS_ARRAY_SIZE(req->create_far); i++) {
        if (!req->create_far[i].presence)
            break;
        if (!req->create_far[i].far_id.presence)
            continue;

        id = req->create_far[i].far_id.u32;
        duplicate = (ogs_pfcp_far_find(sess, id) != NULL);
        for (j = 0; !duplicate && j < i; j++) {
            duplicate = req->create_far[j].far_id.presence &&
                req->create_far[j].far_id.u32 == id;
        }
        if (duplicate)
            return duplicate_rule_id("FAR", OGS_PFCP_RULE_TYPE_FAR, id,
                    failed_rule_type, failed_rule_id);
    }

    for (i = 0; i < OGS_ARRAY_SIZE(req->create_urr); i++) {
        if (!req->create_urr[i].presence)
            break;
        if (!req->create_urr[i].urr_id.presence)
            continue;

        id = req->create_urr[i].urr_id.u32;
        duplicate = (ogs_pfcp_urr_find(sess, id) != NULL);
        for (j = 0; !duplicate && j < i; j++) {
            duplicate = req->create_urr[j].urr_id.presence &&
                req->create_urr[j].urr_id.u32 == id;
        }
        if (duplicate)
            return duplicate_rule_id("URR", OGS_PFCP_RULE_TYPE_URR, id,
                    failed_rule_type, failed_rule_id);
    }

    for (i = 0; i < OGS_ARRAY_SIZE(req->create_qer); i++) {
        if (!req->create_qer[i].presence)
            break;
        if (!req->create_qer[i].qer_id.presence)
            continue;

        id = req->create_qer[i].qer_id.u32;
        duplicate = (ogs_pfcp_qer_find(sess, id) != NULL);
        for (j = 0; !duplicate && j < i; j++) {
            duplicate = req->create_qer[j].qer_id.presence &&
                req->create_qer[j].qer_id.u32 == id;
        }
        if (duplicate)
            return duplicate_rule_id("QER", OGS_PFCP_RULE_TYPE_QER, id,
                    failed_rule_type, failed_rule_id);
    }

    return true;
}

static void free_route_list(char **routes)
{
    int i;

    if (!routes)
        return;
    for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI && routes[i]; i++)
        ogs_free(routes[i]);
    ogs_free(routes);
}

static bool copy_route_list(ogs_tlv_octet_t *entries, char ***out)
{
    int i;
    char **routes;

    if (!entries[0].presence)
        return true;

    routes = ogs_calloc(OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI, sizeof(*routes));
    if (!routes) {
        ogs_error("Cannot allocate framed route list with %d slots",
                OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI);
        return false;
    }
    for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI && entries[i].presence; i++) {
        routes[i] = ogs_malloc(entries[i].len + 1);
        if (!routes[i]) {
            ogs_error("Cannot allocate framed route [%d] of length [%u]",
                    i, (unsigned)entries[i].len);
            free_route_list(routes);
            return false;
        }
        memcpy(routes[i], entries[i].data, entries[i].len);
        routes[i][entries[i].len] = '\0';
    }
    *out = routes;
    return true;
}

/*
 * Create and Update PDR remove the old rules before compiling new ones.
 * Rejecting a modification cannot restore rules removed from an existing
 * PDR. Reserve the tokenization buffer first so a failed allocation leaves
 * those rules intact.
 *
 * Each SDF IE contains its Flow Description. The largest IE size plus one
 * byte for the NUL covers every filter without parsing any of them twice.
 * The caller frees the shared buffer after processing the last filter.
 */
static bool prepare_sdf_buffer(const ogs_pfcp_tlv_pdi_t *pdi, char **buf)
{
    int i;
    size_t max_len = 0;

    for (i = 0; i < ogs_min(OGS_ARRAY_SIZE(pdi->sdf_filter),
                OGS_MAX_NUM_OF_FLOW_IN_PDR); i++) {
        if (!pdi->sdf_filter[i].presence)
            break;
        max_len = ogs_max(max_len, pdi->sdf_filter[i].len);
    }

    if (!max_len)
        return true;

    *buf = ogs_malloc(max_len + 1);
    return *buf != NULL;
}

ogs_pfcp_pdr_t *ogs_pfcp_handle_create_pdr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_create_pdr_t *message,
        ogs_pfcp_sereq_flags_t *sereq_flags,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    ogs_pfcp_qer_t *qer = NULL;
    char **ipv4_routes = NULL, **ipv6_routes = NULL;
    char *buf = NULL;
    int i, len;
    int rv;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return NULL;

    if (message->pdr_id.presence == 0) {
        ogs_error("No PDR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return NULL;
    }

    if (message->far_id.presence == 0) {
        ogs_error("No FAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }

    if (message->pdi.presence == 0) {
        ogs_error("No PDI in PDR");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_PDI_TYPE;
        return NULL;
    }

    if (message->pdi.source_interface.presence == 0) {
        ogs_error("No Source Interface in PDI");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_SOURCE_INTERFACE_TYPE;
        return NULL;
    }

    if (message->pdi.local_f_teid.presence) {
        ogs_pfcp_f_teid_t f_teid;

        if (!message->pdi.local_f_teid.data ||
            !message->pdi.local_f_teid.len) {
            ogs_error("Invalid F-TEID");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
            return NULL;
        }

        memset(&f_teid, 0, sizeof(f_teid));
        memcpy(&f_teid, message->pdi.local_f_teid.data,
                ogs_min(sizeof(f_teid), message->pdi.local_f_teid.len));
        if (f_teid.ipv4 == 0 && f_teid.ipv6 == 0) {
            ogs_error("One of the IPv4 and IPv6 flags should be 1 "
                        "in the local F-TEID");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
            return NULL;
        }

        if (f_teid.ch == 0) {
            if (sereq_flags && sereq_flags->restoration_indication == 1) {
                f_teid.teid = be32toh(f_teid.teid);
                if (ogs_pfcp_object_find_by_teid(f_teid.teid)) {
                    ogs_error("TEID:%x had already been allocated", f_teid.teid);
                    *cause_value = OGS_PFCP_CAUSE_INVALID_F_TEID_ALLOCATION_OPTION;
                    *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
                    return NULL;
                }
            }
        }
    }

    for (i = 0; i < OGS_ARRAY_SIZE(message->urr_id); i++) {
        if (message->urr_id[i].presence) {
            if (!(message->urr_id[i].u32 > 0 &&
                    message->urr_id[i].u32 <= OGS_MAX_NUM_OF_URR)) {
                ogs_error("Invalid URR-ID %u (valid range: 1..%d) "
                        "in PFCP message",
                        message->urr_id[i].u32, OGS_MAX_NUM_OF_URR);
                *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
                *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
                return NULL;
            }
        }
    }

    /* Prepare replacement routes before changing a PDR that may already exist. */
    if (!copy_route_list(message->pdi.framed_route, &ipv4_routes)) {
        ogs_error("Cannot prepare IPv4 routes for Create PDR");
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_FRAMED_ROUTE_TYPE;
        return NULL;
    }
    if (!copy_route_list(message->pdi.framed_ipv6_route, &ipv6_routes)) {
        ogs_error("Cannot prepare IPv6 routes for Create PDR");
        free_route_list(ipv4_routes);
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_FRAMED_IPV6_ROUTE_TYPE;
        return NULL;
    }

    /* Reserve space before find_or_add can create or reuse a PDR. */
    if (!prepare_sdf_buffer(&message->pdi, &buf)) {
        ogs_error("Cannot allocate SDF buffer for PDR-ID[%u]",
                message->pdr_id.u16);
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_SDF_FILTER_TYPE;
        free_route_list(ipv4_routes);
        free_route_list(ipv6_routes);
        return NULL;
    }

    pdr = ogs_pfcp_pdr_find_or_add(sess, message->pdr_id.u16);
    if (!pdr) {
        ogs_error("ogs_pfcp_pdr_find_or_add() failed");
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        if (buf)
            ogs_free(buf);
        free_route_list(ipv4_routes);
        free_route_list(ipv6_routes);
        return NULL;
    }

    if (message->precedence.presence) {
        ogs_pfcp_pdr_reorder_by_precedence(pdr, message->precedence.u32);
        pdr->precedence = message->precedence.u32;
    }

    pdr->src_if = message->pdi.source_interface.u8;

    if (message->pdi.source_interface_type.presence) {
        pdr->src_if_type_presence = true;
        pdr->src_if_type = message->pdi.source_interface_type.u8;
    }

    ogs_pfcp_rule_remove_all(pdr);

    for (i = 0; i < ogs_min(OGS_ARRAY_SIZE(message->pdi.sdf_filter),
                OGS_MAX_NUM_OF_FLOW_IN_PDR); i++) {
        ogs_pfcp_sdf_filter_t sdf_filter;
        ogs_pfcp_rule_t *rule = NULL;
        ogs_pfcp_rule_t *oppsite_direction_rule = NULL;

        if (message->pdi.sdf_filter[i].presence == 0)
            break;

        len = ogs_pfcp_parse_sdf_filter(
                &sdf_filter, &message->pdi.sdf_filter[i]);
        if (message->pdi.sdf_filter[i].len != len) {
            ogs_error("Invalid SDF Filter");
            break;
        }

        /* Check Previous SDF Filter ID */
        if (sdf_filter.bid) {
            oppsite_direction_rule = ogs_pfcp_rule_find_by_sdf_filter_id(
                        sess, sdf_filter.sdf_filter_id);
        }

        if (!oppsite_direction_rule && !sdf_filter.fd) {
            ogs_error("Not Supported SDF Filter [Flags:0x%x, Len:%d]",
                    sdf_filter.flags, message->pdi.sdf_filter[i].len);
            ogs_log_hexdump(OGS_LOG_ERROR,
                    message->pdi.sdf_filter[i].data,
                    message->pdi.sdf_filter[i].len);
            continue;
        }

        rule = ogs_pfcp_rule_add(pdr);
        ogs_assert(rule);

        /* Set All Flags (BID, FL, SPI, TTC, FD) */
        rule->flags = sdf_filter.flags;

        if (oppsite_direction_rule) {
            /* Copy oppsite direction rule and Swap */
            memcpy(&rule->ipfw, &oppsite_direction_rule->ipfw,
                    sizeof(rule->ipfw));
            ogs_ipfw_rule_swap(&rule->ipfw);
        }

        /* If BID, Store SDF Filter ID */
        if (rule->bid)
            rule->sdf_filter_id = sdf_filter.sdf_filter_id;

        /* If FD, Apply Flow-Description to the RULE */
        if (rule->fd) {
            rv = ogs_ipfw_compile_rule_buf(&rule->ipfw,
                    sdf_filter.flow_description,
                    sdf_filter.flow_description_len, buf);
            if (rv != OGS_OK) {
                ogs_error("Cannot compile SDF filter [%.*s]",
                        (int)sdf_filter.flow_description_len,
                        sdf_filter.flow_description);
                ogs_pfcp_rule_remove(rule);
                continue;
            }
/*
 *
 * TS29.244 Ch 5.2.1A.2A
 *
 * The UP function shall apply the SDF filter based on the Source Interface
 * of the PDR as follows (see also clause 8.2.5):
 *
 * - when the Source Interface is CORE, this indicates that the filter is
 *   for downlink data flow, so the UP function shall apply
 *   the Flow Description as is;
 *
 * - when the Source Interface is ACCESS, this indicates that the filter is
 *   for uplink data flow, so the UP function shall swap the source and
 *   destination address/port in the Flow Description;
 *
 * - when the Source Interface is CP-function or SGi-LAN,
 *   the UP function shall use the Flow Description as is.
 *
 *
 * Refer to lib/ipfw/ogs-ipfw.h
 * Issue #338
 *
 * <DOWNLINK>
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
 *
 * <UPLINK>
 * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
 * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
 */

            /* Uplink data flow */
            if (pdr->src_if == OGS_PFCP_INTERFACE_ACCESS)
                ogs_ipfw_rule_swap(&rule->ipfw);
        }
    }
    if (buf)
        ogs_free(buf);

    if (pdr->dnn) {
        ogs_free(pdr->dnn);
        pdr->dnn = NULL;
    }

    if (message->pdi.network_instance.presence) {
        char dnn[OGS_MAX_DNN_LEN+1];

        if (ogs_fqdn_parse(dnn, message->pdi.network_instance.data,
            ogs_min(message->pdi.network_instance.len, OGS_MAX_DNN_LEN)) > 0) {
            pdr->dnn = ogs_strdup(dnn);
            ogs_assert(pdr->dnn);
        } else {
            ogs_error("Invalid pdi.network_instance [%d]",
                    message->pdi.network_instance.len);
            ogs_log_hexdump(OGS_LOG_ERROR,
                    message->pdi.network_instance.data,
                    message->pdi.network_instance.len);
        }
    }

    pdr->chid = false;
    pdr->choose_id = 0;

    memset(&pdr->f_teid, 0, sizeof(pdr->f_teid));
    pdr->f_teid_len = 0;

    if (message->pdi.local_f_teid.presence) {
        if (!message->pdi.local_f_teid.len) {
            ogs_error("No F-TEID LEN");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
            free_route_list(ipv4_routes);
            free_route_list(ipv6_routes);
            return NULL;
        }
        pdr->f_teid_len =
            ogs_min(message->pdi.local_f_teid.len, sizeof(pdr->f_teid));
        memcpy(&pdr->f_teid, message->pdi.local_f_teid.data, pdr->f_teid_len);

        if (!pdr->f_teid.ipv4 && !pdr->f_teid.ipv6) {
            ogs_error("Invalid F-TEID ");
            *cause_value = OGS_PFCP_CAUSE_INVALID_F_TEID_ALLOCATION_OPTION;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
            free_route_list(ipv4_routes);
            free_route_list(ipv6_routes);
            return NULL;
        }

        pdr->f_teid.teid = be32toh(pdr->f_teid.teid);
    }

    pdr->qfi = 0;

    if (message->pdi.qfi.presence) {
        pdr->qfi = message->pdi.qfi.u8;
    }

    memset(&pdr->ue_ip_addr, 0, sizeof(pdr->ue_ip_addr));
    pdr->ue_ip_addr_len = 0;

    if (message->pdi.ue_ip_address.presence) {
        pdr->ue_ip_addr_len =
            ogs_min(message->pdi.ue_ip_address.len, sizeof(pdr->ue_ip_addr));
        memcpy(&pdr->ue_ip_addr, message->pdi.ue_ip_address.data,
                pdr->ue_ip_addr_len);
    }

    /* Commit both families together so a copy failure preserves existing routes. */
    free_route_list(pdr->ipv4_framed_routes);
    free_route_list(pdr->ipv6_framed_routes);
    pdr->ipv4_framed_routes = ipv4_routes;
    pdr->ipv6_framed_routes = ipv6_routes;

    memset(&pdr->outer_header_removal, 0, sizeof(pdr->outer_header_removal));
    pdr->outer_header_removal_len = 0;

    if (message->outer_header_removal.presence) {
        pdr->outer_header_removal_len =
            ogs_min(message->outer_header_removal.len,
                    sizeof(pdr->outer_header_removal));
        memcpy(&pdr->outer_header_removal, message->outer_header_removal.data,
                pdr->outer_header_removal_len);
    }

    /* Create PDR and the individual Create IEs must use the same
     * session entries so that the PDR references remain valid. */
    pdr->far = NULL;

    if (message->far_id.presence) {
        far = ogs_pfcp_far_find_or_add(sess, message->far_id.u32);
        if (!far) {
            ogs_error("Create PDR: Cannot allocate FAR-ID[%u] "
                    "for PDR-ID[%u]", message->far_id.u32, pdr->id);
            *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
            *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
            return NULL;
        }
        ogs_pfcp_pdr_associate_far(pdr, far);
    }

    for (i = 0; i < OGS_ARRAY_SIZE(pdr->urr); i++)
        pdr->urr[i] = NULL;
    pdr->num_of_urr = 0;
    for (i = 0; i < OGS_ARRAY_SIZE(message->urr_id); i++) {
        if (message->urr_id[i].presence) {
            urr = ogs_pfcp_urr_find_or_add(sess, message->urr_id[i].u32);
            if (!urr) {
                ogs_error("Create PDR: Cannot allocate URR-ID[%u] "
                        "for PDR-ID[%u]", message->urr_id[i].u32, pdr->id);
                *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
                *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
                return NULL;
            }
            ogs_pfcp_pdr_associate_urr(pdr, urr);
        }
    }

    pdr->qer = NULL;

    if (message->qer_id.presence) {
        qer = ogs_pfcp_qer_find_or_add(sess, message->qer_id.u32);
        if (!qer) {
            ogs_error("Create PDR: Cannot allocate QER-ID[%u] "
                    "for PDR-ID[%u]", message->qer_id.u32, pdr->id);
            *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
            *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
            return NULL;
        }
        ogs_pfcp_pdr_associate_qer(pdr, qer);
    }

    /* "Apply" logs mark completed IEs; the request may still fail. */
    ogs_info("Apply Create PDR: PDR-ID[%u]", pdr->id);
    return pdr;
}

static ogs_pfcp_pdr_t *validate_created_pdr(ogs_pfcp_sess_t *sess,
        const ogs_pfcp_tlv_created_pdr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return NULL;

    if (message->pdr_id.presence == 0) {
        ogs_error("No PDR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return NULL;
    }

    pdr = ogs_pfcp_pdr_find(sess, message->pdr_id.u16);
    if (!pdr) {
        ogs_error("Cannot find PDR-ID[%d] in PDR", message->pdr_id.u16);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return NULL;
    }

    if (message->local_f_teid.presence) {
        ogs_pfcp_f_teid_t f_teid;

        if (!message->local_f_teid.data || !message->local_f_teid.len) {
            ogs_error("Invalid F-TEID");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
            return NULL;
        }

        memset(&f_teid, 0, sizeof(f_teid));
        memcpy(&f_teid, message->local_f_teid.data,
                ogs_min(sizeof(f_teid), message->local_f_teid.len));
        if (f_teid.ipv4 == 0 && f_teid.ipv6 == 0) {
            ogs_error("One of the IPv4 and IPv6 flags should be 1 "
                        "in the local F-TEID");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_F_TEID_TYPE;

            return NULL;
        }
    }

    return pdr;
}

static void apply_created_pdr(ogs_pfcp_pdr_t *pdr,
        const ogs_pfcp_tlv_created_pdr_t *message)
{
    if (message->local_f_teid.presence) {
        memset(&pdr->f_teid, 0, sizeof(pdr->f_teid));
        pdr->f_teid_len =
            ogs_min(message->local_f_teid.len, sizeof(pdr->f_teid));
        memcpy(&pdr->f_teid, message->local_f_teid.data,
                pdr->f_teid_len);
        ogs_assert(pdr->f_teid.ipv4 || pdr->f_teid.ipv6);
        pdr->f_teid.teid = be32toh(pdr->f_teid.teid);
    }
}

ogs_pfcp_pdr_t *ogs_pfcp_handle_created_pdr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_created_pdr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = validate_created_pdr(
            sess, message, cause_value, offending_ie_value);

    if (pdr)
        apply_created_pdr(pdr, message);

    return pdr;
}

uint8_t ogs_pfcp_handle_created_pdrs(ogs_pfcp_sess_t *sess,
        const ogs_pfcp_tlv_created_pdr_t *created_pdr)
{
    ogs_pfcp_pdr_t *pdr[OGS_MAX_NUM_OF_PDR];
    uint8_t cause_value = OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
    uint8_t offending_ie_value = 0;
    int i, num_of_pdr;

    /* A later invalid entry must not leave an earlier F-TEID installed. */
    for (i = 0; i < OGS_MAX_NUM_OF_PDR; i++) {
        pdr[i] = validate_created_pdr(sess, &created_pdr[i],
                &cause_value, &offending_ie_value);
        if (!pdr[i])
            break;
    }
    if (cause_value != OGS_PFCP_CAUSE_REQUEST_ACCEPTED)
        return cause_value;

    num_of_pdr = i;
    for (i = 0; i < num_of_pdr; i++)
        apply_created_pdr(pdr[i], &created_pdr[i]);

    return OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
}

ogs_pfcp_pdr_t *ogs_pfcp_handle_update_pdr(
        ogs_pfcp_object_type_e type, ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_update_pdr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    int i, len;
    int rv;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->pdr_id.presence == 0) {
        ogs_error("No PDR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return NULL;
    }

    pdr = ogs_pfcp_pdr_find(sess, message->pdr_id.u16);
    if (!pdr) {
        ogs_error("Cannot find PDR-ID[%d] in PDR", message->pdr_id.u16);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return NULL;
    }

    if (message->pdi.presence) {
        char *buf = NULL;

        if (message->pdi.source_interface.presence == 0) {
            ogs_error("No Source Interface in PDI");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
            *offending_ie_value = OGS_PFCP_SOURCE_INTERFACE_TYPE;
            return NULL;
        }

        if (message->pdi.local_f_teid.presence) {
            ogs_pfcp_f_teid_t f_teid;

            if (!message->pdi.local_f_teid.data ||
                !message->pdi.local_f_teid.len) {
                ogs_error("Invalid F-TEID");
                *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
                *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
                return NULL;
            }

            memset(&f_teid, 0, sizeof(f_teid));
            memcpy(&f_teid, message->pdi.local_f_teid.data,
                    ogs_min(sizeof(f_teid), message->pdi.local_f_teid.len));
            if (f_teid.ipv4 == 0 && f_teid.ipv6 == 0) {
                ogs_error("One of the IPv4 and IPv6 flags should be 1 "
                            "in the local F-TEID");
                *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
                *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
                return NULL;
            }
        }

        /* On allocation failure, keep the current interface and rules. */
        if (!prepare_sdf_buffer(&message->pdi, &buf)) {
            ogs_error("Cannot allocate SDF buffer for PDR-ID[%u]",
                    message->pdr_id.u16);
            *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
            *offending_ie_value = OGS_PFCP_SDF_FILTER_TYPE;
            return NULL;
        }

        pdr->src_if = message->pdi.source_interface.u8;

        if (message->pdi.source_interface_type.presence) {
            pdr->src_if_type_presence = true;
            pdr->src_if_type = message->pdi.source_interface_type.u8;
        }

        ogs_pfcp_rule_remove_all(pdr);

        for (i = 0; i < ogs_min(OGS_ARRAY_SIZE(message->pdi.sdf_filter),
                    OGS_MAX_NUM_OF_FLOW_IN_PDR); i++) {
            ogs_pfcp_sdf_filter_t sdf_filter;
            ogs_pfcp_rule_t *rule = NULL;
            ogs_pfcp_rule_t *oppsite_direction_rule = NULL;

            if (message->pdi.sdf_filter[i].presence == 0)
                break;

            len = ogs_pfcp_parse_sdf_filter(
                    &sdf_filter, &message->pdi.sdf_filter[i]);
            if (message->pdi.sdf_filter[i].len != len) {
                ogs_error("Invalid SDF Filter");
                break;
            }

            /* Check Previous SDF Filter ID */
            if (sdf_filter.bid) {
                oppsite_direction_rule = ogs_pfcp_rule_find_by_sdf_filter_id(
                            sess, sdf_filter.sdf_filter_id);

            }

            if (!oppsite_direction_rule && !sdf_filter.fd) {
                ogs_error("Not Supported SDF Filter [Flags:0x%x, Len:%d]",
                        sdf_filter.flags, message->pdi.sdf_filter[i].len);
                ogs_log_hexdump(OGS_LOG_ERROR,
                        message->pdi.sdf_filter[i].data,
                        message->pdi.sdf_filter[i].len);
                continue;
            }

            rule = ogs_pfcp_rule_add(pdr);
            ogs_assert(rule);

            /* Set All Flags (BID, FL, SPI, TTC, FD) */
            rule->flags = sdf_filter.flags;

            if (oppsite_direction_rule) {
                /* Copy oppsite direction rule and Swap */
                memcpy(&rule->ipfw, &oppsite_direction_rule->ipfw,
                        sizeof(rule->ipfw));
                ogs_ipfw_rule_swap(&rule->ipfw);
            }

            /* If BID, Store SDF Filter ID */
            if (rule->bid)
                rule->sdf_filter_id = sdf_filter.sdf_filter_id;

            /* If FD, Apply Flow-Description to the RULE */
            if (rule->fd) {
                rv = ogs_ipfw_compile_rule_buf(&rule->ipfw,
                        sdf_filter.flow_description,
                        sdf_filter.flow_description_len, buf);
                if (rv != OGS_OK) {
                    ogs_error("Cannot compile SDF filter [%.*s]",
                            (int)sdf_filter.flow_description_len,
                            sdf_filter.flow_description);
                    ogs_pfcp_rule_remove(rule);
                    continue;
                }
    /*
     *
     * TS29.244 Ch 5.2.1A.2A
     *
     * The UP function shall apply the SDF filter based on the Source Interface
     * of the PDR as follows (see also clause 8.2.5):
     *
     * - when the Source Interface is CORE, this indicates that the filter is
     *   for downlink data flow, so the UP function shall apply
     *   the Flow Description as is;
     *
     * - when the Source Interface is ACCESS, this indicates that the filter is
     *   for uplink data flow, so the UP function shall swap the source and
     *   destination address/port in the Flow Description;
     *
     * - when the Source Interface is CP-function or SGi-LAN,
     *   the UP function shall use the Flow Description as is.
     *
     *
     * Refer to lib/ipfw/ogs-ipfw.h
     * Issue #338
     *
     * <DOWNLINK>
     * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
     * RULE : Source <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> Destination <UE_IP> <UE_PORT>
     *
     * <UPLINK>
     * GX : permit out from <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT> to <UE_IP> <UE_PORT>
     * RULE : Source <UE_IP> <UE_PORT> Destination <P-CSCF_RTP_IP> <P-CSCF_RTP_PORT>
     */

                /* Uplink data flow */
                if (pdr->src_if == OGS_PFCP_INTERFACE_ACCESS)
                    ogs_ipfw_rule_swap(&rule->ipfw);
            }
        }
        if (buf)
            ogs_free(buf);

        if (message->pdi.network_instance.presence) {
            char dnn[OGS_MAX_DNN_LEN+1];

            if (ogs_fqdn_parse(dnn, message->pdi.network_instance.data,
                ogs_min(message->pdi.network_instance.len,
                    OGS_MAX_DNN_LEN)) > 0) {
                if (pdr->dnn)
                    ogs_free(pdr->dnn);
                pdr->dnn = ogs_strdup(dnn);
                ogs_assert(pdr->dnn);
            } else {
                ogs_error("Invalid pdi.network_instance [%d]",
                        message->pdi.network_instance.len);
                ogs_log_hexdump(OGS_LOG_ERROR,
                        message->pdi.network_instance.data,
                        message->pdi.network_instance.len);
            }
        }

        if (message->pdi.local_f_teid.presence) {
            ogs_pfcp_f_teid_t old_f_teid = pdr->f_teid;
            int old_f_teid_len = pdr->f_teid_len;
            bool old_chid = pdr->chid;
            uint8_t old_choose_id = pdr->choose_id;

            if (!message->pdi.local_f_teid.data ||
                !message->pdi.local_f_teid.len) {
                ogs_error("Invalid F-TEID");
                *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
                *offending_ie_value = OGS_PFCP_F_TEID_TYPE;
                return NULL;
            }

            /* Do not let CHOOSE-ID find this PDR's previous registration. */
            pdr->chid = false;
            pdr->choose_id = 0;

            memset(&pdr->f_teid, 0, sizeof(pdr->f_teid));
            pdr->f_teid_len =
                ogs_min(message->pdi.local_f_teid.len,
                        sizeof(pdr->f_teid));
            memcpy(&pdr->f_teid, message->pdi.local_f_teid.data,
                    pdr->f_teid_len);
            pdr->f_teid.teid = be32toh(pdr->f_teid.teid);

            /*
             * A later rejection keeps applied Updates. Register the new
             * tunnel now, so the surviving PDR and its lookup agree.
             */
            *cause_value = ogs_pfcp_object_teid_hash_set(type, pdr);
            if (*cause_value != OGS_PFCP_CAUSE_REQUEST_ACCEPTED) {
                ogs_error("Update PDR local F-TEID failed: "
                        "PDR-ID[%u] TEID[0x%x->0x%x] Cause[%u]; "
                        "restoring previous local F-TEID",
                        pdr->id, old_f_teid.teid,
                        pdr->f_teid.teid, *cause_value);
                /*
                 * Registration failure retains the old hash entry.
                 * Restore only the fields that describe that tunnel;
                 * other changes already applied are not rolled back.
                 */
                pdr->f_teid = old_f_teid;
                pdr->f_teid_len = old_f_teid_len;
                pdr->chid = old_chid;
                pdr->choose_id = old_choose_id;
                return NULL;
            }
            ogs_info("Updated PDR local F-TEID: PDR-ID[%u] TEID[0x%x->0x%x]",
                    pdr->id, old_f_teid.teid, pdr->f_teid.teid);
        }

        if (message->pdi.qfi.presence) {
            pdr->qfi = message->pdi.qfi.u8;
        }
    }

    if (message->outer_header_removal.presence) {
        pdr->outer_header_removal_len =
            ogs_min(message->outer_header_removal.len,
                    sizeof(pdr->outer_header_removal));
        memcpy(&pdr->outer_header_removal, message->outer_header_removal.data,
                pdr->outer_header_removal_len);
    }

    /*
     * The packet lookup uses the first matching PDR in the list
     * (TS 29.244 5.2.1), so move the PDR to its new position.
     *
     * If the value is the same, do not move the PDR. It would be placed
     * after the other PDRs with this value, and they would match first.
     */
    if (message->precedence.presence &&
        message->precedence.u32 != pdr->precedence)
        ogs_pfcp_pdr_reorder_by_precedence(pdr, message->precedence.u32);

    /*
     * TS 29.244 5.6.3: A URR ID or QER ID with length 0 requests to stop
     * applying all URRs or QERs for this PDR.
     *
     * Associating other rules through a URR ID or QER ID with a value is not
     * supported. ogs_pfcp_sess_clear_since_mark() relies on this.
     */
    if (message->urr_id.presence && message->urr_id.null_length)
        ogs_pfcp_pdr_deassociate_all_urrs(pdr);
    if (message->qer_id.presence && message->qer_id.null_length)
        ogs_pfcp_pdr_deassociate_qer(pdr);

    ogs_info("Apply Update PDR: PDR-ID[%u]", pdr->id);
    return pdr;
}

bool ogs_pfcp_handle_remove_pdr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_remove_pdr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return false;

    if (message->pdr_id.presence == 0) {
        ogs_error("No PDR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_PDR_ID_TYPE;
        return false;
    }

    /* An absent rule already satisfies Remove. Returning false here
     * would skip subsequent Remove IEs in the same request. */
    pdr = ogs_pfcp_pdr_find(sess, message->pdr_id.u16);
    if (!pdr) {
        ogs_warn("Remove PDR: PDR-ID[%u] not found", message->pdr_id.u16);
        return true;
    }

    ogs_info("Apply Remove PDR: PDR-ID[%u]", pdr->id);
    ogs_pfcp_pdr_remove(pdr);

    return true;
}

static bool parse_outer_header_creation(
        ogs_pfcp_outer_header_creation_t *target,
        ogs_pfcp_tlv_outer_header_creation_t *source,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_outer_header_creation_t parsed;
    uint32_t description_len, required_len;

    ogs_assert(target);
    ogs_assert(source);
    ogs_assert(cause_value);
    ogs_assert(offending_ie_value);

    /* The Outer Header Creation Description occupies the first 2 octets */
    description_len = offsetof(ogs_pfcp_outer_header_creation_t, teid);

    if (!source->data || source->len < description_len) {
        ogs_error("Invalid Outer Header Creation [data:%p,len:%d]",
                source->data, source->len);
        *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
        *offending_ie_value = OGS_PFCP_OUTER_HEADER_CREATION_TYPE;
        return false;
    }

    memset(&parsed, 0, sizeof(parsed));
    memcpy(&parsed, source->data, ogs_min(sizeof(parsed), source->len));

    /*
     * TS 29.244 8.2.56
     *
     * The TEID is present only when the description selects GTP-U/UDP/IPv4
     * or GTP-U/UDP/IPv6. For UDP/IPvX or IPvX the address follows the
     * description directly, and a port number or a C-TAG/S-TAG may follow.
     *
     * ogs_pfcp_outer_header_creation_t has a fixed layout that always
     * places the TEID right after the description, so it can only
     * represent GTP-U/UDP/IPv4, GTP-U/UDP/IPv6, or both together.
     * Reject every other combination rather than decoding it at the
     * wrong offsets.
     *
     * Mixing a GTP-U bit with a non-GTP-U one has to be rejected as
     * well: ogs_pfcp_outer_header_creation_to_ip() treats udp6 and ip6
     * as IPv6 selectors, so gtpu4|udp6 would be read as an IPv4v6
     * address while only the IPv4 part was validated and present.
     */
    if ((!parsed.gtpu4 && !parsed.gtpu6) ||
        parsed.udp4 || parsed.udp6 || parsed.ip4 || parsed.ip6 ||
        parsed.ctag || parsed.stag || parsed.ssm_c_teid) {
        ogs_error("Unsupported Outer Header Creation Description");
        ogs_log_hexdump(OGS_LOG_ERROR, source->data, source->len);
        *cause_value = OGS_PFCP_CAUSE_SERVICE_NOT_SUPPORTED;
        *offending_ie_value = OGS_PFCP_OUTER_HEADER_CREATION_TYPE;
        return false;
    }

    required_len = description_len + sizeof(parsed.teid);
    if (parsed.gtpu4)
        required_len += OGS_IPV4_LEN;
    if (parsed.gtpu6)
        required_len += OGS_IPV6_LEN;

    if (source->len < required_len) {
        ogs_error("Truncated Outer Header Creation [len:%d,required:%d]",
                source->len, required_len);
        ogs_log_hexdump(OGS_LOG_ERROR, source->data, source->len);
        *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
        *offending_ie_value = OGS_PFCP_OUTER_HEADER_CREATION_TYPE;
        return false;
    }

    parsed.teid = be32toh(parsed.teid);
    memcpy(target, &parsed, sizeof(*target));

    return true;
}

ogs_pfcp_far_t *ogs_pfcp_handle_create_far(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_create_far_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_tlv_forwarding_parameters_t *params;
    ogs_pfcp_far_id_t far_id;
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->far_id.presence == 0) {
        ogs_error("No FAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }
    far_id = message->far_id.u32;

    far = ogs_pfcp_far_find_or_add(sess, far_id);
    if (!far) {
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        ogs_error("Create FAR: Cannot allocate FAR-ID[%u] Cause[%u]",
                far_id, *cause_value);
        return NULL;
    }

    if (message->apply_action.presence == 0) {
        ogs_error("No Apply Action");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_APPLY_ACTION_TYPE;
        return NULL;
    }

    far->apply_action = message->apply_action.u16;

    /* Create replaces the forwarding parameters, including omitted IEs. */
    params = &message->forwarding_parameters;
    far->dst_if = params->presence && params->destination_interface.presence ?
        params->destination_interface.u8 : 0;
    far->dst_if_type_presence =
        params->presence && params->destination_interface_type.presence;
    far->dst_if_type = far->dst_if_type_presence ?
        params->destination_interface_type.u8 : 0;

    if (far->dnn) {
        ogs_free(far->dnn);
        far->dnn = NULL;
    }
    if (params->presence && params->network_instance.presence) {
        char dnn[OGS_MAX_DNN_LEN+1];

        if (ogs_fqdn_parse(dnn, params->network_instance.data,
                    ogs_min(params->network_instance.len,
                        OGS_MAX_DNN_LEN)) > 0) {
            far->dnn = ogs_strdup(dnn);
            ogs_assert(far->dnn);
        } else {
            ogs_error("Invalid forwarding_parameters.network_instance");
        }
    }

    memset(&far->outer_header_creation, 0, sizeof(far->outer_header_creation));
    far->outer_header_creation_len = 0;
    if (params->presence && params->outer_header_creation.presence) {
        if (!parse_outer_header_creation(&far->outer_header_creation,
                    &params->outer_header_creation,
                    cause_value, offending_ie_value))
            return NULL;
    }

    ogs_info("Apply Create FAR: FAR-ID[%u]", far->id);
    return far;
}

ogs_pfcp_far_t *ogs_pfcp_handle_update_far_flags(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_update_far_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->far_id.presence == 0) {
        ogs_error("No FAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }

    far = ogs_pfcp_far_find(sess, message->far_id.u32);
    if (!far) {
        ogs_error("Cannot find FAR-ID[%d] in PDR", message->far_id.u32);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }

    if (message->update_forwarding_parameters.presence) {

        if (message->update_forwarding_parameters.pfcpsmreq_flags.presence) {
            far->smreq_flags.value =
                message->update_forwarding_parameters.pfcpsmreq_flags.u8;
        }
    }

    return far;
}

ogs_pfcp_far_t *ogs_pfcp_handle_update_far(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_update_far_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->far_id.presence == 0) {
        ogs_error("No FAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }

    far = ogs_pfcp_far_find(sess, message->far_id.u32);
    if (!far) {
        ogs_error("Cannot find FAR-ID[%d] in PDR", message->far_id.u32);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return NULL;
    }

    if (message->apply_action.presence)
        far->apply_action = message->apply_action.u16;

    if (message->update_forwarding_parameters.presence) {
        if (message->update_forwarding_parameters.
                destination_interface.presence) {
            far->dst_if =
                message->update_forwarding_parameters.destination_interface.u8;
        }

        if (message->update_forwarding_parameters.destination_interface_type.
                presence) {
            far->dst_if_type_presence = true;
            far->dst_if_type = message->update_forwarding_parameters.
                destination_interface_type.u8;
        }

        if (message->update_forwarding_parameters.network_instance.presence) {
            char dnn[OGS_MAX_DNN_LEN+1];

            if (ogs_fqdn_parse(dnn,
                message->update_forwarding_parameters.network_instance.data,
                ogs_min(message->update_forwarding_parameters.
                    network_instance.len, OGS_MAX_DNN_LEN)) > 0) {
                if (far->dnn)
                    ogs_free(far->dnn);
                far->dnn = ogs_strdup(dnn);
                ogs_assert(far->dnn);
            } else {
                ogs_error("Invalid "
                        "update_forwarding_parameters.network_instance");
            }
        }

        if (message->update_forwarding_parameters.
                outer_header_creation.presence) {
            ogs_pfcp_tlv_outer_header_creation_t *outer_header_creation =
                &message->update_forwarding_parameters.outer_header_creation;
            ogs_pfcp_outer_header_creation_t old_outer_header_creation =
                far->outer_header_creation;

            if (parse_outer_header_creation(
                        &far->outer_header_creation, outer_header_creation,
                        cause_value, offending_ie_value) == false) {
                ogs_error("Update FAR Outer Header Creation rejected: "
                        "FAR-ID[%u] Cause[%u] Offending-IE[%u]",
                        far->id,
                        *cause_value, *offending_ie_value);
                return NULL;
            }

            /*
             * A later rejection keeps this Update. Move the GTP-U peer
             * and refresh the Error Indication lookup now, so the new
             * TEID is not sent to the previous peer after that rejection.
             */
            if (OGS_ERROR == ogs_pfcp_setup_far_gtpu_node(far)) {
                ogs_error("Update FAR GTP-U setup failed: "
                        "FAR-ID[%u] TEID[0x%x->0x%x] Cause[%u]; "
                        "restoring previous Outer Header Creation",
                        far->id,
                        old_outer_header_creation.teid,
                        far->outer_header_creation.teid,
                        OGS_PFCP_CAUSE_SYSTEM_FAILURE);
                /*
                 * Setup failure leaves the previous peer in place.
                 * Restore its tunnel description, not the whole Update.
                 */
                far->outer_header_creation = old_outer_header_creation;
                *cause_value = OGS_PFCP_CAUSE_SYSTEM_FAILURE;
                *offending_ie_value = 0;
                return NULL;
            }

            if (far->gnode)
                ogs_pfcp_far_f_teid_hash_set(far);
            ogs_info("Updated FAR GTP-U tunnel: "
                    "FAR-ID[%u] TEID[0x%x->0x%x]",
                    far->id, old_outer_header_creation.teid,
                    far->outer_header_creation.teid);
        }
    }

    ogs_info("Apply Update FAR: FAR-ID[%u]", far->id);
    return far;
}

bool ogs_pfcp_handle_remove_far(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_remove_far_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return false;

    if (message->far_id.presence == 0) {
        ogs_error("No FAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_FAR_ID_TYPE;
        return false;
    }

    far = ogs_pfcp_far_find(sess, message->far_id.u32);
    if (!far) {
        ogs_warn("Remove FAR: FAR-ID[%u] not found", message->far_id.u32);
        return true;
    }

    /*
     * Remove PDR is processed first. Refuse this Remove while any PDR still
     * references the FAR, so a surviving PDR cannot point to freed storage.
     */
    ogs_list_for_each(&sess->pdr_list, pdr) {
        if (pdr->far == far) {
            ogs_error("Reject Remove FAR: FAR-ID[%u] "
                    "still referenced by PDR-ID[%u] Cause[%u]",
                    far->id, pdr->id,
                    OGS_PFCP_CAUSE_REQUEST_REJECTED);
            *cause_value = OGS_PFCP_CAUSE_REQUEST_REJECTED;
            *offending_ie_value = 0;
            return false;
        }
    }

    ogs_info("Apply Remove FAR: FAR-ID[%u]", far->id);
    ogs_pfcp_far_remove(far);

    return true;
}

ogs_pfcp_qer_t *ogs_pfcp_handle_create_qer(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_create_qer_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    int rv;
    ogs_pfcp_qer_id_t qer_id;
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->qer_id.presence == 0) {
        ogs_error("No QER-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
        return NULL;
    }
    qer_id = message->qer_id.u32;

    qer = ogs_pfcp_qer_find_or_add(sess, qer_id);
    if (!qer) {
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
        ogs_error("Create QER: Cannot allocate QER-ID[%u] Cause[%u]",
                qer_id, *cause_value);
        return NULL;
    }

    if (message->gate_status.presence == 0) {
        ogs_error("No Gate Status");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_APPLY_ACTION_TYPE;
        return NULL;
    }

    qer->gate_status.value = message->gate_status.u8;

    memset(&qer->mbr, 0, sizeof(qer->mbr));
    memset(&qer->gbr, 0, sizeof(qer->gbr));

    if (message->maximum_bitrate.presence) {
        rv = ogs_pfcp_parse_bitrate(&qer->mbr, &message->maximum_bitrate);
        if (rv != OGS_PFCP_BITRATE_LEN) {
            ogs_error("MBR: ogs_pfcp_parse_bitrate() failed");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_MBR_TYPE;
            return NULL;
        }
    }

    if (message->guaranteed_bitrate.presence) {
        rv = ogs_pfcp_parse_bitrate(&qer->gbr, &message->guaranteed_bitrate);
        if (rv != OGS_PFCP_BITRATE_LEN) {
            ogs_error("GBR: ogs_pfcp_parse_bitrate() failed");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_GBR_TYPE;
            return NULL;
        }
    }

    qer->qfi = 0;

    if (message->qos_flow_identifier.presence)
        qer->qfi = message->qos_flow_identifier.u8;

    ogs_info("Apply Create QER: QER-ID[%u]", qer->id);
    return qer;
}

ogs_pfcp_qer_t *ogs_pfcp_handle_update_qer(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_update_qer_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    int rv;
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->qer_id.presence == 0) {
        ogs_error("No QER-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
        return NULL;
    }

    qer = ogs_pfcp_qer_find(sess, message->qer_id.u32);
    if (!qer) {
        ogs_error("Cannot find QER-ID[%d] in PDR", message->qer_id.u32);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
        return NULL;
    }

    if (message->maximum_bitrate.presence) {
        rv = ogs_pfcp_parse_bitrate(&qer->mbr, &message->maximum_bitrate);
        if (rv != OGS_PFCP_BITRATE_LEN) {
            ogs_error("MBR: ogs_pfcp_parse_bitrate() failed");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_MBR_TYPE;
            return NULL;
        }
    }
    if (message->guaranteed_bitrate.presence) {
        rv = ogs_pfcp_parse_bitrate(&qer->gbr, &message->guaranteed_bitrate);
        if (rv != OGS_PFCP_BITRATE_LEN) {
            ogs_error("GBR: ogs_pfcp_parse_bitrate() failed");
            *cause_value = OGS_PFCP_CAUSE_INVALID_LENGTH;
            *offending_ie_value = OGS_PFCP_GBR_TYPE;
            return NULL;
        }
    }

    ogs_info("Apply Update QER: QER-ID[%u]", qer->id);
    return qer;
}

bool ogs_pfcp_handle_remove_qer(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_remove_qer_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return false;

    if (message->qer_id.presence == 0) {
        ogs_error("No QER-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_QER_ID_TYPE;
        return false;
    }

    qer = ogs_pfcp_qer_find(sess, message->qer_id.u32);
    if (!qer) {
        ogs_warn("Remove QER: QER-ID[%u] not found", message->qer_id.u32);
        return true;
    }

    /* A surviving PDR must not outlive its referenced QER. */
    ogs_list_for_each(&sess->pdr_list, pdr) {
        if (pdr->qer == qer) {
            ogs_error("Reject Remove QER: QER-ID[%u] "
                    "still referenced by PDR-ID[%u] Cause[%u]",
                    qer->id, pdr->id,
                    OGS_PFCP_CAUSE_REQUEST_REJECTED);
            *cause_value = OGS_PFCP_CAUSE_REQUEST_REJECTED;
            *offending_ie_value = 0;
            return false;
        }
    }

    ogs_info("Apply Remove QER: QER-ID[%u]", qer->id);
    ogs_pfcp_qer_remove(qer);

    return true;
}

ogs_pfcp_bar_t *ogs_pfcp_handle_create_bar(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_create_bar_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->bar_id.presence == 0) {
        ogs_error("No BAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_BAR_ID_TYPE;
        return NULL;
    }

    if (sess->bar) {
        /* An existing BAR's replacement is retained on later rejection. */
        ogs_error("Replace BAR: BAR-ID[%u->%u]",
                sess->bar->id, message->bar_id.u8);
        ogs_pfcp_bar_delete(sess->bar);
    }

    ogs_pfcp_bar_new(sess);
    ogs_assert(sess->bar);

    sess->bar->id = message->bar_id.u8;

    ogs_info("Apply Create BAR: BAR-ID[%u]", sess->bar->id);
    return sess->bar;
}

bool ogs_pfcp_handle_remove_bar(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_remove_bar_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return false;

    if (message->bar_id.presence == 0) {
        ogs_error("No BAR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_BAR_ID_TYPE;
        return false;
    }

    if (sess->bar && sess->bar->id == message->bar_id.u8) {
        ogs_info("Apply Remove BAR: BAR-ID[%u]", sess->bar->id);
        ogs_pfcp_bar_delete(sess->bar);
        return true;
    }

    ogs_error("[%p] Unknown BAR-ID[%d]", sess->bar, message->bar_id.u8);
    *cause_value = OGS_PFCP_CAUSE_SESSION_CONTEXT_NOT_FOUND;
    return false;
}

ogs_pfcp_urr_t *ogs_pfcp_handle_create_urr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_create_urr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    int16_t decoded;
    ogs_pfcp_urr_id_t urr_id;
    ogs_pfcp_urr_t *urr = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->urr_id.presence == 0) {
        ogs_error("No URR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        return NULL;
    }
    urr_id = message->urr_id.u32;

    /* A standalone Create URR bypasses the range check in Create PDR.
     * Usage reporting on session deletion requires an ID in this range. */
    if (urr_id == 0 || urr_id > OGS_MAX_NUM_OF_URR) {
        ogs_error("Invalid URR-ID %u (valid range: 1..%d) "
                "in PFCP message",
                urr_id, OGS_MAX_NUM_OF_URR);
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        return NULL;
    }

    urr = ogs_pfcp_urr_find_or_add(sess, urr_id);
    if (!urr) {
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        ogs_error("Create URR: Cannot allocate URR-ID[%u] Cause[%u]",
                urr_id, *cause_value);
        return NULL;
    }

    if (message->measurement_method.presence == 0) {
        ogs_error("No Measurement Method");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_MEASUREMENT_METHOD_TYPE;
        return NULL;
    }

    if (message->reporting_triggers.presence == 0) {
        ogs_error("No Reporting Triggers");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_REPORTING_TRIGGERS_TYPE;
        return NULL;
    }

    urr->meas_method = message->measurement_method.u8;
    urr->rep_triggers.reptri_5 = (message->reporting_triggers.u24 >> 16) & 0xFF;
    urr->rep_triggers.reptri_6 = (message->reporting_triggers.u24 >> 8) & 0xFF;
    urr->rep_triggers.reptri_7 = message->reporting_triggers.u24 & 0xFF;

    /* Create supplies the complete configuration. An omitted or
     * inapplicable measurement must not retain a previous value. */
    urr->meas_period = message->measurement_period.presence ?
        message->measurement_period.u32 : 0;

    if (message->volume_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_VOLUME)) {
        decoded = ogs_pfcp_parse_volume(
                &urr->vol_threshold, &message->volume_threshold);
        if (message->volume_threshold.len != decoded) {
            ogs_error("Invalid Volume Threshold");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_VOLUME_THRESHOLD_TYPE;
            return NULL;
        }
    } else {
        memset(&urr->vol_threshold, 0, sizeof(urr->vol_threshold));
    }

    if (message->volume_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_VOLUME)) {
        decoded = ogs_pfcp_parse_volume(
                &urr->vol_quota, &message->volume_quota);
        if (message->volume_quota.len != decoded) {
            ogs_error("Invalid Volume Quota");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_VOLUME_QUOTA_TYPE;
            return NULL;
        }
    } else {
        memset(&urr->vol_quota, 0, sizeof(urr->vol_quota));
    }

    urr->event_threshold = message->event_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_EVENT) ?
        message->event_threshold.u32 : 0;
    urr->event_quota = message->event_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_EVENT) ?
        message->event_quota.u32 : 0;
    urr->time_threshold = message->time_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_DURATION) ?
        message->time_threshold.u32 : 0;
    urr->time_quota = message->time_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_DURATION) ?
        message->time_quota.u32 : 0;
    urr->quota_holding_time = message->quota_holding_time.presence ?
        message->quota_holding_time.u32 : 0;

    if (message->dropped_dl_traffic_threshold.presence) {
        decoded = ogs_pfcp_parse_dropped_dl_traffic_threshold(
                &urr->dropped_dl_traffic_threshold,
                &message->dropped_dl_traffic_threshold);
        if (message->dropped_dl_traffic_threshold.len != decoded) {
            ogs_error("Invalid Dropped DL Traffic Threshold");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_DROPPED_DL_TRAFFIC_THRESHOLD_TYPE;
            return NULL;
        }
    } else {
        memset(&urr->dropped_dl_traffic_threshold, 0,
                sizeof(urr->dropped_dl_traffic_threshold));
    }

    urr->quota_validity_time = message->quota_validity_time.presence ?
        message->quota_validity_time.u32 : 0;
    urr->meas_info.octet5 = message->measurement_information.presence &&
        message->measurement_information.len >= 1 ?
        *(uint8_t *)message->measurement_information.data : 0;

    ogs_info("Apply Create URR: URR-ID[%u]", urr->id);
    return urr;
}

ogs_pfcp_urr_t *ogs_pfcp_handle_update_urr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_update_urr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    int16_t decoded;
    ogs_pfcp_urr_t *urr = NULL;

    ogs_assert(message);
    ogs_assert(sess);

    if (message->presence == 0)
        return NULL;

    if (message->urr_id.presence == 0) {
        ogs_error("No URR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        return NULL;
    }

    urr = ogs_pfcp_urr_find(sess, message->urr_id.u32);
    if (!urr) {
        ogs_error("Cannot find URR-ID[%d] in PDR", message->urr_id.u32);
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        return NULL;
    }

    if (message->measurement_method.presence)
        urr->meas_method = message->measurement_method.u8;

    if (message->reporting_triggers.presence) {
        urr->rep_triggers.reptri_5 = (message->reporting_triggers.u24 >> 16) & 0xFF;
        urr->rep_triggers.reptri_6 = (message->reporting_triggers.u24 >> 8) & 0xFF;
        urr->rep_triggers.reptri_7 = message->reporting_triggers.u24 & 0xFF;
    }

    if (message->measurement_period.presence) {
        urr->meas_period = message->measurement_period.u32;
    }

    if (message->volume_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_VOLUME)) {
        decoded = ogs_pfcp_parse_volume(
                &urr->vol_threshold, &message->volume_threshold);
        if (message->volume_threshold.len != decoded) {
            ogs_error("Invalid Volume Threshold");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_VOLUME_THRESHOLD_TYPE;
            return NULL;
        }
    }

    if (message->volume_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_VOLUME)) {
        decoded = ogs_pfcp_parse_volume(
                &urr->vol_quota, &message->volume_quota);
        if (message->volume_quota.len != decoded) {
            ogs_error("Invalid Volume Quota");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_VOLUME_QUOTA_TYPE;
            return NULL;
        }
    }

    if (message->event_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_EVENT)) {
        urr->event_threshold = message->event_threshold.u32;
    }

    if (message->event_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_EVENT)) {
        urr->event_quota = message->event_quota.u32;
    }

    if (message->time_threshold.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_DURATION)) {
        urr->time_threshold = message->time_threshold.u32;
    }

    if (message->time_quota.presence &&
        (urr->meas_method & OGS_PFCP_MEASUREMENT_METHOD_DURATION)) {
        urr->time_quota = message->time_quota.u32;
    }

    if (message->quota_holding_time.presence) {
        urr->quota_holding_time = message->quota_holding_time.u32;
    }

    if (message->dropped_dl_traffic_threshold.presence) {
        decoded = ogs_pfcp_parse_dropped_dl_traffic_threshold(
                &urr->dropped_dl_traffic_threshold,
                &message->dropped_dl_traffic_threshold);
        if (message->dropped_dl_traffic_threshold.len != decoded) {
            ogs_error("Invalid Dropped DL Traffic Threshold");
            *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
            *offending_ie_value = OGS_PFCP_DROPPED_DL_TRAFFIC_THRESHOLD_TYPE;
            return NULL;
        }
    }

    if (message->quota_validity_time.presence) {
        urr->quota_validity_time = message->quota_validity_time.u32;
    }

    if (message->measurement_information.presence &&
        message->measurement_information.len >= 1) {
        urr->meas_info.octet5 = *((unsigned char *)message->measurement_information.data);
    }

    ogs_info("Apply Update URR: URR-ID[%u]", urr->id);
    return urr;
}

bool ogs_pfcp_handle_remove_urr(ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_remove_urr_t *message,
        uint8_t *cause_value, uint8_t *offending_ie_value)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    int i;

    ogs_assert(sess);
    ogs_assert(message);

    if (message->presence == 0)
        return false;

    if (message->urr_id.presence == 0) {
        ogs_error("No URR-ID");
        *cause_value = OGS_PFCP_CAUSE_MANDATORY_IE_MISSING;
        *offending_ie_value = OGS_PFCP_URR_ID_TYPE;
        return false;
    }

    urr = ogs_pfcp_urr_find(sess, message->urr_id.u32);
    if (!urr) {
        ogs_warn("Remove URR: URR-ID[%u] not found", message->urr_id.u32);
        return true;
    }

    /* Check every association before freeing a URR used by a live PDR. */
    ogs_list_for_each(&sess->pdr_list, pdr) {
        for (i = 0; i < pdr->num_of_urr; i++) {
            if (pdr->urr[i] == urr) {
                ogs_error("Reject Remove URR: URR-ID[%u] "
                        "still referenced by PDR-ID[%u] Cause[%u]",
                        urr->id, pdr->id,
                        OGS_PFCP_CAUSE_REQUEST_REJECTED);
                *cause_value = OGS_PFCP_CAUSE_REQUEST_REJECTED;
                *offending_ie_value = 0;
                return false;
            }
        }
    }

    ogs_info("Apply Remove URR: URR-ID[%u]", urr->id);
    ogs_pfcp_urr_remove(urr);

    return true;
}
