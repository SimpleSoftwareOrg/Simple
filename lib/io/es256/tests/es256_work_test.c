#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/es256/es256.h"
#include "lib/io/es256/tests/examples.h"
#include "mbedtls/bignum.h"
#include "mbedtls/platform.h"

enum { FENCE_BYTES = 64, FENCE = 0xa5 };

static _Alignas(16) uint8_t work[ES256_WORK_BYTES + FENCE_BYTES];
static _Alignas(16) uint8_t foreign_memory[256];
static size_t foreign_calls;

static es256_rc_t check(const es256_example_t *example, size_t skew, size_t size, size_t *used) {
    es256_work_t room = {work + skew, size, 0};
    es256_key_t key;
    es256_rc_t code = es256_key_set(&key, example->x, example->y);
    memset(work, FENCE, sizeof work);
    if (code == ES256_OK) {
        code = es256_verify(&key, (es256_bytes_t){example->message, sizeof example->message},
                            (es256_bytes_t){example->signature, example->signature_size}, &room);
    }
    *used = room.used;
    return code;
}

static bool fence_whole(size_t from) {
    for (size_t at = from; at < sizeof work; at++) {
        if (work[at] != FENCE) {
            return false;
        }
    }
    return true;
}

static void t_the_exact_need_is_enough_and_one_byte_less_is_not(ctest_t *t) {
    size_t most = 0;
    for (size_t at = 0; at < ES256_EXAMPLES; at++) {
        size_t need = 0;
        size_t used = 0;
        CHECK_EQ_I64(t, check(&es256_examples[at], 0, ES256_WORK_BYTES, &need), ES256_OK);
        CHECK(t, need > 0);
        CHECK_EQ_I64(t, check(&es256_examples[at], 0, need, &used), ES256_OK);
        CHECK_EQ_U64(t, used, need);
        CHECK(t, fence_whole(need));
        CHECK_EQ_I64(t, check(&es256_examples[at], 0, need - 1, &used), ES256_E_MEMORY);
        CHECK(t, used < need && fence_whole(need - 1));
        most = need > most ? need : most;
    }
    CHECK_EQ_U64(t, most, 4240);
    fprintf(stderr, "most work memory of the examples: %zu bytes\n", most);
}

static void t_a_work_memory_that_is_not_aligned_loses_only_the_skew(ctest_t *t) {
    size_t need = 0;
    CHECK_EQ_I64(t, check(&es256_examples[0], 0, ES256_WORK_BYTES, &need), ES256_OK);
    for (size_t skew = 1; skew < 16; skew++) {
        size_t used = 0;
        CHECK_EQ_I64(t, check(&es256_examples[0], skew, need + 16 - skew, &used), ES256_OK);
        CHECK_EQ_U64(t, used, need + 16 - skew);
        CHECK(t, fence_whole(need + 16));
    }
}

static void t_every_small_work_memory_is_too_little(ctest_t *t) {
    size_t used = 0;
    CHECK_EQ_I64(t, check(&es256_examples[0], 0, 0, &used), ES256_E_MEMORY);
    for (size_t size = 0; size < 600; size++) {
        CHECK_EQ_I64(t, check(&es256_examples[0], size % 16, size, &used), ES256_E_MEMORY);
        CHECK(t, fence_whole(size % 16 + size));
    }
}

static void *foreign_calloc(size_t count, size_t size) {
    foreign_calls++;
    return count * size > sizeof foreign_memory ? NULL : memset(foreign_memory, 0, sizeof foreign_memory);
}

static void foreign_free(void *payload) {
    (void)payload;
}

static int grow_a_number(void) {
    mbedtls_mpi number;
    int answer;
    mbedtls_mpi_init(&number);
    answer = mbedtls_mpi_grow(&number, 4);
    mbedtls_mpi_free(&number);
    return answer;
}

static void t_no_other_allocator_is_called_and_none_works_afterwards(ctest_t *t) {
    size_t used = 0;
    CHECK_EQ_I64(t, mbedtls_platform_set_calloc_free(foreign_calloc, foreign_free), 0);
    CHECK_EQ_I64(t, grow_a_number(), 0);
    CHECK_EQ_U64(t, foreign_calls, 1);
    CHECK_EQ_I64(t, check(&es256_examples[0], 0, ES256_WORK_BYTES, &used), ES256_OK);
    CHECK_EQ_U64(t, foreign_calls, 1);
    CHECK_EQ_I64(t, grow_a_number(), MBEDTLS_ERR_MPI_ALLOC_FAILED);
}

CTEST_SUITE("es256_work",
            {"the_exact_need_is_enough_and_one_byte_less_is_not", t_the_exact_need_is_enough_and_one_byte_less_is_not},
            {"a_work_memory_that_is_not_aligned_loses_only_the_skew",
             t_a_work_memory_that_is_not_aligned_loses_only_the_skew},
            {"every_small_work_memory_is_too_little", t_every_small_work_memory_is_too_little},
            {"no_other_allocator_is_called_and_none_works_afterwards",
             t_no_other_allocator_is_called_and_none_works_afterwards})
