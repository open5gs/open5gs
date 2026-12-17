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

typedef struct {
    char m1;
    int m2;
} pt_type1;

#define SIZE_OF_TPOOL1  5
#define SIZE_OF_TPOOL2  5

typedef char type_of_tpool1;
typedef pt_type1 type_of_tpool2;

static OGS_POOL(tpool1, type_of_tpool1);
static OGS_POOL(tpool2, type_of_tpool2);

static void test_sub_func1(abts_case *tc, void *data, int start)
{
    int i, j, n;

    type_of_tpool1 *org[SIZE_OF_TPOOL1+1];
    type_of_tpool1 *node[SIZE_OF_TPOOL1+1];

    ogs_pool_init(&tpool1, SIZE_OF_TPOOL1);

    n = ogs_pool_size(&tpool1);
    ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL1, n);
    n = ogs_pool_avail(&tpool1);
    ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL1, n);
    n = ogs_pool_size(&tpool1) - ogs_pool_avail(&tpool1);
    ABTS_INT_EQUAL(tc, 0, n);

    for (i = 0; i < start; i++) {
        ogs_pool_alloc(&tpool1, &node[i]);
        ABTS_PTR_NOTNULL(tc, node[i]);
        n = ogs_pool_avail(&tpool1);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL1 - (i + 1), n);
    }

    for (i = 0; i < start; i++) {
        ogs_pool_free(&tpool1, node[i]);
        n = ogs_pool_avail(&tpool1);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL1 - start + (i + 1), n);
    }

    for (i = 0; i < SIZE_OF_TPOOL1; i++) {
        ogs_pool_alloc(&tpool1, &node[i]);
        org[i] = node[i];
        ABTS_PTR_NOTNULL(tc, node[i]);
        n = ogs_pool_avail(&tpool1);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL1 - (i + 1), n);
    }

    for (i = 0; i < SIZE_OF_TPOOL1; i++) {
        ogs_pool_free(&tpool1, node[i]);
        n = ogs_pool_avail(&tpool1);
        ABTS_INT_EQUAL(tc, i + 1, n);
    }

    n = 0;
    for (i = 0; i < SIZE_OF_TPOOL1; i++) {
        ogs_pool_alloc(&tpool1, &node[i]);
        for (j = 0; j < SIZE_OF_TPOOL1; j++) {
            if (node[i] == org[j])
                n++;
        }
    }

    for (i = 0; i < SIZE_OF_TPOOL1; i++) {
        ogs_pool_free(&tpool1, node[i]);
        n = ogs_pool_avail(&tpool1);
        ABTS_INT_EQUAL(tc, i + 1, n);
    }

    ogs_pool_final(&tpool1);
}

static void test_sub_func2(abts_case *tc, void *data, int start)
{
    int i, j, n;

    type_of_tpool2 *org[SIZE_OF_TPOOL2+1];
    type_of_tpool2 *node[SIZE_OF_TPOOL2+1];

    ogs_pool_init(&tpool2, SIZE_OF_TPOOL2);

    n = ogs_pool_size(&tpool2);
    ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL2, n);
    n = ogs_pool_avail(&tpool2);
    ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL2, n);
    n = ogs_pool_size(&tpool2) - ogs_pool_avail(&tpool2);
    ABTS_INT_EQUAL(tc, 0, n);

    for (i = 0; i < start; i++) {
        ogs_pool_alloc(&tpool2, &node[i]);
        ABTS_PTR_NOTNULL(tc, node[i]);
        n = ogs_pool_avail(&tpool2);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL2 - (i + 1), n);
    }

    for (i = 0; i < start; i++) {
        ogs_pool_free(&tpool2, node[i]);
        n = ogs_pool_avail(&tpool2);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL2 - start + (i + 1), n);
    }

    for (i = 0; i < SIZE_OF_TPOOL2; i++) {
        ogs_pool_alloc(&tpool2, &node[i]);
        org[i] = node[i];
        ABTS_PTR_NOTNULL(tc, node[i]);
        n = ogs_pool_avail(&tpool2);
        ABTS_INT_EQUAL(tc, SIZE_OF_TPOOL2 - (i + 1), n);
    }

    for (i = 0; i < SIZE_OF_TPOOL2; i++) {
        ogs_pool_free(&tpool2, node[i]);
        n = ogs_pool_avail(&tpool2);
        ABTS_INT_EQUAL(tc, i + 1, n);
    }

    n = 0;
    for (i = 0; i < SIZE_OF_TPOOL2; i++) {
        ogs_pool_alloc(&tpool2, &node[i]);
        for (j = 0; j < SIZE_OF_TPOOL2; j++) {
            if (node[i] == org[j])
                n++;
        }
    }

    for (i = 0; i < SIZE_OF_TPOOL2; i++) {
        ogs_pool_free(&tpool2, node[i]);
        n = ogs_pool_avail(&tpool2);
        ABTS_INT_EQUAL(tc, i + 1, n);
    }

    ogs_pool_final(&tpool2);
}

