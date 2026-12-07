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

#include "ogs-diameter-common.h"

#define CHECK_dict_search( _type, _criteria, _what, _result )    \
    CHECK_FCT(  fd_dict_search( fd_g_config->cnf_dict, (_type), (_criteria), (_what), (_result), ENOENT) );

struct dict_object *ogs_diam_session_id = NULL;
struct dict_object *ogs_diam_termination_cause = NULL;
struct dict_object *ogs_diam_origin_host = NULL;
struct dict_object *ogs_diam_origin_realm = NULL;
struct dict_object *ogs_diam_destination_host = NULL;
struct dict_object *ogs_diam_destination_realm = NULL;
struct dict_object *ogs_diam_user_name = NULL;
struct dict_object *ogs_diam_origin_state_id = NULL;
struct dict_object *ogs_diam_event_timestamp = NULL;
struct dict_object *ogs_diam_subscription_id = NULL;
struct dict_object *ogs_diam_subscription_id_type = NULL;
struct dict_object *ogs_diam_subscription_id_data = NULL;
struct dict_object *ogs_diam_auth_session_state = NULL;
struct dict_object *ogs_diam_auth_application_id = NULL;
struct dict_object *ogs_diam_auth_request_type = NULL;
struct dict_object *ogs_diam_re_auth_request_type = NULL;
struct dict_object *ogs_diam_result_code = NULL;
struct dict_object *ogs_diam_experimental_result = NULL;
struct dict_object *ogs_diam_experimental_result_code = NULL;
struct dict_object *ogs_diam_vendor_specific_application_id = NULL;
struct dict_object *ogs_diam_mip6_agent_info = NULL;
struct dict_object *ogs_diam_mip_home_agent_address = NULL;
struct dict_object *ogs_diam_authorization_lifetime = NULL;
struct dict_object *ogs_diam_auth_grace_period = NULL;
struct dict_object *ogs_diam_session_timeout = NULL;
struct dict_object *ogs_diam_service_context_id = NULL;
struct dict_object *ogs_diam_rat_type = NULL;
struct dict_object *ogs_diam_service_selection = NULL;
struct dict_object *ogs_diam_visited_plmn_id = NULL;
struct dict_object *ogs_diam_visited_network_identifier = NULL;

struct dict_object *ogs_diam_vendor = NULL;
struct dict_object *ogs_diam_vendor_id = NULL;

extern int ogs_dict_common_entry(char *conffile);

int ogs_diam_message_init()
{
    vendor_id_t id = OGS_3GPP_VENDOR_ID;

    ogs_assert(ogs_dict_common_entry(NULL) == 0);

    CHECK_dict_search( DICT_VENDOR, VENDOR_BY_ID, (void *)&id, &ogs_diam_vendor);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Vendor-Id", &ogs_diam_vendor_id);

    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Session-Id", &ogs_diam_session_id);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME, "Termination-Cause", &ogs_diam_termination_cause);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Origin-Host", &ogs_diam_origin_host);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Origin-Realm", &ogs_diam_origin_realm);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Destination-Host", &ogs_diam_destination_host);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Destination-Realm", &ogs_diam_destination_realm);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "User-Name", &ogs_diam_user_name);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME, "Origin-State-Id", &ogs_diam_origin_state_id);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME, "Event-Timestamp", &ogs_diam_event_timestamp);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Subscription-Id", &ogs_diam_subscription_id);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Subscription-Id-Type", &ogs_diam_subscription_id_type);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Subscription-Id-Data", &ogs_diam_subscription_id_data);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Auth-Session-State", &ogs_diam_auth_session_state);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Auth-Application-Id", &ogs_diam_auth_application_id);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Auth-Request-Type", &ogs_diam_auth_request_type);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Re-Auth-Request-Type", &ogs_diam_re_auth_request_type);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Result-Code", &ogs_diam_result_code);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Experimental-Result", &ogs_diam_experimental_result);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Experimental-Result-Code", &ogs_diam_experimental_result_code);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Vendor-Specific-Application-Id", &ogs_diam_vendor_specific_application_id);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "MIP6-Agent-Info", &ogs_diam_mip6_agent_info);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "MIP-Home-Agent-Address", &ogs_diam_mip_home_agent_address);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Authorization-Lifetime", &ogs_diam_authorization_lifetime);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Auth-Grace-Period", &ogs_diam_auth_grace_period);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Session-Timeout", &ogs_diam_session_timeout);
    CHECK_dict_search( DICT_AVP, AVP_BY_NAME, "Service-Context-Id", &ogs_diam_service_context_id);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME_ALL_VENDORS, "RAT-Type", &ogs_diam_rat_type);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME_ALL_VENDORS, "Service-Selection", &ogs_diam_service_selection);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME_ALL_VENDORS, "Visited-PLMN-Id", &ogs_diam_visited_plmn_id);
    CHECK_dict_search(DICT_AVP, AVP_BY_NAME_ALL_VENDORS, "Visited-Network-Identifier", &ogs_diam_visited_network_identifier);

    return 0;
}

