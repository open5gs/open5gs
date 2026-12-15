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

#include "nausf-handler.h"
#include "nas-path.h"

static void clear_reused_confirmation(amf_ue_t *amf_ue, const char *uri)
{
    if (CHECK_5G_AKA_CONFIRMATION(amf_ue) &&
        !strcmp(amf_ue->confirmation_for_5g_aka.resource_uri, uri))
        CLEAR_5G_AKA_CONFIRMATION(amf_ue);
}

int amf_nausf_auth_handle_authenticate(
        amf_ue_t *amf_ue, ogs_sbi_message_t *message)
{
    int r;
    uint8_t rand[OGS_RAND_LEN];
    uint8_t hxres_star[OGS_MAX_RES_LEN];
    uint8_t autn[OGS_AUTN_LEN];
    OpenAPI_ue_authentication_ctx_t *UeAuthenticationCtx = NULL;
    OpenAPI_av5g_aka_t *AV5G_AKA = NULL;
    OpenAPI_links_value_schema_t *LinksValueSchemeValue = NULL;
    OpenAPI_map_t *LinksValueScheme = NULL;
    OpenAPI_lnode_t *node = NULL;

    bool rc;
    ogs_sbi_client_t *client = NULL;
    OpenAPI_uri_scheme_e scheme = OpenAPI_uri_scheme_NULL;
    char *fqdn = NULL;
    uint16_t fqdn_port = 0;
    ogs_sockaddr_t *addr = NULL, *addr6 = NULL;

    ogs_assert(amf_ue);
    ogs_assert(message);

    if (!message->http.location) {
        ogs_error("[%s] No http.location", amf_ue->suci);
        return OGS_ERROR;
    }

    UeAuthenticationCtx = message->UeAuthenticationCtx;
    if (!UeAuthenticationCtx) {
        ogs_error("[%s] No UeAuthenticationCtx", amf_ue->suci);
        return OGS_ERROR;
    }

    if (UeAuthenticationCtx->auth_type != OpenAPI_auth_type_5G_AKA) {
        ogs_error("[%s] Not supported Auth Method [%d]",
            amf_ue->suci, UeAuthenticationCtx->auth_type);
        return OGS_ERROR;
    }

    if (UeAuthenticationCtx->_5g_auth_data)
        AV5G_AKA = UeAuthenticationCtx->_5g_auth_data->av5g_aka;
    if (!AV5G_AKA) {
        ogs_error("[%s] No Av5gAka", amf_ue->suci);
        return OGS_ERROR;
    }

    if (!AV5G_AKA->rand) {
        ogs_error("[%s] No Av5gAka.rand", amf_ue->suci);
        return OGS_ERROR;
    }

    if (!AV5G_AKA->hxres_star) {
        ogs_error("[%s] No Av5gAka.hxresStar", amf_ue->suci);
        return OGS_ERROR;
    }

    if (!AV5G_AKA->autn) {
        ogs_error("[%s] No Av5gAka.autn", amf_ue->suci);
        return OGS_ERROR;
    }

    if (ogs_hex_from_string_checked(
                AV5G_AKA->rand, rand, sizeof(rand)) != OGS_OK) {
        ogs_error("[%s] Invalid Av5gAka.rand", amf_ue->suci);
        return OGS_ERROR;
    }

    if (ogs_hex_from_string_checked(
                AV5G_AKA->hxres_star,
                hxres_star, sizeof(hxres_star)) != OGS_OK) {
        ogs_error("[%s] Invalid Av5gAka.hxresStar", amf_ue->suci);
        return OGS_ERROR;
    }

    if (ogs_hex_from_string_checked(
                AV5G_AKA->autn, autn, sizeof(autn)) != OGS_OK) {
        ogs_error("[%s] Invalid Av5gAka.autn", amf_ue->suci);
        return OGS_ERROR;
    }

    if (!UeAuthenticationCtx->_links) {
        ogs_error("[%s] No _links", amf_ue->suci);
        return OGS_ERROR;
    }

    OpenAPI_list_for_each(UeAuthenticationCtx->_links, node) {
        LinksValueScheme = node->data;
        if (LinksValueScheme) {
            if (strcmp(LinksValueScheme->key,
                        OGS_SBI_RESOURCE_NAME_5G_AKA) == 0) {
                LinksValueSchemeValue = LinksValueScheme->value;
                break;
            }
        }
    }

    if (!LinksValueSchemeValue) {
        ogs_error("[%s] No _links.5g-aka", amf_ue->suci);
        return OGS_ERROR;
    }

    if (!LinksValueSchemeValue->href) {
        ogs_error("[%s] No _links.5g-aka.href", amf_ue->suci);
        return OGS_ERROR;
    }

    /*
     * TS 29.509 clause 6.1.6.3.5.2 defines the 5g-aka href as the
     * confirmation PUT target. Keep a client for that endpoint so the
     * AMF can also use it later to delete the authentication result.
     */
    rc = ogs_sbi_getaddr_from_uri(
            &scheme, &fqdn, &fqdn_port, &addr, &addr6,
            LinksValueSchemeValue->href);
    if (rc == false || scheme == OpenAPI_uri_scheme_NULL) {
        ogs_error("[%s] Invalid URI [%s]",
                amf_ue->suci, LinksValueSchemeValue->href);
        return OGS_ERROR;
    }

    client = ogs_sbi_client_find(scheme, fqdn, fqdn_port, addr, addr6);
    if (!client) {
        ogs_debug("[%s] ogs_sbi_client_add()", amf_ue->suci);
        client = ogs_sbi_client_add(scheme, fqdn, fqdn_port, addr, addr6);
        if (!client) {
            ogs_error("[%s] ogs_sbi_client_add() failed", amf_ue->suci);

            ogs_free(fqdn);
            ogs_freeaddrinfo(addr);
            ogs_freeaddrinfo(addr6);

            return OGS_ERROR;
        }
    }

    if (client != amf_ue->confirmation_for_5g_aka.client)
        OGS_SBI_SETUP_CLIENT(&amf_ue->confirmation_for_5g_aka, client);

    ogs_free(fqdn);
    ogs_freeaddrinfo(addr);
    ogs_freeaddrinfo(addr6);

    /*
     * A new challenge can reuse a confirmed AUSF resource. The serving
     * UE may still own the SUCI while a separate UE authenticates.
     * Neither UE should DELETE the superseded result on deregistration.
     * Clear only an exact URI match, leaving NAS keys and sessions intact.
     */
    clear_reused_confirmation(amf_ue, LinksValueSchemeValue->href);
    if (amf_ue->suci) {
        amf_ue_t *old_amf_ue = amf_ue_find_by_suci(amf_ue->suci);

        if (old_amf_ue && old_amf_ue != amf_ue)
            clear_reused_confirmation(old_amf_ue, LinksValueSchemeValue->href);
    }

    CLEAR_5G_AKA_PENDING(amf_ue);
    amf_ue->confirmation_for_5g_aka.pending_uri =
        ogs_strdup(LinksValueSchemeValue->href);
    ogs_assert(amf_ue->confirmation_for_5g_aka.pending_uri);

    memcpy(amf_ue->rand, rand, sizeof(amf_ue->rand));
    memcpy(amf_ue->hxres_star, hxres_star, sizeof(amf_ue->hxres_star));
    memcpy(amf_ue->autn, autn, sizeof(amf_ue->autn));

    /* Clear Security Context */
    CLEAR_SECURITY_CONTEXT(amf_ue);

    /* Allocate a native ngKSI different from the stored and received values.
     * nas.ue retains the initial request's ngKSI across authentication
     * retries. */
    amf_ue->nas.amf.tsc = 0;
    do {
        if (amf_ue->nas.amf.ksi < (OGS_NAS_KSI_NO_KEY_IS_AVAILABLE - 1))
            amf_ue->nas.amf.ksi++;
        else
            amf_ue->nas.amf.ksi = 0;
    } while (amf_ue->nas.amf.ksi == amf_ue->nas.ue.ksi);

    r = nas_5gs_send_authentication_request(amf_ue);
    ogs_expect(r == OGS_OK);
    ogs_assert(r != OGS_ERROR);

    return OGS_OK;
}