static void test1_func(abts_case *tc, void *data)
{
    int i;

    for (i = 0; i < SIZE_OF_TPOOL1; i++)
        test_sub_func1(tc, data, i);
}

static void test2_func(abts_case *tc, void *data)
{
    int i;

    for (i = 0; i < SIZE_OF_TPOOL2; i++)
        test_sub_func2(tc, data, i);
}

typedef char testnode_t;

static OGS_POOL(testpool, testnode_t);

static void test3_func(abts_case *tc, void *data)
{
    ogs_pool_init(&testpool, 5);
    testnode_t *node[7] = {NULL, };
    int index;

    ogs_pool_alloc(&testpool, &node[0]);
    ABTS_PTR_NOTNULL(tc, &node[0]);
    ogs_pool_alloc(&testpool, &node[1]);
    ABTS_PTR_NOTNULL(tc, &node[1]);
    ogs_pool_alloc(&testpool, &node[2]);
    ABTS_PTR_NOTNULL(tc, &node[2]);
    ogs_pool_alloc(&testpool, &node[3]);
    ABTS_PTR_NOTNULL(tc, &node[3]);
    ogs_pool_alloc(&testpool, &node[4]);
    ABTS_PTR_NOTNULL(tc, &node[4]);

    index = ogs_pool_index(&testpool, node[3]);
    ABTS_PTR_NOTNULL(tc, ogs_pool_find(&testpool, index));
    ogs_pool_free(&testpool, node[3]);
    ABTS_PTR_EQUAL(tc, 0, ogs_pool_find(&testpool, index));
    index = ogs_pool_index(&testpool, node[2]);
    ABTS_PTR_NOTNULL(tc, ogs_pool_find(&testpool, index));
    ogs_pool_free(&testpool, node[2]);
    ABTS_PTR_EQUAL(tc, 0, ogs_pool_find(&testpool, index));

    ogs_pool_alloc(&testpool, &node[5]);
    ABTS_PTR_NOTNULL(tc, &node[5]);
    index = ogs_pool_index(&testpool, node[5]);
    ABTS_PTR_NOTNULL(tc, ogs_pool_find(&testpool, index));
    ogs_pool_alloc(&testpool, &node[6]);
    ABTS_PTR_NOTNULL(tc, &node[6]);
    index = ogs_pool_index(&testpool, node[6]);
    ABTS_PTR_NOTNULL(tc, ogs_pool_find(&testpool, index));

    ABTS_INT_EQUAL(tc, 1, ogs_pool_index(&testpool, node[0]));
    ABTS_INT_EQUAL(tc, 2, ogs_pool_index(&testpool, node[1]));
    ABTS_INT_EQUAL(tc, 3, ogs_pool_index(&testpool, node[2]));
    ABTS_INT_EQUAL(tc, 4, ogs_pool_index(&testpool, node[3]));
    ABTS_INT_EQUAL(tc, 5, ogs_pool_index(&testpool, node[4]));

    /*
     * node[3] (index 4) and node[2] (index 3) were freed in that order, then
     * two allocations were made. ogs_pool_free() now returns the slot that was
     * released last, i.e. node[2] (index 3) is handed out first and node[3]
     * (index 4) second.
     *
     * The previous expectations were 4 then 3, which asserted FIFO order. A
     * pool only needs to reuse memory, not to preserve release order, and FIFO
     * made the free list sweep the whole pre-allocated array - see the comment
     * on ogs_pool_free() for why that mattered.
     */
    ABTS_INT_EQUAL(tc, 3, ogs_pool_index(&testpool, node[5]));
    ABTS_INT_EQUAL(tc, 4, ogs_pool_index(&testpool, node[6]));

    ogs_pool_free(&testpool, node[0]);
    ogs_pool_free(&testpool, node[1]);
    ogs_pool_free(&testpool, node[2]);
    ogs_pool_free(&testpool, node[3]);
    ogs_pool_free(&testpool, node[4]);

    ogs_pool_final(&testpool);
}

