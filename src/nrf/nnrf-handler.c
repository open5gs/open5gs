/*
 * Copyright (C) 2019-2024 by Sukchan Lee <acetcom@gmail.com>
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

#include "nnrf-handler.h"
#include "sbi-path.h"

static int discover_handler(
        int status, ogs_sbi_response_t *response, void *data);
static void handle_nf_discover_search_result(
        OpenAPI_search_result_t *SearchResult);

/*
 * Release only resources owned by the profile. The temporary instance
 * borrows the registration ID and has no pool entry or FSM of its own.
 */
static void clear_nf_profile(ogs_sbi_nf_instance_t *nf_instance)
{
    ogs_sbi_nf_service_remove_all(nf_instance);
    ogs_sbi_nf_info_remove_all(&nf_instance->nf_info_list);
    ogs_sbi_nf_instance_clear(nf_instance);

    /* Removing services drops their client references. The instance
     * holds a separate reference, even when it shares the same client. */
    if (nf_instance->client) {
        ogs_sbi_client_remove(nf_instance->client);
        nf_instance->client = NULL;
    }
}

/*
 * Transfer ownership of the validated profile to the registered instance.
 * Keep its ID, pool entry, FSM and timers. Do not clear the source afterwards.
 */
static void move_nf_profile(ogs_sbi_nf_instance_t *nf_instance,
        ogs_sbi_nf_instance_t *candidate)
{
    ogs_sbi_nf_service_t *service = NULL;

    clear_nf_profile(nf_instance);

    nf_instance->nf_type = candidate->nf_type;
    nf_instance->nf_status = candidate->nf_status;
    nf_instance->time.heartbeat_interval = candidate->time.heartbeat_interval;
    nf_instance->priority = candidate->priority;
    nf_instance->capacity = candidate->capacity;
    nf_instance->load = candidate->load;
    nf_instance->fqdn = candidate->fqdn;
    nf_instance->client = candidate->client;

    nf_instance->num_of_plmn_id = candidate->num_of_plmn_id;
    memcpy(nf_instance->plmn_id, candidate->plmn_id,
            sizeof(nf_instance->plmn_id));
    nf_instance->num_of_ipv4 = candidate->num_of_ipv4;
    memcpy(nf_instance->ipv4, candidate->ipv4, sizeof(nf_instance->ipv4));
    nf_instance->num_of_ipv6 = candidate->num_of_ipv6;
    memcpy(nf_instance->ipv6, candidate->ipv6, sizeof(nf_instance->ipv6));
    nf_instance->num_of_allowed_nf_type = candidate->num_of_allowed_nf_type;
    memcpy(nf_instance->allowed_nf_type, candidate->allowed_nf_type,
            sizeof(nf_instance->allowed_nf_type));
    nf_instance->num_of_s_nssai = candidate->num_of_s_nssai;
    memcpy(nf_instance->s_nssai, candidate->s_nssai,
            sizeof(nf_instance->s_nssai));
    nf_instance->num_of_allowed_nssai = candidate->num_of_allowed_nssai;
    memcpy(nf_instance->allowed_nssai, candidate->allowed_nssai,
            sizeof(nf_instance->allowed_nssai));

    nf_instance->nf_info_list = candidate->nf_info_list;
    nf_instance->nf_service_list = candidate->nf_service_list;

    /* Each service must refer to the registered instance before the
     * temporary instance goes out of scope. */
    ogs_list_for_each(&nf_instance->nf_service_list, service)
        service->nf_instance = nf_instance;
}

/**
 * Handles NF registration in NRF. Validates the PLMN-ID against configured
 * serving PLMN-IDs and registers the NF instance if valid.
 *
 * @param nf_instance The NF instance being registered.
 * @param stream The SBI stream for communication.
 * @param recvmsg The received SBI message.
 * @return true if registration is successful; otherwise, false.
 */