int ogs_diam_message_session_id_set(
        struct msg *msg, uint8_t *sid, size_t sidlen)
{
    struct avp *avp;
    union avp_value val;

    /* Create an AVP to hold it */
    CHECK_FCT( fd_msg_avp_new( ogs_diam_session_id, 0, &avp ) );

    /* Set its value */
    memset(&val, 0, sizeof(val));
    val.os.data = sid;
    val.os.len  = sidlen;
    CHECK_FCT( fd_msg_avp_setvalue( avp, &val ) );

    /* Add it to the message */
    CHECK_FCT( fd_msg_avp_add( msg, MSG_BRW_FIRST_CHILD, avp ) );

    return 0;
}

int ogs_diam_message_experimental_rescode_set(
        struct msg *msg, uint32_t result_code)
{
    struct avp *avp;
    struct avp *avp_vendor;
    struct avp *avp_experimental_result_code;
    union avp_value value;

    CHECK_FCT( fd_msg_avp_new(ogs_diam_experimental_result, 0, &avp) );

    CHECK_FCT( fd_msg_avp_new(ogs_diam_vendor_id, 0, &avp_vendor) );
    value.u32 = OGS_3GPP_VENDOR_ID;
    CHECK_FCT( fd_msg_avp_setvalue(avp_vendor, &value) );
    CHECK_FCT( fd_msg_avp_add(avp, MSG_BRW_LAST_CHILD, avp_vendor) );

    CHECK_FCT( fd_msg_avp_new(
            ogs_diam_experimental_result_code, 0, &avp_experimental_result_code) );
    value.u32 = result_code;
    CHECK_FCT( fd_msg_avp_setvalue(avp_experimental_result_code, &value) );
    CHECK_FCT( fd_msg_avp_add(
            avp, MSG_BRW_LAST_CHILD, avp_experimental_result_code) );

    CHECK_FCT( fd_msg_avp_add(msg, MSG_BRW_LAST_CHILD, avp) );

    CHECK_FCT( fd_msg_add_origin(msg, 0) );

    return 0;
}

int ogs_diam_message_result_code_set(struct msg *msg, uint32_t result_code)
{
    struct dict_enumval_request request;
    struct dict_object *entry = NULL;
    struct dict_enumval_data data;

    /*
     * Result-Code and 3GPP Experimental-Result-Code can have the same
     * numeric value (e.g. 5004). The caller must distinguish between
     * them and use ogs_diam_message_experimental_rescode_set() for
     * 3GPP results.
     *
     * Look up the Result-Code name in the freeDiameter dictionary.
     * fd_msg_rescode_set() updates the E bit according to the result
     * code and adds the Origin-Host and Origin-Realm AVPs.
     */
    memset(&request, 0, sizeof(request));
    CHECK_FCT( fd_dict_search(fd_g_config->cnf_dict, DICT_TYPE,
                TYPE_OF_AVP, ogs_diam_result_code, &request.type_obj, ENOENT) );

    request.search.enum_value.u32 = result_code;
    CHECK_FCT( fd_dict_search(fd_g_config->cnf_dict, DICT_ENUMVAL,
                ENUMVAL_BY_STRUCT, &request, &entry, ENOENT) );
    CHECK_FCT( fd_dict_getval(entry, &data) );

    return fd_msg_rescode_set(msg, data.enum_name, NULL, NULL, 1);
}

