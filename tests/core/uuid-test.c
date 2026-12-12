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

static void uuid_test1(abts_case *tc, void *data)
{
    ogs_uuid_t uuid;
    ogs_uuid_t uuid2;
    char buf[OGS_UUID_FORMATTED_LENGTH + 1];

    ogs_uuid_get(&uuid);
    ogs_uuid_format(buf, &uuid);

    ogs_uuid_parse(&uuid2, buf);
    ABTS_ASSERT(tc, "parse produced a different UUID",
             memcmp(&uuid, &uuid2, sizeof(uuid)) == 0);
}

static void uuid_test2(abts_case *tc, void *data)
{
    ogs_uuid_t uuid;
    ogs_uuid_t uuid2;

    /* generate two of them quickly */
    ogs_uuid_get(&uuid);
    ogs_uuid_get(&uuid2);

    ABTS_ASSERT(tc, "generated the same UUID twice",
             memcmp(&uuid, &uuid2, sizeof(uuid)) != 0);
}

#define NUM_OF_TEST_UUID 8

static void uuid_test3(abts_case *tc, void *data)
{
    ogs_uuid_t uuid[NUM_OF_TEST_UUID];
    int i, j;

    for (i = 0; i < NUM_OF_TEST_UUID; i++)
        ogs_uuid_get(&uuid[i]);

    for (i = 0; i < NUM_OF_TEST_UUID; i++) {
        /* RFC 9562 4.2 : the version field is 4 */
        ABTS_INT_EQUAL(tc, 4, uuid[i].data[6] >> 4);

        /* RFC 9562 4.1 : the variant field is 10x */
        ABTS_INT_EQUAL(tc, 0x80, uuid[i].data[8] & 0xc0);
    }

    /*
     * Octets 8 to 15 used to carry a clock sequence and a node value that
     * were drawn once per process, so every UUID repeated them. No bit
     * outside the version and variant fields may be shared that way.
     */
    for (i = 0; i < NUM_OF_TEST_UUID; i++) {
        for (j = i + 1; j < NUM_OF_TEST_UUID; j++)
            ABTS_ASSERT(tc, "octets 8 to 15 repeat across UUIDs",
                    memcmp(uuid[i].data + 8, uuid[j].data + 8, 8) != 0);
    }
}

/*
 * ogs_uuid_get() leaves nothing but the version and variant fields of the
 * UUID set by hand, so all 16 octets have to come back filled no matter
 * how the random source chops up the request. The checks below drive
 * ogs_random_fill(), which carries that guarantee for ogs_random().
 */
#define FILL_GUARD 0xa5
#define FILL_WRITTEN 0x5a

static size_t short_read_chunk;
static int short_read_calls;

/* Hands back at most short_read_chunk octets per call, like a random
 * source that satisfies part of a request and returns early. */
static ssize_t short_read(void *buf, size_t buflen)
{
    size_t len = buflen < short_read_chunk ? buflen : short_read_chunk;

    short_read_calls++;
    memset(buf, FILL_WRITTEN, len);

    return (ssize_t)len;
}

static void uuid_test4(abts_case *tc, void *data)
{
    ogs_uuid_t uuid;
    unsigned char guard[16];
    unsigned char buf[sizeof(uuid.data) + 1];
    unsigned char big[4096 + 1];
    size_t chunk;
    unsigned int i;

    memset(guard, FILL_GUARD, sizeof(guard));

    /* A UUID-sized request against every short-read length there is. */
    for (chunk = 1; chunk <= sizeof(uuid.data); chunk++) {
        memset(buf, FILL_GUARD, sizeof(buf));
        short_read_chunk = chunk;
        short_read_calls = 0;

        ogs_random_fill(buf, sizeof(uuid.data), short_read);

        for (i = 0; i < sizeof(uuid.data); i++)
            ABTS_INT_EQUAL(tc, FILL_WRITTEN, buf[i]);

        /* and no octet past the end of the request */
        ABTS_INT_EQUAL(tc, FILL_GUARD, buf[sizeof(uuid.data)]);

        ABTS_ASSERT(tc, "short reads were not repeated",
                short_read_calls == (int)
                    ((sizeof(uuid.data) + chunk - 1) / chunk));
    }

    /*
     * And the system source itself over a length where getrandom() is
     * allowed to return less than was asked for.
     */
    memset(big, FILL_GUARD, sizeof(big));
    ogs_random(big, sizeof(big) - 1);

    ABTS_ASSERT(tc, "the tail of the buffer was left unfilled",
            memcmp(big + sizeof(big) - 1 - sizeof(guard),
                guard, sizeof(guard)) != 0);
    ABTS_INT_EQUAL(tc, FILL_GUARD, big[sizeof(big) - 1]);
}

abts_suite *test_uuid(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, uuid_test1, NULL);
    abts_run_test(suite, uuid_test2, NULL);
    abts_run_test(suite, uuid_test3, NULL);
    abts_run_test(suite, uuid_test4, NULL);

    return suite;
}