bool nrf_nnrf_handle_nf_register(ogs_sbi_nf_instance_t *nf_instance,
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    int status;
    ogs_sbi_response_t *response = NULL;

    OpenAPI_nf_profile_t *NFProfile = NULL;
    ogs_sbi_nf_instance_t candidate;

    OpenAPI_lnode_t *node = NULL;
    bool plmn_valid = false;
    int i;

    ogs_assert(nf_instance);
    ogs_assert(stream);
    ogs_assert(recvmsg);

    NFProfile = recvmsg->NFProfile;
    if (!NFProfile) {
        ogs_error("No NFProfile");
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No NFProfile", NULL, NULL));
        return false;
    }

    if (!NFProfile->nf_instance_id) {
        ogs_error("No NFProfile.NFInstanceId");
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No NFProfile.NFInstanceId", NULL, NULL));
        return false;
    }

    if (ogs_strcasecmp(nf_instance->id, NFProfile->nf_instance_id) != 0) {
        ogs_error("NFInstanceId mismatch [%s:%s]",
                nf_instance->id, NFProfile->nf_instance_id);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "NFInstanceId mismatch",
                NFProfile->nf_instance_id, NULL));
        return false;
    }

    if (!NFProfile->nf_type) {
        ogs_error("No NFProfile.NFType");
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No NFProfile.NFType", NULL, NULL));
        return false;
    }

    if (!NFProfile->nf_status) {
        ogs_error("No NFProfile.NFStatus");
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No NFProfile.NFStatus", NULL, NULL));
        return false;
    }

    /*
     * Reject non-positive heartBeatTimer before it reaches the timer layer.
     *
     * A non-positive value would otherwise be stored as-is in
     * nf_instance->time.heartbeat_interval and later passed to
     * ogs_timer_start(), where ogs_assert(duration) aborts the NRF
     * (heartBeatTimer == -no_heartbeat_margin yields a zero duration),
     * or schedules an already-expired timer for other negative values.
     */
    if (NFProfile->is_heart_beat_timer == true &&
            NFProfile->heart_beat_timer <= 0) {
        ogs_error("Invalid heartBeatTimer [%d]",
                NFProfile->heart_beat_timer);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "Invalid heartBeatTimer", NULL, NULL));
        return false;
    }

    /* Validate the PLMN-ID against configured serving PLMN-IDs */
    if (NFProfile->plmn_list) {
        /* Set PLMN status to invalid */
        plmn_valid = false;

        if (ogs_local_conf()->num_of_serving_plmn_id > 0 && NFProfile->plmn_list) {
            OpenAPI_list_for_each(NFProfile->plmn_list, node) {
                OpenAPI_plmn_id_t *PlmnId = node->data;
                if (PlmnId == NULL) {
                    continue;
                }
                for (i = 0; i < ogs_local_conf()->num_of_serving_plmn_id; i++) {
                    if (ogs_sbi_compare_plmn_list(
                                &ogs_local_conf()->serving_plmn_id[i],
                                PlmnId) == true) {
                        plmn_valid = true;
                        break;
                    }
                }
                if (plmn_valid) {
                    break;
                }
            }
        }

        /* Reject the registration if PLMN-ID is invalid */
        if (!plmn_valid) {
            ogs_error("PLMN-ID in NFProfile is not allowed");
            ogs_assert(true == ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                "PLMN-ID not allowed", NULL, NULL));
            return false;
        }
    }

    /*
     * TS 29.510, 5.2.2.3.1: PUT replaces the complete profile.
     * The profile parser updates its argument as it goes and may fail
     * after adding services or NF information. Build the new profile
     * separately so that a rejected PUT leaves the old profile intact.
     *
     * On failure, release only the candidate's resources. The caller
     * still needs nf_instance->sm after this handler returns. For an
     * initial registration the FSM dispatcher removes the instance
     * after the transition to nrf_nf_state_exception. For a replacement
     * the FSM keeps the existing registration.
     */
    memset(&candidate, 0, sizeof(candidate));
    candidate.id = nf_instance->id; /* Borrowed for logging */
    candidate.priority = OGS_SBI_DEFAULT_PRIORITY;
    candidate.capacity = OGS_SBI_DEFAULT_CAPACITY;
    candidate.load = OGS_SBI_DEFAULT_LOAD;
    /* Use the configured interval unless the profile supplies one. */
    candidate.time.heartbeat_interval =
            ogs_local_conf()->time.nf_instance.heartbeat_interval;

    if (!ogs_nnrf_nfm_handle_nf_profile(&candidate, NFProfile)) {
        ogs_error("[%s] Cannot build NFProfile [type:%s]",
                nf_instance->id, OpenAPI_nf_type_ToString(NFProfile->nf_type));
        clear_nf_profile(&candidate);
        ogs_assert(true == ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                "Invalid NFProfile", NFProfile->nf_instance_id, NULL));
        return false;
    }

    /*
     * Either the instance or one of its services must have a usable
     * client. Check the candidate after association so that a client
     * retained by the previous registration cannot satisfy this check.
     */
    ogs_sbi_client_associate(&candidate);
    if (!nf_instance_has_usable_client(&candidate)) {
        ogs_error("[%s] NFProfile has no usable endpoint [type:%s]",
                candidate.id, OpenAPI_nf_type_ToString(candidate.nf_type));
        clear_nf_profile(&candidate);
        ogs_assert(true == ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                "NFProfile has no usable endpoint", nf_instance->id, NULL));
        return false;
    }

    /*
     * TS 29.510, Table 6.1.6.2.2-1: Definition of type NFProfile
     * If the NF omits plmnList, assume the PLMNs served by the NRF.
     */
    if (ogs_local_conf()->num_of_serving_plmn_id && !NFProfile->plmn_list) {
        memcpy(candidate.plmn_id, ogs_local_conf()->serving_plmn_id,
                sizeof(candidate.plmn_id));
        candidate.num_of_plmn_id = ogs_local_conf()->num_of_serving_plmn_id;
    }

    /* Validation is complete. The registered instance now takes ownership
     * of the addresses, clients, services and NF information. */
    move_nf_profile(nf_instance, &candidate);

    switch (nf_instance->nf_type) {
    case OpenAPI_nf_type_SEPP:
        ogs_sbi_self()->sepp_instance = nf_instance;
        break;
    case OpenAPI_nf_type_SCP:
        ogs_sbi_self()->scp_instance = nf_instance;
        break;
    default:
        break;
    }

    if (OGS_FSM_CHECK(&nf_instance->sm, nrf_nf_state_will_register)) {
        recvmsg->http.location = recvmsg->h.uri;
        status = OGS_SBI_HTTP_STATUS_CREATED;
    } else if (OGS_FSM_CHECK(&nf_instance->sm, nrf_nf_state_registered)) {
        status = OGS_SBI_HTTP_STATUS_OK;
    } else
        ogs_assert_if_reached();

    /*
     * TS29.510
     * Annex B (normative):NF Profile changes in NFRegister and NFUpdate
     * (NF Profile Complete Replacement) responses
     */
    if (NFProfile->is_nf_profile_changes_support_ind == true &&
        NFProfile->nf_profile_changes_support_ind == true) {

        OpenAPI_nf_profile_t NFProfileChanges;
        ogs_sbi_message_t sendmsg;

        OpenAPI_plmn_id_t *PlmnId = NULL;
        OpenAPI_lnode_t *node = NULL;

        memset(&NFProfileChanges, 0, sizeof(NFProfileChanges));
        NFProfileChanges.nf_instance_id = NFProfile->nf_instance_id;
        NFProfileChanges.nf_type = NFProfile->nf_type;
        NFProfileChanges.nf_status = NFProfile->nf_status;
        if (NFProfile->is_heart_beat_timer == false) {
            if (nf_instance->time.heartbeat_interval) {
                NFProfileChanges.is_heart_beat_timer = true;
                NFProfileChanges.heart_beat_timer =
                    nf_instance->time.heartbeat_interval;
            }
        }
        NFProfileChanges.is_nf_profile_changes_ind = true;
        NFProfileChanges.nf_profile_changes_ind = true;

        if (ogs_local_conf()->num_of_serving_plmn_id &&
                NFProfile->plmn_list == NULL) {
            OpenAPI_list_t *PlmnIdList = NULL;

            PlmnIdList = OpenAPI_list_create();
            ogs_assert(PlmnIdList);

            for (i = 0; i < ogs_local_conf()->num_of_serving_plmn_id; i++) {
                PlmnId = ogs_sbi_build_plmn_id(
                        &ogs_local_conf()->serving_plmn_id[i]);
                ogs_assert(PlmnId);
                OpenAPI_list_add(PlmnIdList, PlmnId);
            }

            if (PlmnIdList->count)
                NFProfileChanges.plmn_list = PlmnIdList;
            else
                OpenAPI_list_free(PlmnIdList);
        }

        memset(&sendmsg, 0, sizeof(sendmsg));
        sendmsg.http.location = recvmsg->http.location;
        sendmsg.NFProfile = &NFProfileChanges;

        response = ogs_sbi_build_response(&sendmsg, status);

        OpenAPI_list_for_each(NFProfileChanges.plmn_list, node) {
            PlmnId = node->data;
            if (PlmnId)
                ogs_sbi_free_plmn_id(PlmnId);
        }
        OpenAPI_list_free(NFProfileChanges.plmn_list);

    } else {

        if (NFProfile->is_heart_beat_timer == false) {
            if (nf_instance->time.heartbeat_interval) {
                NFProfile->is_heart_beat_timer = true;
                NFProfile->heart_beat_timer =
                    nf_instance->time.heartbeat_interval;
            }
        }

        response = ogs_sbi_build_response(recvmsg, status);

    }

    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    return true;
}

