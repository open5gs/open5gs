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

#include "sbi-path.h"
#include "nnrf-handler.h"

void pcf_nnrf_handle_nf_discover(
        ogs_sbi_xact_t *xact, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_object_t *sbi_object = NULL;
    ogs_pool_id_t sbi_object_id = OGS_INVALID_POOL_ID;
    OpenAPI_service_name_e service_name = OpenAPI_service_name_NULL;
    ogs_sbi_discovery_option_t *discovery_option = NULL;

    pcf_ue_sm_t *pcf_ue_sm = NULL;
    pcf_ue_am_t *pcf_ue_am = NULL;
    pcf_sess_t *sess = NULL;

    OpenAPI_nf_type_e target_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_nf_type_e requester_nf_type = OpenAPI_nf_type_NULL;
    OpenAPI_search_result_t *SearchResult = NULL;

    ogs_assert(recvmsg);
    ogs_assert(xact);
    service_name = xact->service_name;
    ogs_assert(service_name);
    target_nf_type = ogs_sbi_service_name_to_nf_type(service_name);
    ogs_assert(target_nf_type);
    requester_nf_type = xact->requester_nf_type;
    ogs_assert(requester_nf_type);

    sbi_object_id = xact->sbi_object_id;
    ogs_assert(sbi_object_id >= OGS_MIN_POOL_ID &&
            sbi_object_id <= OGS_MAX_POOL_ID);

    discovery_option = xact->discovery_option;

    SearchResult = recvmsg->SearchResult;
    if (!SearchResult) {
        ogs_error("No SearchResult");
        return;
    }
    if (!SearchResult->validity_period) {
        ogs_error("No SearchResult->validity_period");
        return;
    }
    if (!SearchResult->nf_instances) {
        ogs_error("No SearchResult->nf_instances");
        return;
    }

    /*
     * If the context disappeared during discovery, leave the transaction
     * to CLIENT_WAIT so it can reply to the original SBI stream.
     */
    if (xact->sbi_object_type == OGS_SBI_OBJ_UE_TYPE) {
        pcf_ue_am = pcf_ue_am_find_by_id(sbi_object_id);
        if (!pcf_ue_am) {
            ogs_error("UE context [%d] has already been removed", sbi_object_id);
            return;
        }
        sbi_object = &pcf_ue_am->sbi;
    } else if (xact->sbi_object_type == OGS_SBI_OBJ_SESS_TYPE) {
        sess = pcf_sess_find_by_id(sbi_object_id);
        if (!sess) {
            ogs_error("Session [%d] has already been removed", sbi_object_id);
            return;
        }
        sbi_object = &sess->sbi;
        pcf_ue_sm = pcf_ue_sm_find_by_id(sess->pcf_ue_sm_id);
        ogs_assert(pcf_ue_sm);
    } else {
        ogs_fatal("(NF discover) Not implemented [%s:%d]",
                OpenAPI_service_name_ToString(service_name),
                xact->sbi_object_type);
        ogs_assert_if_reached();
    }

    ogs_nnrf_disc_handle_nf_discover_search_result(SearchResult);

    nf_instance = ogs_sbi_nf_instance_find_by_discovery_param(
                    target_nf_type, requester_nf_type, discovery_option);
    if (!nf_instance) {
        ogs_error("[%s:%s:%d] (NF discover) No [%s:%s]",
                    pcf_ue_am ? pcf_ue_am->supi : "Unknown",
                    pcf_ue_sm ? pcf_ue_sm->supi : "Unknown",
                    sess ? sess->psi : 0,
                    OpenAPI_service_name_ToString(service_name),
                    OpenAPI_nf_type_ToString(requester_nf_type));

        /* If BSF is not reachable, we ignore NBSF_MANAGMENT service */
        if (service_name == OpenAPI_service_name_nbsf_management) {
            ogs_sbi_stream_t *stream = NULL;
            ogs_pool_id_t stream_id = xact->assoc_stream_id;

            ogs_assert(stream_id >= OGS_MIN_POOL_ID &&
                    stream_id <= OGS_MAX_POOL_ID);

            /*
             * Remove the transaction before sending the response.
             * Sending the response can close the stream, and closing
             * the stream removes the transaction attached to it.
             */
            ogs_sbi_xact_remove(xact);

            stream = ogs_sbi_stream_find_by_id(stream_id);
            if (!stream) {
                ogs_warn("Associated SBI stream has already been removed [%d]",
                        stream_id);
                return;
            }

            /* Send Response for SM Policy Association establishment */
            ogs_expect(true ==
                    pcf_sbi_send_smpolicycontrol_create_response(sess, stream));
        }
        return;
    }

    OGS_SBI_SETUP_NF_INSTANCE(
            sbi_object->service_name_array[service_name], nf_instance);

    ogs_assert(xact->request);
    ogs_expect(true == pcf_sbi_send_request(nf_instance, xact));
}
