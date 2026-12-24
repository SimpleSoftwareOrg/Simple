#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/es256/es256.h"
#include "lib/io/es256/tests/examples.h"

static const uint8_t prime[ES256_COORDINATE_BYTES] = {
    0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
static const uint8_t root_of_b[ES256_COORDINATE_BYTES] = {
    0x66, 0x48, 0x5c, 0x78, 0x0e, 0x2f, 0x83, 0xd7, 0x24, 0x33, 0xbd, 0x5d, 0x84, 0xa0, 0x6b, 0xb6,
    0x54, 0x1c, 0x2a, 0xf3, 0x1d, 0xae, 0x87, 0x17, 0x28, 0xbf, 0x85, 0x6a, 0x17, 0x4f, 0x93, 0xf4};
static const uint8_t zero[ES256_COORDINATE_BYTES];

static void expect_refused(ctest_t *t, const uint8_t *x, const uint8_t *y) {
    es256_key_t key;
    es256_key_t before;
    memset(&before, 0xee, sizeof before);
    key = before;
    CHECK_EQ_I64(t, es256_key_set(&key, x, y), ES256_E_KEY);
    CHECK_EQ_MEM(t, &key, sizeof key, &before, sizeof before);
}

static void t_a_good_point_is_copied(ctest_t *t) {
    const es256_example_t *good = &es256_examples[3];
    es256_key_t key;
    CHECK_EQ_I64(t, es256_key_set(&key, good->x, good->y), ES256_OK);
    CHECK_EQ_MEM(t, key.x, sizeof key.x, good->x, sizeof good->x);
    CHECK_EQ_MEM(t, key.y, sizeof key.y, good->y, sizeof good->y);
}

static void t_a_point_beside_the_curve_is_refused(ctest_t *t) {
    expect_refused(t, es256_examples[0].x, es256_examples[1].y);
    expect_refused(t, es256_examples[0].y, es256_examples[0].x);
}

static void t_the_zero_point_is_refused(ctest_t *t) {
    expect_refused(t, zero, zero);
}

static void t_a_coordinate_as_large_as_the_prime_is_refused(ctest_t *t) {
    es256_key_t key;
    CHECK_EQ_I64(t, es256_key_set(&key, zero, root_of_b), ES256_OK);
    expect_refused(t, prime, root_of_b);
}

static void t_a_missing_argument_is_refused(ctest_t *t) {
    es256_key_t key;
    CHECK_EQ_I64(t, es256_key_set(NULL, es256_examples[0].x, es256_examples[0].y), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_key_set(&key, NULL, es256_examples[0].y), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_key_set(&key, es256_examples[0].x, NULL), ES256_E_ARG);
}

static void t_verify_refuses_a_key_that_was_filled_by_hand(ctest_t *t) {
    static _Alignas(16) uint8_t work[ES256_WORK_BYTES];
    const es256_example_t *good = &es256_examples[0];
    es256_work_t room = {work, sizeof work, 0};
    es256_key_t key;
    memset(&key, 0, sizeof key);
    CHECK_EQ_I64(t, es256_verify(&key, (es256_bytes_t){good->message, sizeof good->message},
                                 (es256_bytes_t){good->signature, good->signature_size}, &room),
                 ES256_E_KEY);
}

CTEST_SUITE("es256_key", {"a_good_point_is_copied", t_a_good_point_is_copied},
            {"a_point_beside_the_curve_is_refused", t_a_point_beside_the_curve_is_refused},
            {"the_zero_point_is_refused", t_the_zero_point_is_refused},
            {"a_coordinate_as_large_as_the_prime_is_refused", t_a_coordinate_as_large_as_the_prime_is_refused},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused},
            {"verify_refuses_a_key_that_was_filled_by_hand", t_verify_refuses_a_key_that_was_filled_by_hand})