int ogs_diam_message_vendor_specific_appid_set(struct msg *msg, uint32_t app_id)
{
    struct avp *avp;
    struct avp *avp_vendor;
    struct avp *avp_vendor_specific_application_id;
    union avp_value value;

    CHECK_FCT( fd_msg_avp_new(ogs_diam_vendor_specific_application_id, 0, &avp) );

    CHECK_FCT( fd_msg_avp_new(ogs_diam_vendor_id, 0, &avp_vendor) );
    value.u32 = OGS_3GPP_VENDOR_ID;
    CHECK_FCT( fd_msg_avp_setvalue(avp_vendor, &value) );
    CHECK_FCT( fd_msg_avp_add(avp, MSG_BRW_LAST_CHILD, avp_vendor) );

    CHECK_FCT( fd_msg_avp_new(
            ogs_diam_auth_application_id, 0, &avp_vendor_specific_application_id) );
    value.u32 = app_id;
    CHECK_FCT(
            fd_msg_avp_setvalue(avp_vendor_specific_application_id, &value) );
    CHECK_FCT( fd_msg_avp_add(avp, MSG_BRW_LAST_CHILD,
                avp_vendor_specific_application_id) );

    CHECK_FCT( fd_msg_avp_add(msg, MSG_BRW_LAST_CHILD, avp) );

    return 0;
}

/*
 * An AVP that freeDiameter could not resolve against the dictionary
 * (for example a known AVP code sent with the V flag set and Vendor-Id 0,
 * or with a Vendor-Id that does not match the code) has no model, and
 * its hdr->avp_value is NULL. An AVP that resolved but whose value could
 * not be interpreted (wrong length for its type, or a failed type check)
 * has a model but still no value. Code that walks AVPs with
 * fd_msg_browse() and switches on hdr->avp_code must skip both before
 * using hdr->avp_value. A grouped AVP has no value by design, so only
 * its model is checked.
 */
bool ogs_diam_avp_is_resolved(struct avp *avp)
{
    struct dict_object *model = NULL;
    struct dict_avp_data dictdata;
    struct avp_hdr *hdr = NULL;

    if (!avp)
        return false;
    if (fd_msg_model(avp, &model) != 0 || !model)
        return false;
    if (fd_dict_getval(model, &dictdata) != 0)
        return false;
    if (dictdata.avp_basetype == AVP_TYPE_GROUPED)
        return true;
    if (fd_msg_avp_hdr(avp, &hdr) != 0 || !hdr)
        return false;

    return hdr->avp_value != NULL;
}

/*
 * Same as fd_msg_search_avp(), but never returns an AVP that does not
 * resolve against the dictionary.
 *
 * fd_msg_search_avp() matches on AVP code and Vendor-Id only. An AVP with
 * a matching code and vendor that freeDiameter cannot resolve (for example
 * the V flag set with Vendor-Id 0 and the M bit clear) is accepted as an
 * unknown optional AVP and returned with hdr->avp_value == NULL. This
 * function parses each candidate against the dictionary and returns the
 * first one that parses without error and resolves (see
 * ogs_diam_avp_is_resolved()), as freeDiameter's fd_msg_search_avp() does
 * from freeDiameter/freeDiameter@12b832a. Other candidates are skipped.
 */
int ogs_diam_msg_search_avp(msg_or_avp *reference,
        struct dict_object *what, struct avp **avp)
{
    struct avp *nextavp = NULL;
    struct avp_hdr *hdr = NULL;
    struct dict_avp_data dictdata;
    struct dictionary *dict = NULL;

    CHECK_PARAMS(reference && what);
    CHECK_FCT(fd_dict_getval(what, &dictdata));
    CHECK_FCT(fd_dict_getdict(what, &dict));

    CHECK_FCT(fd_msg_browse(reference, MSG_BRW_FIRST_CHILD, &nextavp, NULL));
    while (nextavp) {
        CHECK_FCT(fd_msg_avp_hdr(nextavp, &hdr));
        if (hdr->avp_code == dictdata.avp_code &&
            hdr->avp_vendor == dictdata.avp_vendor) {
            /* Keep it only if it parses and resolves */
            if (fd_msg_parse_dict(nextavp, dict, NULL) == 0 &&
                ogs_diam_avp_is_resolved(nextavp))
                break;
        }
        CHECK_FCT(fd_msg_browse(nextavp, MSG_BRW_NEXT, &nextavp, NULL));
    }

    if (avp)
        *avp = nextavp;

    if (avp || nextavp)
        return 0;

    return ENOENT;
}
