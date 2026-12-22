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

#include "core-config-private.h"

#if HAVE_CTYPE_H
#include <ctype.h>
#endif

#if HAVE_LIMITS_H
#include <limits.h>
#endif

#include "ogs-core.h"

int ogs_ascii_to_hex(char *in, int in_len, void *out, int out_len)
{
    int i = 0, j = 0, k = 0, hex;
    uint8_t *out_p = out;

    while(i < in_len && j < out_len) {
        if (!isspace((unsigned char)in[i])) {
            hex = isdigit((unsigned char)in[i]) ? in[i] - '0' :
                islower((unsigned char)in[i]) ?
                    in[i] - 'a' + 10 : in[i] - 'A' + 10;
            /*
             * Non-hex input may produce a negative value. Mask it before
             * shifting; input validation remains the checked API's job.
             */
            hex &= 0x0f;
            if ((k & 0x1) == 0) {
                out_p[j] = (hex << 4);
            } else {
                out_p[j] |= hex;
                j++;
            }
            k++;
        }
        i++;
    }

    return j;
}

int ogs_ascii_to_hex_checked(
        const char *in, int in_len, void *out, int out_len)
{
    int i;

    if (!in) {
        ogs_error("Missing hex input");
        return OGS_ERROR;
    }
    if (!out) {
        ogs_error("Missing hex output buffer");
        return OGS_ERROR;
    }

    if (in_len < 0 || out_len < 0 || out_len > INT_MAX / 2) {
        ogs_error("Invalid hex conversion length [input:%d output:%d]",
                in_len, out_len);
        return OGS_ERROR;
    }
    if (in_len != out_len * 2) {
        ogs_error("Invalid hex string length [%d], expected [%d]",
                in_len, out_len * 2);
        return OGS_ERROR;
    }

    for (i = 0; i < in_len; i++) {
        if (!((in[i] >= '0' && in[i] <= '9') ||
              (in[i] >= 'a' && in[i] <= 'f') ||
              (in[i] >= 'A' && in[i] <= 'F'))) {
            ogs_error("Invalid hex character [0x%02x] at offset [%d]",
                    (unsigned char)in[i], i);
            return OGS_ERROR;
        }
    }

    ogs_ascii_to_hex((char *)in, in_len, out, out_len);
    return OGS_OK;
}

void *ogs_hex_to_ascii(const void *in, int in_len, void *out, int out_len)
{
    char *p, *last;
    int i = 0, l, off = 0;

    p = out;
    last = p + out_len;
    p[0] = 0;

    l = (in_len - off) > out_len ? out_len : in_len - off;
    for (i = 0; i < l; i++) {
        p = ogs_slprintf(p, last, "%02x", ((char*)in)[off+i] & 0xff);
    }

    return out;
}

void *ogs_uint64_to_buffer(uint64_t num, int size, void *buffer)
{
    int i;
    uint8_t *buffer_p = buffer;
    for (i = 0; i < size; i++)
        buffer_p[i] = (num >> ((size-1-i) * 8)) & 0xff;

    return buffer;
}

uint64_t ogs_buffer_to_uint64(void *buffer, int size)
{
    uint64_t num = 0;
    uint8_t *buffer_p = buffer;
    int i;

    for (i = 0; i < size; i++) {
        num |= (((uint64_t)buffer_p[i]) << ((size-1-i) * 8));
    }

    return num;
}

void *ogs_bcd_to_buffer(const char *in, void *out, int *out_len)
{
    int i = 0;
    uint8_t *out_p = out;
    int in_len = strlen(in);

    for (i = 0; i < in_len; i++) {
        if (i & 0x01)
            out_p[i>>1] = out_p[i>>1] | (((in[i] - 0x30) << 4) & 0xF0);
        else
            out_p[i>>1] = (in[i] - 0x30) & 0x0F;
    }

    *out_len = (in_len + 1) / 2;
    if (in_len & 0x01) {
        out_p[(*out_len)-1] |= 0xF0;
    }

    return out;
}

void *ogs_bcd_to_buffer_reverse_order(const char *in, void *out, int *out_len)
{
    int i = 0;
    uint8_t *out_p = out;
    int in_len = strlen(in);

    for (i = 0; i < in_len; i++) {
        if (i & 0x01)
            out_p[i>>1] = out_p[i>>1] | ((in[i] - 0x30) & 0x0F);
        else
            out_p[i>>1] = ((in[i] - 0x30) << 4) & 0xF0;
    }

    *out_len = (in_len + 1) / 2;
    if (in_len & 0x01) {
        out_p[(*out_len)-1] |= 0xF0;
    }

    return out;
}

/*
 * Decode TBCD (two digits per octet, low nibble first; 0xF in the high
 * nibble of the last octet marks an odd number of digits) into
 * a NUL-terminated ASCII string.
 *
 * Return out, or NULL if a nibble is not a decimal digit, or if all
 * digits and the NUL do not fit in out_len. Nothing is written on
 * failure : a truncated or mistyped identity would still look like a
 * valid one.
 */