bool nrf_nnrf_handle_nf_update(ogs_sbi_nf_instance_t *nf_instance,
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_response_t *response = NULL;
    OpenAPI_list_t *PatchItemList = NULL;
    OpenAPI_lnode_t *node;

    ogs_assert(nf_instance);
    ogs_assert(stream);
    ogs_assert(recvmsg);

    cJSON *plmn_array = NULL, *plmn_item = NULL;
    bool plmn_valid = false;
    int i;

    SWITCH(recvmsg->h.method)
    CASE(OGS_SBI_HTTP_METHOD_PUT)
        return nrf_nnrf_handle_nf_register(
                nf_instance, stream, recvmsg);

    CASE(OGS_SBI_HTTP_METHOD_PATCH)
        PatchItemList = recvmsg->PatchItemList;
        if (!PatchItemList) {
            ogs_error("No PatchItemList Array");
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    recvmsg, "No PatchItemList", NULL, NULL));
            return false;
        }

        /* Iterate through the PatchItemList */
        OpenAPI_list_for_each(PatchItemList, node) {
            OpenAPI_patch_item_t *patch_item = node->data;
            if (!patch_item) {
                ogs_error("No PatchItem");
                ogs_assert(true == ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                    "No PatchItem", NULL, NULL));
                return false;
            }

            if (patch_item->op != OpenAPI_patch_operation_replace) {
                ogs_error("Unknown PatchItem.Operation [%s]",
                        OpenAPI_patch_operation_ToString(patch_item->op));
                continue;
            }

            SWITCH(patch_item->path)
            CASE(OGS_SBI_PATCH_PATH_NF_STATUS)
                break;
            CASE(OGS_SBI_PATCH_PATH_LOAD)
                break;
            CASE(OGS_SBI_PATCH_PATH_PLMN_LIST)
                /* Ensure the value is not null and is a valid JSON array */
                if (patch_item->value && patch_item->value->json) {
                    ogs_plmn_id_t new_plmn_id[
                        OGS_ARRAY_SIZE(nf_instance->plmn_id)];
                    int new_num_of_plmn_id = 0;

                    /* Set PLMN status to invalid */
                    plmn_valid = false;
                    memset(new_plmn_id, 0, sizeof(new_plmn_id));

                    plmn_array = patch_item->value->json;
                    if (!cJSON_IsArray(plmn_array)) {
                        ogs_error("Value for /plmnList is not a JSON array");
                        ogs_assert(true == ogs_sbi_server_send_error(
                            stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                            "Invalid value for /plmnList", NULL, NULL));
                        return false;
                    }

                    /* Iterate through the JSON array of PLMN IDs */
                    cJSON_ArrayForEach(plmn_item, plmn_array) {
                        OpenAPI_plmn_id_t plmn_id;
                        memset(&plmn_id, 0, sizeof(plmn_id));

                        if (new_num_of_plmn_id >=
                                OGS_ARRAY_SIZE(new_plmn_id)) {
                            ogs_error("Exceeded maximum number of PLMN IDs");
                            ogs_assert(true == ogs_sbi_server_send_error(
                                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                recvmsg,
                                "Too many PLMN IDs", NULL, NULL));
                            return false;
                        }

                        /* Parse the PLMN item */
                        plmn_id.mcc = cJSON_GetObjectItem(plmn_item, "mcc")
                                           ? cJSON_GetStringValue(
                                                 cJSON_GetObjectItem(
                                                     plmn_item, "mcc"))
                                           : NULL;
                        plmn_id.mnc = cJSON_GetObjectItem(plmn_item, "mnc")
                                           ? cJSON_GetStringValue(
                                                 cJSON_GetObjectItem(
                                                     plmn_item, "mnc"))
                                           : NULL;

                        if (!plmn_id.mcc || !plmn_id.mnc) {
                            ogs_error(
                                "Invalid PLMN item in /plmnList update");
                            ogs_assert(true ==
                                       ogs_sbi_server_send_error(
                                           stream,
                                           OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                                           recvmsg,
                                           "Invalid PLMN item", NULL,
                                           NULL));
                            return false;
                        }

                        /* Convert OpenAPI_plmn_id_t to temporary PLMN list */
                        ogs_sbi_parse_plmn_id(
                                &new_plmn_id[new_num_of_plmn_id],
                                &plmn_id);
                        new_num_of_plmn_id++;

                        /* Compare with the serving PLMN list */
                        for (i = 0;
                             i < ogs_local_conf()->num_of_serving_plmn_id;
                             i++) {
                            if (ogs_sbi_compare_plmn_list(
                                        &ogs_local_conf()->serving_plmn_id[i],
                                        &plmn_id) == true) {
                                plmn_valid = true;
                                break;
                            }
                        }
                        if (plmn_valid) {
                            break;
                        }
                    }

                    /* Reject the update if PLMN-ID is invalid */
                    if (!plmn_valid) {
                        ogs_error("PLMN-ID in NFProfile update is not allowed");
                        ogs_assert(true == ogs_sbi_server_send_error(
                            stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, recvmsg,
                            "PLMN-ID not allowed", NULL, NULL));
                        return false;
                    }

                    /*
                     * Commit the new PLMN list only after all validation
                     * succeeds. This keeps rejected PATCH requests from
                     * modifying the stored NF instance state.
                     */
                    memcpy(nf_instance->plmn_id, new_plmn_id,
                            sizeof(new_plmn_id));
                    nf_instance->num_of_plmn_id = new_num_of_plmn_id;
                }
                break;
            DEFAULT
                ogs_error("Unknown PatchItem.Path [%s]", patch_item->path);
            END
        }

        response = ogs_sbi_build_response(
                recvmsg, OGS_SBI_HTTP_STATUS_NO_CONTENT);
        ogs_assert(response);
        ogs_assert(true == ogs_sbi_server_send_response(stream, response));
        break;

    DEFAULT
        ogs_error("[%s] Invalid HTTP method [%s]",
                nf_instance->id, recvmsg->h.method);
        ogs_assert_if_reached();
    END

    return true;
}

