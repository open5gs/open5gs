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

#include "ogs-core.h"
#include "core/abts.h"

static void conv_test1(abts_case *tc, void *data)
{
    ogs_log_level_e saved_log_level;
    uint8_t expected[4] = { 0x01, 0xab, 0xCD, 0xef };
    uint8_t output[4] = { 0xff, 0xff, 0xff, 0xff };
    char non_ascii[8] = {
        '0', '1', 'a', 'b', 'C', 'D', (char)0x80, 'f' };

    ABTS_INT_EQUAL(tc, OGS_OK,
            ogs_hex_from_string_checked(
                "01abCDef", output, sizeof(output)));
    ABTS_TRUE(tc, memcmp(expected, output, sizeof(output)) == 0);

    saved_log_level = ogs_log_get_domain_level(OGS_LOG_DOMAIN);
    ogs_log_set_domain_level(OGS_LOG_DOMAIN, OGS_LOG_FATAL);

    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked("01abCD", 6, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked(
                "01abCDef00", 10, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked("01abCDe", 7, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked("01abCDZf", 8, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked("01abCD f", 8, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked(
                non_ascii, sizeof(non_ascii), output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked(NULL, 0, output, sizeof(output)));
    ABTS_INT_EQUAL(tc, OGS_ERROR,
            ogs_ascii_to_hex_checked("01abCDef", 8, NULL, sizeof(output)));

    ogs_log_set_domain_level(OGS_LOG_DOMAIN, saved_log_level);

    ABTS_TRUE(tc, memcmp(expected, output, sizeof(output)) == 0);
}

static void conv_test2(abts_case *tc, void *data)
{
#define K "4   6  5B5    CE8   B199B49FAA5F0A2EE238A6BC   "
#define OP "5F1D289C  5D354D0A 140C2548   F5F3E3BA"
#define OPc "E8ED2 89D EBA9 52E4 283B 54E8 8E61 83CA"
#define AMF "8000"
    uint8_t k[16] = {
        0x46, 0x5B, 0x5C, 0xE8, 0xB1, 0x99, 0xB4, 0x9F,
        0xAA, 0x5F, 0x0A, 0x2E, 0xE2, 0x38, 0xA6, 0xBC };
    uint8_t op[16] = {
        0x5F, 0x1D, 0x28, 0x9C, 0x5D, 0x35, 0x4D, 0x0A,
        0x14, 0x0C, 0x25, 0x48, 0xF5, 0xF3, 0xE3, 0xBA };
    uint8_t opc[16] = {
        0xE8, 0xED, 0x28, 0x9D, 0xEB, 0xA9, 0x52, 0xE4,
        0x28, 0x3B, 0x54, 0xE8, 0x8E, 0x61, 0x83, 0xCA };
    uint8_t amf[2] = { 0x80, 0x00 };
#define LOWER "    12abcdE   F"
    uint8_t lower[4] = { 0x12, 0xab, 0xcd, 0xef };

    char buffer[16];

    ABTS_TRUE(tc, memcmp(k,
                ogs_hex_from_string(K, buffer, sizeof(buffer)), 16) == 0);

    ABTS_TRUE(tc, memcmp(op,
                ogs_hex_from_string(OP, buffer, sizeof(buffer)), 16) == 0);

    ABTS_TRUE(tc, memcmp(opc,
                ogs_hex_from_string(OPc, buffer, sizeof(buffer)), 16) == 0);

    ABTS_TRUE(tc, memcmp(amf,
                ogs_hex_from_string(AMF, buffer, sizeof(buffer)), 2) == 0);

    ABTS_TRUE(tc, memcmp(lower, 
                ogs_hex_from_string(LOWER, buffer, sizeof(buffer)), 4) == 0);
}

static void conv_test3(abts_case *tc, void *data)
{
    uint8_t k[16] = {
        0x46, 0x5B, 0x5C, 0xE8, 0xB1, 0x99, 0xB4, 0x9F,
        0xAA, 0x5F, 0x0A, 0x2E, 0xE2, 0x38, 0xA6, 0xBC };
    uint8_t op[16] = {
        0x5F, 0x1D, 0x28, 0x9C, 0x5D, 0x35, 0x4D, 0x0A,
        0x14, 0x0C, 0x25, 0x48, 0xF5, 0xF3, 0xE3, 0xBA };
    uint8_t opc[16] = {
        0xE8, 0xED, 0x28, 0x9D, 0xEB, 0xA9, 0x52, 0xE4,
        0x28, 0x3B, 0x54, 0xE8, 0x8E, 0x61, 0x83, 0xCA };
    uint8_t amf[2] = { 0x80, 0x00 };
    uint8_t lower[4] = { 0x12, 0xab, 0xcd, 0xef };
    uint8_t buffer[128];

    ABTS_TRUE(tc, strcmp("465b5ce8b199b49faa5f0a2ee238a6bc",
        ogs_hex_to_ascii(k, sizeof(k), buffer, sizeof(buffer))) == 0);
    ABTS_TRUE(tc, strcmp("5f1d289c5d354d0a140c2548f5f3e3ba",
        ogs_hex_to_ascii(op, sizeof(op), buffer, sizeof(buffer))) == 0);
    ABTS_TRUE(tc, strcmp("e8ed289deba952e4283b54e88e6183ca",
        ogs_hex_to_ascii(opc, sizeof(opc), buffer, sizeof(buffer))) == 0);
    ABTS_TRUE(tc, strcmp("8000",
        ogs_hex_to_ascii(amf, sizeof(amf), buffer, sizeof(buffer))) == 0);
    ABTS_TRUE(tc, strcmp("12abcdef",
        ogs_hex_to_ascii(lower, sizeof(lower), buffer, sizeof(buffer))) == 0);
}

static void conv_test4(abts_case *tc, void *data)
{
#define MAX_SIZE 8
    uint8_t tmp[MAX_SIZE] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef };
    uint8_t buf[MAX_SIZE];
    uint64_t num;

    num = 0x0123456789abcdef;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 8, buf), 8) == 0);
    num = 0x0123456789abcd;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 7, buf), 7) == 0);
    num = 0x0123456789ab;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 6, buf), 6) == 0);
    num = 0x0123456789;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 5, buf), 5) == 0);
    num = 0x01234567;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 4, buf), 4) == 0);
    num = 0x012345;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 3, buf), 3) == 0);
    num = 0x0123;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 2, buf), 2) == 0);
    num = 0x01;
    ABTS_TRUE(tc, memcmp(tmp, ogs_uint64_to_buffer(num, 1, buf), 1) == 0);
}

