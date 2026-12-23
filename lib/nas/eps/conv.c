/*
 * Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>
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

#include "ogs-nas-eps.h"

int ogs_nas_eps_imsi_to_bcd(
    const ogs_nas_mobile_identity_imsi_t *imsi, uint8_t imsi_len, char *bcd)
{
    uint8_t digits[OGS_MAX_IMSI_BCD_LEN];
    int num_of_digit = OGS_MAX_IMSI_BCD_LEN;
    int i;

    ogs_assert(imsi);
    ogs_assert(bcd);

    if (imsi_len != sizeof(*imsi)) {
        ogs_error("Invalid IMSI length [%d], expected [%zu]",
                imsi_len, sizeof(*imsi));
        return OGS_ERROR;
    }

    digits[0] = imsi->digit1;
    digits[1] = imsi->digit2;
    digits[2] = imsi->digit3;
    digits[3] = imsi->digit4;
    digits[4] = imsi->digit5;
    digits[5] = imsi->digit6;
    digits[6] = imsi->digit7;
    digits[7] = imsi->digit8;
    digits[8] = imsi->digit9;
    digits[9] = imsi->digit10;
    digits[10] = imsi->digit11;
    digits[11] = imsi->digit12;
    digits[12] = imsi->digit13;
    digits[13] = imsi->digit14;
    digits[14] = imsi->digit15;

    /*
     * An even number of digits leaves digit15 as the 0xf filler
     * (TS 24.008 10.5.1.4). Do not drop another value there : a 15-digit
     * IMSI announced as even would become the 14-digit IMSI of another
     * subscriber.
     */
    if (!imsi->odd_even) {
        if (imsi->digit15 != 0xf) {
            ogs_error("Invalid IMSI filler [0x%x], expected [0xf]",
                    (unsigned int)imsi->digit15);
            return OGS_ERROR;
        }
        num_of_digit--;
    }

    /*
     * An IMSI has decimal digits only (TS 23.003 2.2). '0' + 0xa..0xf would
     * store ':'..'?' instead of a digit.
     *
     * Check every digit before writing, to leave bcd[] unchanged on error.
     */
    for (i = 0; i < num_of_digit; i++) {
        if (digits[i] > 9) {
            ogs_error("Invalid IMSI digit%d [0x%x], expected [0..9]",
                    i + 1, (unsigned int)digits[i]);
            return OGS_ERROR;
        }
    }

    for (i = 0; i < num_of_digit; i++)
        bcd[i] = '0' + digits[i];
    bcd[num_of_digit] = 0;

    return OGS_OK;
}

void ogs_nas_imsi_to_buffer(
    const ogs_nas_mobile_identity_imsi_t *imsi, uint8_t imsi_len,
    uint8_t *buf, uint8_t *buf_len)
{
    buf[0] = ((('0' + imsi->digit2) << 4) & 0xf0) |
                (('0' + imsi->digit1) & 0x0f);
    buf[1] = ((('0' + imsi->digit4) << 4) & 0xf0) |
                (('0' + imsi->digit3) & 0x0f);
    buf[2] = ((('0' + imsi->digit6) << 4) & 0xf0) |
                (('0' + imsi->digit5) & 0x0f);
    buf[3] = ((('0' + imsi->digit8) << 4) & 0xf0) |
                (('0' + imsi->digit7) & 0x0f);
    buf[4] = ((('0' + imsi->digit10) << 4) & 0xf0) |
                (('0' + imsi->digit9) & 0x0f);
    buf[5] = ((('0' + imsi->digit12) << 4) & 0xf0) |
                (('0' + imsi->digit11) & 0x0f);
    buf[6] = ((('0' + imsi->digit14) << 4) & 0xf0) |
                (('0' + imsi->digit13) & 0x0f);
    buf[7] = ((('0' + imsi->digit15)) & 0x0f);

    *buf_len = imsi_len;
    if (!imsi->odd_even) { /* if imsi length is even */
        (*buf_len)--;
        if ((buf[*buf_len] & 0xf) != 0xf)
            ogs_warn("Spec warning : buf[%d] = 0x%x", *buf_len, buf[*buf_len]);
    }
}