bool nrf_nnrf_handle_nf_status_subscribe(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    bool rc;
    int status;
    ogs_sbi_response_t *response = NULL;
    OpenAPI_subscription_data_t *SubscriptionData = NULL;
    OpenAPI_subscr_cond_t *SubscrCond = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;
    ogs_sbi_client_t *client = NULL;
    OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
    char *fqdn = NULL;
    uint16_t fqdn_port = 0;
    ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

    ogs_sbi_server_t *server = NULL;
    ogs_sbi_header_t header;

    ogs_uuid_t uuid;
    char id[OGS_UUID_FORMATTED_LENGTH + 1];

    ogs_assert(stream);
    ogs_assert(recvmsg);

    if (recvmsg->h.resource.component[1]) {
        ogs_error("Invalid POST Format [%s]",
                recvmsg->h.resource.component[1]);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "Invalid POST Format",
                recvmsg->h.resource.component[1], NULL));
        return false;
    }

    SubscriptionData = recvmsg->SubscriptionData;
    if (!SubscriptionData) {
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No SubscriptionData", NULL, NULL));
        return false;
    }

    if (!SubscriptionData->nf_status_notification_uri) {
        ogs_error("No nfStatusNotificationUri");
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No SubscriptionData", "NFStatusNotificationURL",
                NULL));
        return false;
    }

    ogs_uuid_get(&uuid);
    ogs_uuid_format(id, &uuid);

    subscription_data = ogs_sbi_subscription_data_add();
    if (!subscription_data) {
        ogs_error("ogs_sbi_subscription_data_add() failed");
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                recvmsg, "No subscription data available", NULL, NULL));
        return false;
    }

    ogs_sbi_subscription_data_set_id(subscription_data, id);
    ogs_assert(subscription_data->id);

    subscription_data->req_nf_type = SubscriptionData->req_nf_type;
    if (SubscriptionData->req_nf_instance_id) {
        subscription_data->req_nf_instance_id =
            ogs_strdup(SubscriptionData->req_nf_instance_id);
        if (!subscription_data->req_nf_instance_id) {
            ogs_error("ogs_strdup() failed");
            ogs_sbi_subscription_data_remove(subscription_data);
            return false;
        }
    }

    if (SubscriptionData->subscription_id) {
        ogs_warn("[%s] NF should not send SubscriptionID",
                SubscriptionData->subscription_id);
        ogs_free(SubscriptionData->subscription_id);
    }
    SubscriptionData->subscription_id = ogs_strdup(subscription_data->id);
    if (!SubscriptionData->subscription_id) {
        ogs_error("ogs_strdup() failed");
        ogs_sbi_subscription_data_remove(subscription_data);
        return false;
    }

    if (SubscriptionData->requester_features) {
        /* An invalid value leaves 0, so no feature narrows notifications */
        subscription_data->requester_features = 0;
        if (ogs_sbi_supported_features_from_string(
                    &subscription_data->requester_features,
                    SubscriptionData->requester_features) == false)
            ogs_error("Invalid SubscriptionData->requesterFeatures [%s]",
                    SubscriptionData->requester_features);

        /* No need to send SubscriptionData->requester_features to the NF */
        ogs_free(SubscriptionData->requester_features);
        SubscriptionData->requester_features = NULL;
    } else {
        subscription_data->requester_features = 0;
    }

    OGS_SBI_FEATURES_SET(subscription_data->nrf_supported_features,
            OGS_SBI_NNRF_NFM_SERVICE_MAP);
    SubscriptionData->nrf_supported_features =
        ogs_uint64_to_string(subscription_data->nrf_supported_features);
    if (!SubscriptionData->nrf_supported_features) {
        ogs_error("ogs_strdup() failed");
        ogs_sbi_subscription_data_remove(subscription_data);
        return false;
    }

    SubscrCond = SubscriptionData->subscr_cond;
    if (SubscrCond) {

    /* Issue #2630 : The format of subscrCond is invalid. Must be 'oneOf'. */
        if (SubscrCond->nf_type && SubscrCond->service_name) {
            ogs_error("SubscrCond must be either an NF type or a service name");
            ogs_sbi_subscription_data_remove(subscription_data);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    recvmsg, "SubscrCond must be either an NF type or a service name",
                    NULL, NULL));
            return false;
        }

        if (SubscrCond->nf_type)
            subscription_data->subscr_cond.nf_type = SubscrCond->nf_type;
        else if (SubscrCond->service_name)
            subscription_data->subscr_cond.service_name =
                SubscrCond->service_name;
        else if (SubscrCond->nf_instance_id)
            subscription_data->subscr_cond.nf_instance_id = 
                ogs_strdup(SubscrCond->nf_instance_id);
        else {
            ogs_error("Requested SubscrCond is not supported yet");
            ogs_sbi_subscription_data_remove(subscription_data);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    recvmsg, "Requested SubscrCond is not supported yet",
                    NULL, NULL));
            return false;
        }
    } else {
        ogs_error("No SubscrCond found in NF Subscription message");
        ogs_sbi_subscription_data_remove(subscription_data);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No SubscrCond found in NF Subscription message",
                NULL, NULL));
        return false;
    }

    subscription_data->notification_uri =
            ogs_strdup(SubscriptionData->nf_status_notification_uri);
    ogs_assert(subscription_data->notification_uri);

    rc = ogs_sbi_getaddr_from_uri(&scheme, &fqdn, &fqdn_port, &addr, &addr6,
            subscription_data->notification_uri);
    if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "Invalid URI", subscription_data->notification_uri,
                NULL));
        ogs_sbi_subscription_data_remove(subscription_data);
        return false;
    }

    client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
    if (!client) {
        ogs_debug("%s: ogs_sbi_client_add()", OGS_FUNC);
        client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) {
            ogs_error("ogs_sbi_client_add() failed");
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                    recvmsg, "No SBI client available",
                    subscription_data->notification_uri, NULL));
            ogs_free(fqdn);
            ogs_freeaddrinfo(addr);
            ogs_freeaddrinfo(addr6);
            ogs_sbi_subscription_data_remove(subscription_data);
            return false;
        }
    }
    OGS_SBI_SETUP_CLIENT(subscription_data, client);

    ogs_free(fqdn);
    ogs_freeaddrinfo(addr);
    ogs_freeaddrinfo(addr6);

    /*
     * The NRF validity is initially set in configuration.
     */
    subscription_data->validity_duration =
        ogs_time_from_sec(
                ogs_local_conf()->time.subscription.validity_duration);

    if (subscription_data->validity_duration) {
        SubscriptionData->validity_time = ogs_sbi_localtime_string(
            ogs_time_now() + subscription_data->validity_duration);
        ogs_assert(SubscriptionData->validity_time);

        if (!subscription_data->t_validity) {
            subscription_data->t_validity =
                ogs_timer_add(ogs_runtime()->timer_mgr,
                    nrf_timer_subscription_validity,
                    OGS_UINT_TO_POINTER(subscription_data->pool_id));
            ogs_assert(subscription_data->t_validity);
        }
        ogs_timer_start(subscription_data->t_validity,
                subscription_data->validity_duration);
    }

    ogs_info("[%s] Subscription created until %s "
            "[duration:%lld,validity:%d.%06d]",
            subscription_data->id,
            SubscriptionData->validity_time,
            (long long)subscription_data->validity_duration,
            (int)ogs_time_sec(subscription_data->validity_duration),
            (int)ogs_time_usec(subscription_data->validity_duration));

    /* Location */
    server = ogs_sbi_server_from_stream(stream);
    ogs_assert(server);

    memset(&header, 0, sizeof(header));
    header.service.name =
        OpenAPI_service_name_ToString(OpenAPI_service_name_nnrf_nfm);
    header.api.version = (char *)OGS_SBI_API_V1;
    header.resource.component[0] =
        (char *)OGS_SBI_RESOURCE_NAME_SUBSCRIPTIONS;
    header.resource.component[1] = subscription_data->id;

    recvmsg->http.location = ogs_sbi_server_uri(server, &header);

    status = OGS_SBI_HTTP_STATUS_CREATED;

    response = ogs_sbi_build_response(recvmsg, status);
    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    if (recvmsg->http.location)
        ogs_free(recvmsg->http.location);

    return true;
}

bool nrf_nnrf_handle_nf_status_update(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_response_t *response = NULL;

    OpenAPI_list_t *PatchItemList = NULL;
    OpenAPI_lnode_t *node;

    ogs_sbi_message_t sendmsg;
    OpenAPI_subscription_data_t SubscriptionData;
    char *validity_time = NULL;

    ogs_sbi_subscription_data_t *subscription_data = NULL;

    ogs_time_t time, validity;

    ogs_assert(stream);
    ogs_assert(recvmsg);

    memset(&SubscriptionData, 0, sizeof(SubscriptionData));

    if (!recvmsg->h.resource.component[1]) {
        ogs_error("No SubscriptionId");
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No SubscriptionId", NULL, NULL));
        return false;
    }

    subscription_data = ogs_sbi_subscription_data_find(
            recvmsg->h.resource.component[1]);
    if (!subscription_data) {
        ogs_error("[%s] Not found", recvmsg->h.resource.component[1]);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_NOT_FOUND,
                recvmsg, "Not found", recvmsg->h.resource.component[1],
                NULL));
        return false;
    }
    ogs_assert(subscription_data->id);

    PatchItemList = recvmsg->PatchItemList;
    if (!PatchItemList) {
        ogs_error("[%s] No PatchItemList Array", subscription_data->id);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No PatchItemList", subscription_data->id,
                NULL));
        return false;
    }

    OpenAPI_list_for_each(PatchItemList, node) {
        OpenAPI_patch_item_t *patch_item = node->data;
        if (!patch_item) {
            ogs_error("No PatchItem");
            ogs_assert(true ==
                ogs_sbi_server_send_error(stream,
                    OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                    recvmsg, "No PatchItem", NULL, NULL));
            return false;
        }

        if (patch_item->op != OpenAPI_patch_operation_replace) {
            ogs_error("Unknown PatchItem.Operation [%s]",
                    OpenAPI_patch_operation_ToString(patch_item->op));
            continue;
        }

        SWITCH(patch_item->path)
        CASE(OGS_SBI_PATCH_PATH_VALIDITY_TIME)
            if (patch_item->value && patch_item->value->json)
                validity_time =
                    cJSON_GetStringValue(patch_item->value->json);
            break;
        DEFAULT
            ogs_error("Unknown PatchItem.Path [%s]", patch_item->path);
        END
    }

    if (!validity_time) {
        ogs_error("[%s] No validityTime", subscription_data->id);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No validityTime", subscription_data->id,
                NULL));
        return false;
    }

    if (ogs_sbi_time_from_string(&time, validity_time) == false) {
        ogs_error("[%s] Subscription updated until %s [parser error]",
                subscription_data->id, validity_time);
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "parse error", subscription_data->id,
                validity_time));
        return false;
    }

    validity = time - ogs_time_now();
    if (validity < 0) {
        ogs_error("[%s] Subscription updated until %s [validity:%d.%06d]",
                subscription_data->id, validity_time,
                (int)ogs_time_sec(validity), (int)ogs_time_usec(validity));
        ogs_assert(true ==
            ogs_sbi_server_send_error(
                stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "invalid validity", subscription_data->id,
                validity_time));
        return false;
    }

    /*
     * The NRF validity is updated if NF sent the PATCH Request.
     */
    subscription_data->validity_duration =
        /* Normalize seconds */
        ogs_time_from_sec(ogs_time_to_sec(validity));

    if (!subscription_data->t_validity) {
        subscription_data->t_validity =
            ogs_timer_add(ogs_runtime()->timer_mgr,
                nrf_timer_subscription_validity,
                OGS_UINT_TO_POINTER(subscription_data->pool_id));
        ogs_assert(subscription_data->t_validity);
    }
    ogs_timer_start(subscription_data->t_validity,
            subscription_data->validity_duration);

    ogs_info("[%s] Subscription updated until %s "
            "[duration:%lld,validity:%d.%06d]",
            subscription_data->id, validity_time,
            (long long)subscription_data->validity_duration,
            (int)ogs_time_sec(subscription_data->validity_duration),
            (int)ogs_time_usec(subscription_data->validity_duration));

    /* To send SubscriptionData to the NF */
    memset(&sendmsg, 0, sizeof(sendmsg));