static void conv_test5(abts_case *tc, void *data)
{
    ABTS_TRUE(tc, 0x0123456789abcdef ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45\x67\x89\xab\xcd\xef", 8));
    ABTS_TRUE(tc, 0x0123456789abcd ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45\x67\x89\xab\xcd", 7));
    ABTS_TRUE(tc, 0x0123456789ab ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45\x67\x89\xab", 6));
    ABTS_TRUE(tc, 0x0123456789 ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45\x67\x89", 5));
    ABTS_TRUE(tc, 0x01234567 ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45\x67", 4));
    ABTS_TRUE(tc, 0x012345 ==
            ogs_buffer_to_uint64((void*)"\x01\x23\x45", 3));
    ABTS_TRUE(tc, 0x0123 ==
            ogs_buffer_to_uint64((void*)"\x01\x23", 2));
    ABTS_TRUE(tc, 0x01 ==
            ogs_buffer_to_uint64((void*)"\x01", 1));
}

static void conv_test6(abts_case *tc, void *data)
{
    char out[16];
    int out_len;
#define MSISDN "491725670014"
    ogs_bcd_to_buffer(MSISDN, out, &out_len);
    ABTS_TRUE(tc, memcmp("\x94\x71\x52\x76\x00\x41", out, out_len) == 0);
#define MEI "3516020019874800"
    ogs_bcd_to_buffer(MEI, out, &out_len);
    ABTS_TRUE(tc, 
            memcmp("\x53\x61\x20\x00\x91\x78\x84\x00", out, out_len) == 0);
#define IMSI "001010123456819"
    ogs_bcd_to_buffer(IMSI, out, &out_len);
    ABTS_TRUE(tc, 
            memcmp("\x00\x01\x01\x21\x43\x65\x18\xf9", out, out_len) == 0);
}

static void conv_test7(abts_case *tc, void *data)
{
    char out[32];
    char bounded[17];
    char untouched[17];
    uint8_t buf1[6] = { 0x94, 0x71, 0x52, 0x76, 0x00, 0x41 };
    int buf1_len = 6;
    uint8_t buf2[8] = { 0x53, 0x61, 0x20, 0x00, 0x91, 0x78, 0x84, 0x00 };
    int buf2_len = 8;
    uint8_t buf3[8] = { 0x00, 0x01, 0x01, 0x21, 0x43, 0x65, 0x18, 0xf9 };
    int buf3_len = 8;
    /* 0xa and 0xf outside the odd-length filler are not digits */
    uint8_t buf4[3] = { 0x21, 0x43, 0xa5 };
    uint8_t buf5[3] = { 0x21, 0xf3, 0x65 };
    uint8_t buf6[3] = { 0x21, 0x43, 0x6e };

    ABTS_PTR_NOTNULL(tc, ogs_buffer_to_bcd(buf1, buf1_len, out, sizeof(out)));
    ABTS_TRUE(tc, strcmp("491725670014", out) == 0);
    ABTS_PTR_NOTNULL(tc, ogs_buffer_to_bcd(buf2, buf2_len, out, sizeof(out)));
    ABTS_TRUE(tc, strcmp("3516020019874800", out) == 0);
    ABTS_PTR_NOTNULL(tc, ogs_buffer_to_bcd(buf3, buf3_len, out, sizeof(out)));
    ABTS_TRUE(tc, strcmp("001010123456819", out) == 0);

    /* 15 digits and the NUL fit exactly in 16 bytes */
    memset(bounded, 0xa5, sizeof(bounded));
    ABTS_PTR_NOTNULL(tc, ogs_buffer_to_bcd(buf3, buf3_len, bounded, 16));
    ABTS_TRUE(tc, strcmp("001010123456819", bounded) == 0);
    ABTS_INT_EQUAL(tc, 0xa5, (unsigned char)bounded[16]);

    /* 16 digits need 17 bytes : fail without writing anything */
    memset(bounded, 0xa5, sizeof(bounded));
    memset(untouched, 0xa5, sizeof(untouched));
    ABTS_PTR_EQUAL(tc, NULL, ogs_buffer_to_bcd(buf2, buf2_len, bounded, 16));
    ABTS_TRUE(tc, memcmp(bounded, untouched, sizeof(bounded)) == 0);

    /* No room for the NUL */
    ABTS_PTR_EQUAL(tc, NULL, ogs_buffer_to_bcd(buf1, buf1_len, bounded, 0));
    ABTS_TRUE(tc, memcmp(bounded, untouched, sizeof(bounded)) == 0);

    /* Empty input */
    ABTS_PTR_NOTNULL(tc, ogs_buffer_to_bcd(buf1, 0, out, sizeof(out)));
    ABTS_TRUE(tc, strcmp("", out) == 0);

    /*
     * A nibble over 9 is not a digit : fail instead of writing one of
     * ':' ';' '<' '=' '>' '?' into the identity.
     */
    memset(bounded, 0xa5, sizeof(bounded));
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_buffer_to_bcd(buf4, sizeof(buf4), bounded, sizeof(bounded)));
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_buffer_to_bcd(buf5, sizeof(buf5), bounded, sizeof(bounded)));
    ABTS_PTR_EQUAL(tc, NULL,
            ogs_buffer_to_bcd(buf6, sizeof(buf6), bounded, sizeof(bounded)));
    ABTS_TRUE(tc, memcmp(bounded, untouched, sizeof(bounded)) == 0);

    /* The 0xf filler in the high nibble of the last octet is still fine */
    ABTS_PTR_NOTNULL(tc,
            ogs_buffer_to_bcd(buf5, 2, out, sizeof(out)));
    ABTS_TRUE(tc, strcmp("123", out) == 0);
}

/* Convert a hex string that the test expects to be valid */
static uint64_t hex_to_uint64(abts_case *tc, const char *str)
{
    uint64_t value = 0;

    ABTS_TRUE(tc, ogs_uint64_from_string_hexadecimal(&value, str));
    return value;
}

static void conv_test8(abts_case *tc, void *data)
{
    char *str = NULL;
    uint64_t x;

    str = ogs_uint64_to_0string(0);
    ABTS_STR_EQUAL(tc, "0000000000000000", str);
    ogs_free(str);

    str = ogs_uint64_to_0string(1);
    ABTS_STR_EQUAL(tc, "0000000000000001", str);
    ogs_free(str);

    /* Zero is written as "0" so that it can be read back */
    x = 0;
    str = ogs_uint64_to_string(0);
    ABTS_STR_EQUAL(tc, "0", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 1;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "1", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x12;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "12", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x1234;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "1234", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x12345;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "12345", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x1234567;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "1234567", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x12345678;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "12345678", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789a;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789a", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789ab;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789ab", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789abc;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789abc", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789abcd;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789abcd", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789abcde;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789abcde", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x123456789abcdef;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "123456789abcdef", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);

    x = 0x120456789abcdef0;
    str = ogs_uint64_to_string(x);
    ABTS_STR_EQUAL(tc, "120456789abcdef0", str);
    ABTS_TRUE(tc, x == hex_to_uint64(tc, str));
    ogs_free(str);
}

/*
 * ogs_uint64_from_string() and ogs_uint24_from_string() accept only a
 * whole string of digits of the given base. On failure they must return
 * false and leave the output unchanged.
 */
static void conv_test9(abts_case *tc, void *data)
{
    static const struct {
        const char *in;
        int base;
        bool ok;
        uint64_t value;
    } cases[] = {
        { "0", 10, true, 0 },
        { "17", 10, true, 17 },
        { "00017", 10, true, 17 },
        { "18446744073709551615", 10, true, UINT64_MAX },
        { "fF", 16, true, 0xff },
        { "ffffffffffffffff", 16, true, UINT64_MAX },

        { NULL, 10, false, 0 },
        { "", 10, false, 0 },
        { "+17", 10, false, 0 },
        { "-17", 10, false, 0 },
        { " 17", 10, false, 0 },
        { "17 ", 10, false, 0 },
        { "17\n", 10, false, 0 },
        { "17tail", 10, false, 0 },
        { "1a", 10, false, 0 },
        { "0x11", 16, false, 0 },
        { "fg", 16, false, 0 },
        { "18446744073709551616", 10, false, 0 },   /* 2^64 */
        { "10000000000000000", 16, false, 0 },      /* 2^64 */
    };
    ogs_log_level_e saved_log_level;
    ogs_uint24_t x24;
    uint64_t value;
    size_t i;
    bool ok;

    saved_log_level = ogs_log_get_domain_level(OGS_LOG_DOMAIN);

    for (i = 0; i < OGS_ARRAY_SIZE(cases); i++) {
        char reason[128];

        /* Seed the output so that a change on failure is visible */
        value = 42;
        ogs_log_set_domain_level(OGS_LOG_DOMAIN, OGS_LOG_FATAL);
        ok = ogs_uint64_from_string(&value, cases[i].in, cases[i].base);
        ogs_log_set_domain_level(OGS_LOG_DOMAIN, saved_log_level);

        ogs_snprintf(reason, sizeof(reason),
                "ogs_uint64_from_string() case %u returned %d",
                (unsigned)i, (int)ok);
        ABTS_ASSERT(tc, reason, ok == cases[i].ok);
        ABTS_ASSERT(tc, reason,
                value == (cases[i].ok ? cases[i].value : 42));
    }

    /* A 24-bit value must not be truncated */
    ABTS_TRUE(tc, ogs_uint24_from_string_hexadecimal(&x24, "ffffff"));
    ABTS_INT_EQUAL(tc, 0xffffff, x24.v);

    x24.v = 42;
    ogs_log_set_domain_level(OGS_LOG_DOMAIN, OGS_LOG_FATAL);
    ok = ogs_uint24_from_string_hexadecimal(&x24, "1000001");
    ogs_log_set_domain_level(OGS_LOG_DOMAIN, saved_log_level);
    ABTS_TRUE(tc, !ok);
    ABTS_INT_EQUAL(tc, 42, x24.v);
}

abts_suite *test_conv(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, conv_test1, NULL);
    abts_run_test(suite, conv_test2, NULL);
    abts_run_test(suite, conv_test3, NULL);
    abts_run_test(suite, conv_test4, NULL);
    abts_run_test(suite, conv_test5, NULL);
    abts_run_test(suite, conv_test6, NULL);
    abts_run_test(suite, conv_test7, NULL);
    abts_run_test(suite, conv_test8, NULL);
    abts_run_test(suite, conv_test9, NULL);

    return suite;
}
