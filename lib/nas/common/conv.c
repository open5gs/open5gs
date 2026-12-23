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

#include "ogs-nas-common.h"

int ogs_nas_imeisv_to_bcd(
    ogs_nas_mobile_identity_imeisv_t *imeisv, uint8_t imeisv_len, char *bcd)
{
    uint8_t digits[OGS_MAX_IMEISV_BCD_LEN];
    int i;

    /* IMEISV contains exactly 16 digits: 9 NAS octets with even parity.
     * Check before writing, so invalid input leaves the stored identity
     * untouched and cannot reach the unbounded BCD-to-buffer converters. */
    if (imeisv_len != sizeof(*imeisv)) {
        ogs_error("Invalid IMEISV length [%d], expected [%zu]",
                imeisv_len, sizeof(*imeisv));
        return OGS_ERROR;
    }
    if (imeisv->odd_even) {
        ogs_error("Invalid IMEISV odd/even [%d], expected [0]",
                imeisv->odd_even);
        return OGS_ERROR;
    }

    /* Preserve the existing tolerance for a nonstandard filler. It is
     * outside the 16 digits copied below, so it cannot enlarge bcd[]. */
    if (imeisv->digit17 != 0xf)
        ogs_error("Invalid IMEISV filler [0x%x], expected [0xf]; ignored",
                (unsigned int)imeisv->digit17);

    digits[0] = imeisv->digit1;
    digits[1] = imeisv->digit2;
    digits[2] = imeisv->digit3;
    digits[3] = imeisv->digit4;
    digits[4] = imeisv->digit5;
    digits[5] = imeisv->digit6;
    digits[6] = imeisv->digit7;
    digits[7] = imeisv->digit8;
    digits[8] = imeisv->digit9;
    digits[9] = imeisv->digit10;
    digits[10] = imeisv->digit11;
    digits[11] = imeisv->digit12;
    digits[12] = imeisv->digit13;
    digits[13] = imeisv->digit14;
    digits[14] = imeisv->digit15;
    digits[15] = imeisv->digit16;

    /*
     * All 16 digits are decimal (TS 23.003 6.2.2). '0' + 0xa..0xf would
     * store ':'..'?' instead of a digit.
     *
     * The MME converts bcd[] back to TBCD and sends it to the SMF as the
     * ME Identity in Create Session Request. ogs_buffer_to_bcd() in the SMF
     * fails on such a digit and the SMF rejects the whole session. Fail
     * here instead : the MME and AMF then skip storing this IMEISV and
     * continue the procedure.
     *
     * Check every digit before writing, to leave bcd[] unchanged on error.
     */
    for (i = 0; i < OGS_MAX_IMEISV_BCD_LEN; i++) {
        if (digits[i] > 9) {
            ogs_error("Invalid IMEISV digit%d [0x%x], expected [0..9]",
                    i + 1, (unsigned int)digits[i]);
            return OGS_ERROR;
        }
    }

    for (i = 0; i < OGS_MAX_IMEISV_BCD_LEN; i++)
        bcd[i] = '0' + digits[i];
    bcd[OGS_MAX_IMEISV_BCD_LEN] = 0;
    return OGS_OK;
}

void *ogs_nas_imeisv_bcd_to_buffer(const char *in, uint8_t *out, int *out_len)
{

    /*
     * TS38.413
     * 9.3.1.54 Masked IMEISV
     *
     * The first to fourth bits correspond to the first digit of the IMEISV,
     * the fifth to eighth bits correspond to the second digit of the IMEISV,
     * and so on
     *
     * IMEISV buffer uses different ordering.
     * So, I'll other function instead of ogs_bcd_to_buffer();
     *
     */

    return ogs_bcd_to_buffer_reverse_order(in, out, out_len);
}