#if 0 /* Use HTTP_STATUS_NO_CONTENT(204) instead of HTTP_STATUS_OK(200) */
    sendmsg.SubscriptionData = &SubscriptionData;

    /* Mandatory */
    SubscriptionData.nf_status_notification_uri =
        subscription_data->notification_uri;

    /* Validity Time */
    SubscriptionData.validity_time = ogs_sbi_localtime_string(
        ogs_time_now() + subscription_data->validity_duration);
    ogs_assert(SubscriptionData.validity_time);

    response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_OK);
#else
    response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_NO_CONTENT);
#endif
    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    ogs_free(SubscriptionData.validity_time);

    return true;
}

bool nrf_nnrf_handle_nf_status_unsubscribe(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_subscription_data_t *subscription_data = NULL;

    ogs_assert(stream);
    ogs_assert(recvmsg);

    if (!recvmsg->h.resource.component[1]) {
        ogs_error("No SubscriptionId");
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No SubscriptionId", NULL, NULL));
        return false;
    }

    subscription_data = ogs_sbi_subscription_data_find(
            recvmsg->h.resource.component[1]);
    if (!subscription_data) {
        ogs_error("[%s] Not found", recvmsg->h.resource.component[1]);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_NOT_FOUND,
                recvmsg, "Not found", recvmsg->h.resource.component[1],
                NULL));
        return false;
    }

    ogs_info("[%s] Removing local subscription data after NRF unsubscribe "
            "[duration:%lld,validity:%d.%06d]",
            subscription_data->id,
            (long long)subscription_data->validity_duration,
            (int)ogs_time_sec(subscription_data->validity_duration),
            (int)ogs_time_usec(subscription_data->validity_duration));

    ogs_assert(subscription_data->id);
    ogs_sbi_subscription_data_remove(subscription_data);

    response = ogs_sbi_build_response(
            recvmsg, OGS_SBI_HTTP_STATUS_NO_CONTENT);
    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    return true;
}

bool nrf_nnrf_handle_nf_list_retrieval(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_message_t sendmsg;
    ogs_sbi_server_t *server = NULL;
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_nf_instance_t *nf_instance = NULL;
    int i = 0;

    ogs_sbi_links_t *links = NULL;
    OpenAPI_lnode_t *node = NULL;

    ogs_assert(stream);
    server = ogs_sbi_server_from_stream(stream);
    ogs_assert(recvmsg);

    links = ogs_calloc(1, sizeof(*links));
    ogs_assert(links);

    links->items = OpenAPI_list_create();
    ogs_assert(links->items);

    links->self = ogs_sbi_server_uri(server, &recvmsg->h);

    i = 0;
    ogs_list_for_each(&ogs_sbi_self()->nf_instance_list, nf_instance) {
        if (NF_INSTANCE_EXCLUDED_FROM_DISCOVERY(nf_instance))
            continue;

        if (recvmsg->param.nf_type &&
            recvmsg->param.nf_type != nf_instance->nf_type)
            continue;

        if (!recvmsg->param.limit ||
             (recvmsg->param.limit && i < recvmsg->param.limit)) {
            char *str = ogs_msprintf("%s/%s", links->self, nf_instance->id);
            ogs_assert(str);
            OpenAPI_list_add(links->items, str);
        }

        i++;
    }

    ogs_assert(links->self);

    memset(&sendmsg, 0, sizeof(sendmsg));
    sendmsg.links = links;
    sendmsg.http.content_type = (char *)OGS_SBI_CONTENT_3GPPHAL_TYPE;

    response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_OK);
    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    OpenAPI_list_for_each(links->items, node) {
        if (!node->data) continue;
        ogs_free(node->data);
    }
    OpenAPI_list_free(links->items);
    ogs_free(links->self);
    ogs_free(links);

    return true;
}

bool nrf_nnrf_handle_nf_profile_retrieval(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_message_t sendmsg;
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_nf_instance_t *nf_instance = NULL;

    ogs_assert(stream);
    ogs_assert(recvmsg);

    ogs_assert(recvmsg->h.resource.component[1]);
    nf_instance = ogs_sbi_nf_instance_find(recvmsg->h.resource.component[1]);
    if (!nf_instance) {
        ogs_error("Not found [%s]", recvmsg->h.resource.component[1]);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_NOT_FOUND,
                recvmsg, "Not found", recvmsg->h.resource.component[1],
                NULL));
        return false;
    }

    memset(&sendmsg, 0, sizeof(sendmsg));

    sendmsg.NFProfile = ogs_nnrf_nfm_build_nf_profile(
            nf_instance, OpenAPI_service_name_NULL, NULL, true);
    if (!sendmsg.NFProfile) {
        ogs_error("ogs_nnrf_nfm_build_nf_profile() failed");
        return false;
    }

    response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_OK);
    ogs_assert(response);
    ogs_assert(true == ogs_sbi_server_send_response(stream, response));

    ogs_nnrf_nfm_free_nf_profile(sendmsg.NFProfile);

    return true;
}

