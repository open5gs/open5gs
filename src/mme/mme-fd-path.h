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

#ifndef MME_FD_PATH_H
#define MME_FD_PATH_H

#include "mme-context.h"

#ifdef __cplusplus
extern "C" {
#endif

int mme_fd_init(void);
void mme_fd_final(void);

/* MME Sends Authentication Information Request to HSS */
void mme_s6a_send_air(enb_ue_t *enb_ue, mme_ue_t *mme_ue,
    ogs_nas_authentication_failure_parameter_t
        *authentication_failure_parameter);
void mme_s6a_send_air_from_gn(enb_ue_t *enb_ue, mme_ue_t *mme_ue,
    ogs_gtp_xact_t *gtp_xact);

/* MME Sends Update Location Request to HSS */
void mme_s6a_send_ulr(enb_ue_t *enb_ue, mme_ue_t *mme_ue, uint32_t extra_ulr_flags);
/* MME Sends Purge UE Request to HSS */
void mme_s6a_send_pur(enb_ue_t *enb_ue, mme_ue_t *mme_ue);

/*
 * Decode an MSISDN or A-MSISDN AVP and store both of its forms.
 *
 * Whole 0xff octets after the number are dropped. TBCD needs only one filler
 * nibble, but a number that an HSS pads further is still unambiguous. Any
 * other octet after the number makes it invalid, instead of being cut off :
 *
 *   21 43 65 87 09 21 43 f5       : 123456789012345
 *   21 43 65 87 09 21 43 f5 ff ff : 123456789012345
 *   21 43 65 87 09 21 43 f5 12    : invalid
 *   21 43 65 87 09 21 43 f5 ff 34 : invalid
 *
 * msisdn needs OGS_MAX_MSISDN_LEN bytes and msisdn_bcd needs
 * OGS_MAX_MSISDN_BCD_LEN + 1. Return OGS_ERROR with nothing stored if the
 * number is empty, too long or not decimal.
 */
int mme_s6a_store_msisdn(const uint8_t *data, size_t len,
        uint8_t *msisdn, int *msisdn_len, char *msisdn_bcd);

/* MME Sends ME Identity Check Request to EIR */
void mme_s13_send_ecr(enb_ue_t *enb_ue, mme_ue_t *mme_ue);

#ifdef __cplusplus
}
#endif

#endif /* MME_FD_PATH_H */