void *ogs_buffer_to_bcd(const uint8_t *in, int in_len, void *out, int out_len)
{
    int i, num_of_digit;
    uint8_t *out_p = out;

    if (in_len < 0 || in_len > INT_MAX / 2)
        return NULL;

    num_of_digit = in_len * 2;
    if (in_len > 0 && (in[in_len-1] & 0xF0) == 0xF0)
        num_of_digit--;

    if (out_len < num_of_digit + 1)
        return NULL;

    /*
     * Only 0..9 are digits, the odd-length filler dropped above being the
     * one exception. 0x30 + nibble turns 0xa..0xf into ':' ';' '<' '='
     * '>' '?' instead, and these identities end up in SBI resource path
     * components, hash keys and database queries.
     */
    for (i = 0; i < num_of_digit; i++) {
        uint8_t digit = (i & 1) ?
            ((in[i/2] & 0xF0) >> 4) : (in[i/2] & 0x0F);
        if (digit > 9)
            return NULL;
    }

    for (i = 0; i < in_len; i++) {
        out_p[i*2] = 0x30 + (in[i] & 0x0F);
        out_p[i*2+1] = 0x30 + ((in[i] & 0xF0) >> 4);
    }
    /* The filler, if any, is overwritten by the NUL */
    out_p[num_of_digit] = 0;

    return out;
}

char ogs_from_hex(char ch)
{
    return isdigit(ch) ? ch - '0' : tolower(ch) - 'a' + 10;
}

char ogs_to_hex(char ch)
{
    static char hex[] = "0123456789ABCDEF";
    return hex[ch & 15];
}

char *ogs_uint24_to_0string(ogs_uint24_t x)
{
    return ogs_msprintf("%06x", x.v);
}

char *ogs_uint28_to_0string(uint32_t x)
{
    return ogs_msprintf("%07x", x);
}

char *ogs_uint32_to_0string(uint32_t x)
{
    return ogs_msprintf("%08x", x);
}

char *ogs_uint36_to_0string(uint64_t x)
{
    return ogs_msprintf("%09llx", (long long)x);
}

char *ogs_uint64_to_0string(uint64_t x)
{
    return ogs_msprintf("%016llx", (long long)x);
}

char *ogs_uint64_to_string(uint64_t x)
{
    /*
     * Zero is written as "0", not as an empty string, so that the result
     * can always be read back with ogs_uint64_from_string().
     */
    return ogs_msprintf("%llx", (unsigned long long)x);
}

/* Return the value of one digit in the given base, or -1 if it is not one */
static int digit_value(char ch, int base)
{
    int value;

    /*
     * Compare characters explicitly instead of using isdigit()/isxdigit(),
     * which depend on the locale.
     */
    if (ch >= '0' && ch <= '9')
        value = ch - '0';
    else if (ch >= 'a' && ch <= 'f')
        value = ch - 'a' + 10;
    else if (ch >= 'A' && ch <= 'F')
        value = ch - 'A' + 10;
    else
        return -1;

    if (value >= base)
        return -1;

    return value;
}

bool ogs_uint64_from_string(uint64_t *out, const char *in, int base)
{
    const char *p = NULL;
    uint64_t value = 0;

    ogs_assert(out);
    /* Only the bases used by Open5GS are supported */
    ogs_assert(base == 10 || base == 16);

    if (!in || !*in) {
        ogs_error("Missing or empty input string");
        return false;
    }

    /*
     * strtoull() is not used because it skips leading whitespace and
     * accepts a sign and a "0x" prefix. Received protocol fields must
     * consist of digits only.
     * Input may contain a SUPI. Report the position, never the value.
     */
    for (p = in; *p; p++) {
        int digit = digit_value(*p, base);

        if (digit < 0) {
            ogs_error("Invalid base-%d digit at offset %zu",
                    base, (size_t)(p - in));
            return false;
        }

        /* Check before multiplying so that 'value' never overflows */
        if (value > (UINT64_MAX - (uint64_t)digit) / (uint64_t)base) {
            ogs_error("Base-%d value exceeds 64 bits", base);
            return false;
        }

        value = value * (uint64_t)base + (uint64_t)digit;
    }

    *out = value;
    return true;
}

bool ogs_uint24_from_string(ogs_uint24_t *out, const char *in, int base)
{
    uint64_t value = 0;

    ogs_assert(out);

    if (ogs_uint64_from_string(&value, in, base) == false) {
        ogs_error("Invalid base-%d input for 24-bit conversion", base);
        return false;
    }

    /* Do not silently truncate a value such as "1000001" to 1 */
    if (value > 0xffffff) {
        ogs_error("Base-%d value exceeds 24 bits", base);
        return false;
    }

    out->v = (uint32_t)value;
    return true;
}

double *ogs_alloc_double(double value)
{
    double *mem = (double *)ogs_calloc(1, sizeof(double));
    if (!mem) {
        ogs_error("No memory");
        return NULL;
    }

    *mem = value;

    return mem;
}