bool nrf_nnrf_handle_nf_discover(
        ogs_sbi_stream_t *stream, ogs_sbi_message_t *recvmsg)
{
    ogs_sbi_message_t sendmsg;
    ogs_sbi_response_t *response = NULL;
    ogs_sbi_nf_instance_t *nf_instance = NULL;
    ogs_sbi_discovery_option_t *discovery_option = NULL;

    OpenAPI_search_result_t *SearchResult = NULL;
    OpenAPI_nf_profile_t *NFProfile = NULL;
    OpenAPI_lnode_t *node = NULL;
    int i;

    ogs_assert(stream);
    ogs_assert(recvmsg);

    if (!recvmsg->param.target_nf_type) {
        ogs_error("No target-nf-type [%s]", recvmsg->h.uri);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No target-nf-type", NULL, NULL));
        return false;
    }
    if (!recvmsg->param.requester_nf_type) {
        ogs_error("No requester-nf-type [%s]", recvmsg->h.uri);
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                recvmsg, "No requester-nf-type", NULL, NULL));
        return false;
    }

    ogs_debug("NF-Discover : Requester[%s] Target[%s]",
            OpenAPI_nf_type_ToString(recvmsg->param.requester_nf_type),
            OpenAPI_nf_type_ToString(recvmsg->param.target_nf_type));

    if (recvmsg->param.discovery_option)
        discovery_option = recvmsg->param.discovery_option;

    if (discovery_option) {
        if (discovery_option->target_nf_instance_id) {
            ogs_debug("target-nf-instance-id[%s]",
                discovery_option->target_nf_instance_id);
        }
        if (discovery_option->requester_nf_instance_id) {
            ogs_debug("requester-nf-instance-id[%s]",
                discovery_option->requester_nf_instance_id);
        }
        if (discovery_option->num_of_service_names) {
            for (i = 0; i < discovery_option->num_of_service_names; i++)
                ogs_debug("[%d] service-names[%s]", i,
                        OpenAPI_service_name_ToString(
                            discovery_option->service_names[i]));
        }
        if (discovery_option->num_of_snssais) {
            for (i = 0; i < discovery_option->num_of_snssais; i++)
                ogs_debug("[%d] snssais[SST:%d SD:0x%x]", i,
                        discovery_option->snssais[i].sst,
                        discovery_option->snssais[i].sd.v);
        }
        if (discovery_option->dnn) {
            ogs_debug("dnn[%s]", discovery_option->dnn);
        }
        if (discovery_option->tai_presence) {
            ogs_debug("tai[PLMN_ID:%06x,TAC:%d]",
                        ogs_plmn_id_hexdump(
                            &discovery_option->tai.plmn_id),
                        discovery_option->tai.tac.v);
        }
        if (discovery_option->guami_presence) {
            ogs_debug("guami[PLMN_ID:%06x,AMF_ID:%x]",
                        ogs_plmn_id_hexdump(
                            &discovery_option->guami.plmn_id),
                        ogs_amf_id_hexdump(
                            &discovery_option->guami.amf_id));
        }
        if (discovery_option->num_of_target_plmn_list) {
            for (i = 0; i < discovery_option->num_of_target_plmn_list; i++)
                ogs_debug("[%d] target-plmn-list[MCC:%03d,MNC:%03d]", i,
                    ogs_plmn_id_mcc(
                        &discovery_option->target_plmn_list[i]),
                    ogs_plmn_id_mnc(
                        &discovery_option->target_plmn_list[i]));
        }
        if (discovery_option->num_of_requester_plmn_list) {
            for (i = 0; i < discovery_option->num_of_requester_plmn_list; i++)
                ogs_debug("[%d] requester-plmn-list[MCC:%03d,MNC:%03d]", i,
                    ogs_plmn_id_mcc(
                        &discovery_option->requester_plmn_list[i]),
                    ogs_plmn_id_mnc(
                        &discovery_option->requester_plmn_list[i]));
        }
        if (discovery_option->hnrf_uri) {
            ogs_debug("hnrf_uri[%s]", discovery_option->hnrf_uri);
        }
        if (discovery_option->requester_features) {
            ogs_debug("requester-features[0x%llx]",
                (long long)discovery_option->requester_features);
        }
    }

    /*
     * TS 33.518 4.2.2.2.1 - NF discovery authorization for specific slice
     *
     * When the discovery request carries S-NSSAI filters, verify that the
     * requesting NF is authorized for those slices.  The requester's
     * registered sNssais (from its NFProfile) define the set of slices
     * it may legitimately query.  If the requester registered with sNssais
     * and none of the requested slices match, reject with 403 Forbidden.
     */
    if (discovery_option &&
            discovery_option->num_of_snssais &&
            discovery_option->requester_nf_instance_id) {

        ogs_sbi_nf_instance_t *requester = NULL;

        requester = ogs_sbi_nf_instance_find(
                        discovery_option->requester_nf_instance_id);
        if (requester && requester->num_of_s_nssai) {
            bool authorized = false;
            int ri, qi;

            for (qi = 0; qi < discovery_option->num_of_snssais; qi++) {
                for (ri = 0; ri < requester->num_of_s_nssai; ri++) {
                    if (discovery_option->snssais[qi].sst ==
                            requester->s_nssai[ri].sst &&
                        discovery_option->snssais[qi].sd.v ==
                            requester->s_nssai[ri].sd.v) {
                        authorized = true;
                        break;
                    }
                }
                if (authorized) break;
            }

            if (!authorized) {
                ogs_error("NF [%s] not authorized for requested S-NSSAI",
                        discovery_option->requester_nf_instance_id);
                ogs_assert(true ==
                    ogs_sbi_server_send_error(stream,
                        OGS_SBI_HTTP_STATUS_FORBIDDEN,
                        recvmsg,
                        "Requester not authorized for requested S-NSSAI",
                        discovery_option->requester_nf_instance_id, NULL));
                return false;
            }
        }
    }

    SearchResult = ogs_calloc(1, sizeof(*SearchResult));
    ogs_assert(SearchResult);

    ogs_assert(ogs_local_conf()->time.nf_instance.validity_duration);
    SearchResult->validity_period =
        ogs_local_conf()->time.nf_instance.validity_duration;
    ogs_assert(SearchResult->validity_period);

    SearchResult->nf_instances = OpenAPI_list_create();
    ogs_assert(SearchResult->nf_instances);

    i = 0;
    ogs_list_for_each(&ogs_sbi_self()->nf_instance_list, nf_instance) {
        if (NF_INSTANCE_EXCLUDED_FROM_DISCOVERY(nf_instance))
            continue;

        if (nf_instance->nf_type != recvmsg->param.target_nf_type)
            continue;

        if (ogs_sbi_nf_instance_is_allowed_nf_type(
                nf_instance, recvmsg->param.requester_nf_type) == false)
            continue;

        if (discovery_option &&
            ogs_sbi_discovery_option_is_matched(
                nf_instance,
                recvmsg->param.requester_nf_type,
                discovery_option) == false)
            continue;

        if (recvmsg->param.limit && i >= recvmsg->param.limit)
            break;

        ogs_info("[%s:%d] NF-Discovered [NF-Type:%s,NF-Status:%s,"
                "IPv4:%d,IPv6:%d,FQDN:%s]", nf_instance->id, i,
                OpenAPI_nf_type_ToString(nf_instance->nf_type),
                OpenAPI_nf_status_ToString(nf_instance->nf_status),
                nf_instance->num_of_ipv4, nf_instance->num_of_ipv6,
                nf_instance->fqdn ? nf_instance->fqdn : "NULL");

        NFProfile = ogs_nnrf_nfm_build_nf_profile(
                nf_instance, OpenAPI_service_name_NULL, discovery_option,
                discovery_option &&
                OGS_SBI_FEATURES_IS_SET(
                    discovery_option->requester_features,
                    OGS_SBI_NNRF_DISC_SERVICE_MAP) ? true : false);

        if (!NFProfile) {
            ogs_error("No NFProfile");
            continue;
        }

        OpenAPI_list_add(SearchResult->nf_instances, NFProfile);

        i++;
    }

    if (recvmsg->param.limit) SearchResult->num_nf_inst_complete = i;

    memset(&sendmsg, 0, sizeof(sendmsg));

    if (SearchResult->nf_instances->count) {

        /* NF-Instances are Discovered */

        sendmsg.SearchResult = SearchResult;
        sendmsg.http.cache_control =
            ogs_msprintf("max-age=%d", SearchResult->validity_period);
        ogs_assert(sendmsg.http.cache_control);

        response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_OK);
        ogs_assert(response);
        ogs_assert(true == ogs_sbi_server_send_response(stream, response));

        goto cleanup;

    } else if (discovery_option &&
            discovery_option->num_of_target_plmn_list &&
            discovery_option->num_of_requester_plmn_list) {

        /* No Discovery, Try to find different PLMN */

        bool rc;
        bool nf_instance_created = false;
        ogs_sbi_nf_instance_t *nf_instance = NULL;
        ogs_sbi_client_t *client = NULL;
        ogs_sbi_request_t *request = NULL;

        nrf_assoc_t *assoc = NULL;

        ogs_list_for_each(&ogs_sbi_self()->nf_instance_list, nf_instance) {
            if (NF_INSTANCE_ID_IS_SELF(nf_instance->id))
                continue;

            if (nf_instance->nf_type != OpenAPI_nf_type_NRF)
                continue;

            if (ogs_sbi_discovery_option_target_plmn_list_is_matched(
                        nf_instance, discovery_option) == false)
                continue;

            /*
             * NRFs in Home PLMN are categorized into those with and without
             * hnrf-uri. Since Open5GS includes hnrf-uri in the Discovery
             * message, NRFs must be differentiated based on the presence or
             * absence of hnrf-uri, so the following match routine is used.
             */
            if (ogs_sbi_discovery_option_hnrf_uri_is_matched(
                        nf_instance, discovery_option) == false)
                continue;

            break;
        }

        if (!nf_instance) {
            nf_instance = ogs_sbi_nf_instance_add();
            if (!nf_instance) {
                ogs_error("Can't add NRF instance due to insufficient space");
                ogs_assert(true == ogs_sbi_server_send_error(
                        stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                        recvmsg, "Insufficient resources", NULL,
                        "INSUFFICIENT_RESOURCES"));
                goto cleanup;
            }
            nf_instance_created = true;
            ogs_sbi_nf_instance_set_type(nf_instance, OpenAPI_nf_type_NRF);

            /*
             * If nrf_nf_fsm_init() is not executed, nf_instance->sm is NULL.
             *
             * Since nf_instance->sm is NULL, nrf_nf_fsm_final()
             * is not executed later in nrf_context_final().
             */

            memcpy(nf_instance->plmn_id,
                    discovery_option->target_plmn_list,
                    sizeof(nf_instance->plmn_id));
            nf_instance->num_of_plmn_id =
                discovery_option->num_of_target_plmn_list;

            /*
             * NRFs with a Home PLMN can use the target_plmn information
             * to extract the FQDN. However, the standards documentation
             * describes hnrf-uri, so if hnrf-uri is included in discovery,
             * we implement it so that the FQDN of an NRF with a Home PLMN
             * is created using hnrf-uri.
             */
            if (discovery_option->hnrf_uri) {
                OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
                char *fqdn = NULL;
                uint16_t fqdn_port = 0;
                ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

                rc = ogs_sbi_getaddr_from_uri(
                        &scheme, &fqdn, &fqdn_port, &addr, &addr6,
                        discovery_option->hnrf_uri);
                if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
                    ogs_error("Invalid hnrf-uri [%s]",
                            discovery_option->hnrf_uri);

                    ogs_sbi_nf_instance_remove(nf_instance);

                    ogs_assert(true == ogs_sbi_server_send_error(
                            stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST,
                            recvmsg, "Invalid hnrf-uri",
                            discovery_option->hnrf_uri, NULL));
                    goto cleanup;
                } else {
            /*
             * If there is an hnrf-uri, this value creates an nf-instance->fqdn,
             * which in turn creates a client->fqdn from the hnrf-uri.
             */
                    nf_instance->hnrf_uri =
                        ogs_strdup(discovery_option->hnrf_uri);
                    nf_instance->fqdn = ogs_strdup(fqdn);

                    ogs_free(fqdn);
                    ogs_freeaddrinfo(addr);
                    ogs_freeaddrinfo(addr6);
                }
            }

            if (!nf_instance->fqdn) {
                nf_instance->fqdn =
                    ogs_nrf_fqdn_from_plmn_id(nf_instance->plmn_id);
                ogs_assert(nf_instance->fqdn);
            }

            /*
             * At this stage, the client->fqdn is set and this is
             * passed through to the Target-apiRoot to the Home PLMN.
             *
             * As mentioned above, if there is an hnrf-uri, this value creates
             * an nf-instance->fqdn, which in turn creates a client->fqdn
             * from the hnrf-uri.
             */
            ogs_sbi_client_associate(nf_instance);

            ogs_info("New NRF [fqdn:%s, hnrf_uri:%s]",
                    nf_instance->fqdn ? nf_instance->fqdn : "NULL",
                    nf_instance->hnrf_uri ? nf_instance->hnrf_uri : "NULL");

        } else {
            ogs_info("NRF Found [fqdn:%s, hnrf_uri:%s]",
                    nf_instance->fqdn ? nf_instance->fqdn : "NULL",
                    nf_instance->hnrf_uri ? nf_instance->hnrf_uri : "NULL");
        }

        client = NF_INSTANCE_CLIENT(nf_instance);
        if (!client) {
            /* Client allocation may fail when client_pool is exhausted,
             * and an existing NRF may lack an instance-level client.
             * Only remove a placeholder created by this request. */
            ogs_error("No SBI client available for Home NRF [%s]",
                    nf_instance->fqdn ? nf_instance->fqdn : "NULL");
            if (nf_instance_created)
                ogs_sbi_nf_instance_remove(nf_instance);
            ogs_assert(true ==
                ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                    recvmsg, "No SBI client available", NULL, NULL));
            goto cleanup;
        }

        /*
         * TS29.510
         * 5.3.2.2.3 Service Discovery in a different PLMN
         *
         * Then, steps 1-2 in Figure 5.3.2.2.3-1 are executed,
         * between the NRF in the Serving PLMN and the NRF in the Home PLMN.
         * In this step, the presence of the PLMN ID of the Home NRF
         * in the query parameter of the URI is not required.
         */
        discovery_option->num_of_target_plmn_list = 0;
        ogs_sbi_discovery_option_clear_hnrf_uri(discovery_option);

        assoc = nrf_assoc_add(stream);
        if (!assoc) {
            ogs_error("nrf_assoc_add() failed");
            ogs_assert(true == ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                    recvmsg, "nrf_assoc_add() failed", NULL, NULL));
            goto cleanup;
        }

        request = ogs_nnrf_disc_build_discover(
                    recvmsg->param.target_nf_type,
                    recvmsg->param.requester_nf_type,
                    discovery_option);
        if (!request) {
            ogs_error("ogs_nnrf_disc_build_discover() failed");
            ogs_assert(true == ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                    recvmsg, "ogs_nnrf_disc_build_discover() failed", NULL,
                    NULL));
            nrf_assoc_remove(assoc);
            goto cleanup;
        }

        rc = ogs_sbi_send_request_to_client(
                client, discover_handler, request, assoc);
        if (rc == false) {
            ogs_error("ogs_sbi_send_request_to_client");
            ogs_assert(true == ogs_sbi_server_send_error(
                    stream, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                    recvmsg, "ogs_sbi_send_request_to_client() failed", NULL,
                    NULL));
            ogs_sbi_request_free(request);
            nrf_assoc_remove(assoc);
            goto cleanup;
        }

        ogs_sbi_request_free(request);

    } else {

        /* No Discovery */

        sendmsg.SearchResult = SearchResult;
        sendmsg.http.cache_control =
            ogs_msprintf("max-age=%d", SearchResult->validity_period);
        ogs_assert(sendmsg.http.cache_control);

        response = ogs_sbi_build_response(&sendmsg, OGS_SBI_HTTP_STATUS_OK);
        ogs_assert(response);
        ogs_assert(true == ogs_sbi_server_send_response(stream, response));

        goto cleanup;
    }