#define RANDOM_ID_POOL_SIZE 13

/* Fixed inputs to check that 0 is skipped and duplicates are redrawn */
static const uint32_t test4_random_input[] = {
    0, 0x003fffff, 0x003ffffe, UINT32_MAX, 1
};
static int test4_random_next;

static uint32_t test4_random32(void)
{
    ogs_assert(test4_random_next < OGS_ARRAY_SIZE(test4_random_input));
    return test4_random_input[test4_random_next++];
}

static void test4_func(abts_case *tc, void *data)
{
    OGS_POOL(pool, uint32_t);
    const uint32_t expected[] = { 1, 0x003fffff, 0x400, 2 };
    int i;

    test4_random_next = 0;
    ogs_pool_init(&pool, OGS_ARRAY_SIZE(expected));

#define ogs_random32() test4_random32()
    ogs_pool_random_id_generate(&pool, 0x003fffff);
#undef ogs_random32

    /* 0x003fffff gives 1 again, so it is redrawn */
    ABTS_INT_EQUAL(tc,
            OGS_ARRAY_SIZE(test4_random_input), test4_random_next);
    for (i = 0; i < OGS_ARRAY_SIZE(expected); i++)
        ABTS_INT_EQUAL(tc, expected[i], pool.array[i]);

    ogs_pool_final(&pool);
}

static void test5_func(abts_case *tc, void *data)
{
    OGS_POOL(pool, ogs_pool_id_t);
    const uint32_t max_id[] = {
        1, RANDOM_ID_POOL_SIZE, 0x003fffff, OGS_MAX_POOL_ID };
    ogs_pool_id_t value[RANDOM_ID_POOL_SIZE], *node = NULL;
    int i, j, k, size;

    for (k = 0; k < OGS_ARRAY_SIZE(max_id); k++) {
        /* Includes size == max_id */
        size = ogs_min(max_id[k], RANDOM_ID_POOL_SIZE);
        ogs_pool_init(&pool, size);
        ogs_pool_random_id_generate(&pool, max_id[k]);

        for (i = 0; i < size; i++) {
            ogs_pool_alloc(&pool, &node);
            ABTS_PTR_NOTNULL(tc, node);
            ABTS_TRUE(tc, *node > 0 && (uint32_t)*node <= max_id[k]);
            for (j = 0; j < i; j++)
                ABTS_TRUE(tc, *node != value[j]);
            value[i] = *node;
            ogs_pool_free(&pool, node);
        }

        /* alloc/free must not change the generated IDs */
        for (i = 0; i < size; i++) {
            ogs_pool_alloc(&pool, &node);
            ABTS_INT_EQUAL(tc, value[i], *node);
            ogs_pool_free(&pool, node);
        }

        ABTS_INT_EQUAL(tc, size, ogs_pool_avail(&pool));
        ogs_pool_final(&pool);
    }
}

static void test6_func(abts_case *tc, void *data)
{
    OGS_POOL(pool, ogs_pool_id_t);
    int i, j;

    ogs_pool_init(&pool, RANDOM_ID_POOL_SIZE);
    ogs_pool_sequence_id_shuffle(&pool);

    /* Unique IDs within 1..size, so every ID in 1..size appears once */
    for (i = 0; i < RANDOM_ID_POOL_SIZE; i++) {
        ABTS_TRUE(tc, pool.array[i] >= 1 &&
                pool.array[i] <= RANDOM_ID_POOL_SIZE);
        for (j = 0; j < i; j++)
            ABTS_TRUE(tc, pool.array[i] != pool.array[j]);
    }

    ogs_pool_final(&pool);
}

abts_suite *test_pool(abts_suite *suite)
{
    suite = ADD_SUITE(suite)

    abts_run_test(suite, test1_func, NULL);
    abts_run_test(suite, test2_func, NULL);
    abts_run_test(suite, test3_func, NULL);
    abts_run_test(suite, test4_func, NULL);
    abts_run_test(suite, test5_func, NULL);
    abts_run_test(suite, test6_func, NULL);

    return suite;
}