int amf_nausf_auth_handle_authenticate_confirmation(
        amf_ue_t *amf_ue, ogs_sbi_message_t *message)
{
    uint8_t kseaf[OGS_SHA256_DIGEST_SIZE];

    OpenAPI_confirmation_data_response_t *ConfirmationDataResponse;

    ogs_assert(amf_ue);
    ogs_assert(message);

    ConfirmationDataResponse = message->ConfirmationDataResponse;
    if (!ConfirmationDataResponse) {
        ogs_error("[%s] No ConfirmationDataResponse", amf_ue->suci);
        return OGS_ERROR;
    }

    /* SUPI and Kseaf are only present when the AUSF confirms success */
    if (ConfirmationDataResponse->auth_result ==
            OpenAPI_auth_result_AUTHENTICATION_SUCCESS) {
        if (ogs_supi_is_valid(ConfirmationDataResponse->supi) == false) {
            ogs_error("[%s] Invalid SUPI", amf_ue->suci);
            return OGS_ERROR;
        }

        if (!ConfirmationDataResponse->kseaf) {
            ogs_error("[%s] No Kseaf", amf_ue->suci);
            return OGS_ERROR;
        }

        if (ogs_hex_from_string_checked(ConfirmationDataResponse->kseaf,
                    kseaf, sizeof(kseaf)) != OGS_OK) {
            ogs_error("[%s] Invalid Kseaf", amf_ue->suci);
            return OGS_ERROR;
        }
    }

    amf_ue->auth_result = ConfirmationDataResponse->auth_result;
    if (amf_ue->auth_result == OpenAPI_auth_result_AUTHENTICATION_SUCCESS) {

        CLEAR_5G_AKA_CONFIRMATION(amf_ue);
        amf_ue->confirmation_for_5g_aka.resource_uri =
            amf_ue->confirmation_for_5g_aka.pending_uri;
        amf_ue->confirmation_for_5g_aka.pending_uri = NULL;
        /* A pending DELETE belongs to the previous confirmation. */
        amf_ue->confirmation_for_5g_aka.delete_xact_id = OGS_INVALID_POOL_ID;
        if (amf_ue->confirmation_for_5g_aka.confirmed_client)
            ogs_sbi_client_remove(amf_ue->confirmation_for_5g_aka.confirmed_client);
        amf_ue->confirmation_for_5g_aka.confirmed_client =
            amf_ue->confirmation_for_5g_aka.client;
        amf_ue->confirmation_for_5g_aka.client = NULL;

        /* KAMF needs the SUPI now. The serving UE keeps its sessions
         * until Security Mode Complete, even if its SUCI was different. */
        amf_ue_store_supi(amf_ue, ConfirmationDataResponse->supi);
        ogs_kdf_kamf(amf_ue->supi,
                amf_ue->abba, amf_ue->abba_len,
                kseaf, amf_ue->kamf);

        return OGS_OK;

    } else {

        CLEAR_5G_AKA_PENDING(amf_ue);
        ogs_error("[%s] Authentication failed", amf_ue->suci);
        return OGS_ERROR;
    }
}