int ogs_nas_gprs_timer_from_sec(
        ogs_nas_gprs_timer_t *gprs_timer, ogs_time_t sec)
{
    ogs_time_t timer_value = sec;

    ogs_assert(gprs_timer);
    memset(gprs_timer, 0, sizeof(*gprs_timer));

    if (timer_value <= 63) {
        if (timer_value%2 != 0) {
            ogs_error("Not multiples of 2 seconds");
            return OGS_ERROR;
        }
        gprs_timer->value = timer_value / 2;
    } else {
        if (timer_value%60 != 0) {
            ogs_error("Not multiples of 1 minute");
            return OGS_ERROR;
        }
        timer_value /= 60; /* multiples of 1 minute */
        if (timer_value <= 31) {
            gprs_timer->unit = OGS_NAS_GPRS_TIMER_UNIT_MULTIPLES_OF_1_MM;
            gprs_timer->value = timer_value;
        } else {
            if (timer_value%6 != 0) {
                ogs_error("Not multiples of decihours(= 6 minutes)");
                return OGS_ERROR;
            }
            timer_value /= 6; /* multiples of decihours = 6 minutes */
            if (timer_value <= 31) {
                gprs_timer->unit = OGS_NAS_GPRS_TIMER_UNIT_MULTIPLES_OF_DECI_HH;
                gprs_timer->value = timer_value;
            } else {
                ogs_error("Overflow!");
                return OGS_ERROR;
            }
        }
    }

    return OGS_OK;
}

int ogs_nas_gprs_timer_3_from_sec(
        ogs_nas_gprs_timer_t *gprs_timer, ogs_time_t sec)
{
    ogs_time_t timer_value = sec;

    ogs_assert(gprs_timer);
    memset(gprs_timer, 0, sizeof(*gprs_timer));

    if (timer_value <= 63) {
        if (timer_value%2 != 0) {
            ogs_error("Not multiples of 2 seconds");
            return OGS_ERROR;
        }
        gprs_timer->unit = OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_2_SS;
        gprs_timer->value = timer_value / 2;
    } else {
        if (timer_value%30 != 0) {
            ogs_error("Not multiples of 30 seconds");
            return OGS_ERROR;
        }
        timer_value /= 30; /* multiples of 30 seconds */
        if (timer_value <= 31) {
            gprs_timer->unit = OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_30_SS;
            gprs_timer->value = timer_value;
        } else {
            if (timer_value%2 != 0) {
                ogs_error("Not multiples of 1 minute");
                return OGS_ERROR;
            }
            timer_value /= 2; /* multiples of 1 minute */
            if (timer_value <= 31) {
                gprs_timer->unit = OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_1_MM;
                gprs_timer->value = timer_value;
            } else {
                if (timer_value%10 != 0) {
                    ogs_error("Not multiples of decihours(= 10 minutes)");
                    return OGS_ERROR;
                }
                timer_value /= 10; /* multiples of decihours = 10 mintues */
                if (timer_value <= 31) {
                    gprs_timer->unit = OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_10_MM;
                    gprs_timer->value = timer_value;
                } else {
                    if (timer_value%6 != 0) {
                        ogs_error("Not multiples of 1 hour");
                        return OGS_ERROR;
                    }
                    timer_value /= 6; /* multiples of 1 hour */
                    if (timer_value <= 31) {
                        gprs_timer->unit =
                            OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_1_HH;
                        gprs_timer->value = timer_value;
                    } else {
                        if (timer_value%10 != 0) {
                            ogs_error("Not multiples of 10 hours");
                            return OGS_ERROR;
                        }
                        timer_value /= 10; /* multiples of 10 hours */
                        if (timer_value <= 31) {
                            gprs_timer->unit =
                                OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_10_HH;
                            gprs_timer->value = timer_value;
                        } else {
                            if (timer_value%32 != 0) {
                                ogs_error("Not multiples of 10 hours");
                                return OGS_ERROR;
                            }
                            timer_value /= 32; /* multiples of 320 hours */
                            if (timer_value <= 31) {
                                gprs_timer->unit =
                                    OGS_NAS_GPRS_TIMER_3_UNIT_MULTIPLES_OF_320_HH;
                                gprs_timer->value = timer_value;
                            } else {
                                ogs_error("Overflow!");
                                return OGS_ERROR;
                            }
                        }
                    }
                }
            }
        }
    }

    return OGS_OK;
}