cleanup:
    OpenAPI_list_for_each(SearchResult->nf_instances, node) {
        NFProfile = node->data;
        if (NFProfile) ogs_nnrf_nfm_free_nf_profile(NFProfile);
    }
    OpenAPI_list_free(SearchResult->nf_instances);

    if (sendmsg.http.cache_control)
        ogs_free(sendmsg.http.cache_control);

    ogs_free(SearchResult);

    return true;
}

static int discover_handler(
        int status, ogs_sbi_response_t *response, void *data)
{
    int rv;
    int ret = OGS_OK;
    ogs_sbi_message_t message;

    nrf_assoc_t *assoc = data;
    ogs_sbi_stream_t *stream = NULL;

    ogs_assert(assoc);

    /*
     * Zero-init so the unified cleanup: below can always call
     * ogs_sbi_message_free() unconditionally. The free function
     * is fully NULL-guarded per field, and ogs_sbi_parse_response()
     * (via parse_header()) zeroes the struct itself on entry,
     * so this single initialization covers every goto cleanup path.
     */
    memset(&message, 0, sizeof(message));

    /*
     * Resolve the originating inbound stream (GH#4476).
     *
     * Per the lib/sbi/client.c callback convention:
     *   status == OGS_OK              -> response is non-NULL
     *   OGS_DONE / TIMEUP / ERROR     -> response is NULL
     *
     * The stream may already be gone if the original inter-PLMN
     * client RST_STREAM'd or timed out before this (possibly
     * delayed) Home-NRF reply arrived. All paths converge on
     * cleanup: below, which dispatches over (stream, response).
     */
    stream = ogs_sbi_stream_find_by_id(assoc->stream_id);

    if (status != OGS_OK) {
        ogs_log_message(
                status == OGS_DONE ? OGS_LOG_DEBUG : OGS_LOG_WARN, 0,
                "response_handler() failed [%d]", status);
        ret = OGS_ERROR;
        goto cleanup;
    }

    ogs_assert(response);

    if (!stream) {
        ogs_error("nnrf-disc: originating SBI stream already closed; "
                "dropping delayed Home-NRF response [assoc_stream_id:%d]",
                (int)assoc->stream_id);
        goto cleanup;
    }

    rv = ogs_sbi_parse_response(&message, response);
    if (rv != OGS_OK) {
        ogs_error("cannot parse HTTP response");
        goto cleanup;
    }

    if (message.res_status != OGS_SBI_HTTP_STATUS_OK) {
        ogs_error("NF-Discover failed [%d]", message.res_status);
        goto cleanup;
    }

    if (!message.SearchResult) {
        ogs_error("No SearchResult");
        goto cleanup;
    }

    handle_nf_discover_search_result(message.SearchResult);

cleanup:
    /*
     * Dispatch over (stream, response):
     *   alive + resp  -> forward (proxy: parseable or not)
     *   alive + null  -> synthesize HTTP 500
     *   gone  + resp  -> drop orphaned response (#4476)
     *   gone  + null  -> nothing to dispose
     */
    if (stream && response)
        ogs_expect(true ==
            ogs_sbi_server_send_response(stream, response));
    else if (stream)
        ogs_assert(true ==
            ogs_sbi_server_send_error(stream,
                OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR, NULL,
                "response_handler() failed", NULL, NULL));
    else if (response)
        ogs_sbi_response_free(response);

    ogs_sbi_message_free(&message);
    nrf_assoc_remove(assoc);

    return ret;
}

static void handle_nf_discover_search_result(
        OpenAPI_search_result_t *SearchResult)
{
    OpenAPI_lnode_t *node = NULL;
    ogs_sbi_nf_instance_t *nf_instance = NULL;

    ogs_assert(SearchResult);

    OpenAPI_list_for_each(SearchResult->nf_instances, node) {
        OpenAPI_nf_profile_t *NFProfile = NULL;
        bool nf_instance_created = false;

        if (!node->data) continue;

        NFProfile = node->data;

        if (!NFProfile) {
            ogs_error("No NFProfile");
            continue;
        }

        if (!NFProfile->nf_instance_id) {
            ogs_error("No NFProfile.NFInstanceId");
            continue;
        }

        if (!NFProfile->nf_type) {
            ogs_error("No NFProfile.NFType");
            continue;
        }

        if (!NFProfile->nf_status) {
            ogs_error("No NFProfile.NFStatus");
            continue;
        }

        nf_instance = ogs_sbi_nf_instance_find(NFProfile->nf_instance_id);
        if (!nf_instance) {
            nf_instance = ogs_sbi_nf_instance_add();
            if (!nf_instance) {
                ogs_error("Can't add discovered NF instance [%s:%s] "
                        "due to insufficient space",
                        NFProfile->nf_instance_id,
                        OpenAPI_nf_type_ToString(NFProfile->nf_type));
                continue;
            }

            ogs_sbi_nf_instance_set_id(nf_instance, NFProfile->nf_instance_id);
            nf_instance_created = true;

            /*
             * If nrf_nf_fsm_init() is not executed, nf_instance->sm is NULL.
             *
             * Since nf_instance->sm is NULL, nrf_nf_fsm_final()
             * is not executed later in nrf_context_final().
             */

            ogs_info("[%s] (NF-discover) NF registered [type:%s]",
                    NFProfile->nf_instance_id,
                    OpenAPI_nf_type_ToString(NFProfile->nf_type));
        } else {

            ogs_warn("[%s] (NF-discover) NF has already been added [type:%s]",
                    NFProfile->nf_instance_id,
                    OpenAPI_nf_type_ToString(NFProfile->nf_type));
        }

        if (NF_INSTANCE_ID_IS_OTHERS(nf_instance->id)) {
            if (ogs_nnrf_nfm_handle_nf_profile(
                        nf_instance, NFProfile) == false) {
                ogs_error("[%s] (NF-discover) Invalid NFProfile [type:%s]",
                        NFProfile->nf_instance_id,
                        OpenAPI_nf_type_ToString(NFProfile->nf_type));

                /*
                 * Only roll back nf_instances we just created here. A
                 * pre-existing cache entry will be corrected by the next
                 * inter-NRF discovery cycle; removing it now would cause
                 * a temporary blackhole. (No fsm_fini: this code path
                 * never calls nrf_nf_fsm_init() for newly added entries
                 * per the comment at line 1517-1522, so sm is NULL.)
                 */
                if (nf_instance_created)
                    ogs_sbi_nf_instance_remove(nf_instance);
                continue;
            }

            ogs_sbi_client_associate(nf_instance);

            switch (nf_instance->nf_type) {
            case OpenAPI_nf_type_SEPP:
                ogs_sbi_self()->sepp_instance = nf_instance;
                break;
            default:
                break;
            }

            ogs_info("[%s] (NF-discover) NF Profile updated [type:%s]",
                        nf_instance->id,
                        OpenAPI_nf_type_ToString(nf_instance->nf_type));
        }
    }
}
