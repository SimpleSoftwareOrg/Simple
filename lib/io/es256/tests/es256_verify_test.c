#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/es256/es256.h"
#include "lib/io/es256/tests/examples.h"

static _Alignas(16) uint8_t work[ES256_WORK_BYTES];

static es256_rc_t check(const es256_example_t *example) {
    es256_work_t room = {work, sizeof work, 0};
    es256_key_t key;
    es256_rc_t code = es256_key_set(&key, example->x, example->y);
    return code != ES256_OK ? code
                            : es256_verify(&key, (es256_bytes_t){example->message, sizeof example->message},
                                           (es256_bytes_t){example->signature, example->signature_size}, &room);
}

static void flip(uint8_t *bytes, size_t bit) {
    bytes[bit / 8] ^= (uint8_t)(1u << (bit % 8));
}

static void t_the_examples_of_the_standard_pass(ctest_t *t) {
    for (size_t at = 0; at < ES256_EXAMPLES; at++) {
        CHECK_EQ_I64(t, check(&es256_examples[at]), ES256_OK);
    }
}

static void t_one_changed_bit_fails(ctest_t *t) {
    const es256_example_t *good = &es256_examples[0];
    es256_example_t changed;
    for (size_t bit = 0; bit < sizeof good->message * 8; bit++) {
        changed = *good;
        flip(changed.message, bit);
        CHECK_EQ_I64(t, check(&changed), ES256_E_BAD);
    }
    for (size_t bit = 0; bit < good->signature_size * 8; bit++) {
        es256_rc_t code;
        changed = *good;
        flip(changed.signature, bit);
        code = check(&changed);
        CHECK(t, code == ES256_E_BAD || code == ES256_E_FORM);
    }
    for (size_t bit = 0; bit < ES256_COORDINATE_BYTES * 8; bit++) {
        changed = *good;
        flip(changed.x, bit);
        CHECK_EQ_I64(t, check(&changed), ES256_E_KEY);
        changed = *good;
        flip(changed.y, bit);
        CHECK_EQ_I64(t, check(&changed), ES256_E_KEY);
    }
}

static void t_the_key_or_signature_of_another_example_is_bad(ctest_t *t) {
    es256_example_t mixed = es256_examples[0];
    memcpy(mixed.x, es256_examples[1].x, sizeof mixed.x);
    memcpy(mixed.y, es256_examples[1].y, sizeof mixed.y);
    CHECK_EQ_I64(t, check(&mixed), ES256_E_BAD);
    mixed = es256_examples[0];
    memcpy(mixed.signature, es256_examples[2].signature, sizeof mixed.signature);
    mixed.signature_size = es256_examples[2].signature_size;
    CHECK_EQ_I64(t, check(&mixed), ES256_E_BAD);
}

static void t_a_number_at_or_above_the_group_order_is_bad(ctest_t *t) {
    static const uint8_t order[ES256_COORDINATE_BYTES] = {
        0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xbc, 0xe6, 0xfa, 0xad, 0xa7, 0x17, 0x9e, 0x84, 0xf3, 0xb9, 0xca, 0xc2, 0xfc, 0x63, 0x25, 0x51};
    es256_example_t changed = es256_examples[0];
    memcpy(changed.signature + 5, order, sizeof order);
    CHECK_EQ_I64(t, check(&changed), ES256_E_BAD);
    memset(changed.signature + 5, 0xff, sizeof order);
    CHECK_EQ_I64(t, check(&changed), ES256_E_BAD);
    changed = es256_examples[0];
    memcpy(changed.signature + 40, order, sizeof order);
    CHECK_EQ_I64(t, check(&changed), ES256_E_BAD);
}

static void t_a_missing_argument_is_refused(ctest_t *t) {
    const es256_example_t *good = &es256_examples[0];
    const es256_bytes_t message = {good->message, sizeof good->message};
    const es256_bytes_t signature = {good->signature, good->signature_size};
    es256_work_t room = {work, sizeof work, 9};
    es256_work_t no_room = {NULL, 1, 0};
    es256_key_t key;
    CHECK_EQ_I64(t, es256_key_set(&key, good->x, good->y), ES256_OK);
    CHECK_EQ_I64(t, es256_verify(NULL, message, signature, &room), ES256_E_ARG);
    CHECK_EQ_U64(t, room.used, 0);
    CHECK_EQ_I64(t, es256_verify(&key, (es256_bytes_t){NULL, 1}, signature, &room), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_verify(&key, message, (es256_bytes_t){NULL, 72}, &room), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_verify(&key, message, signature, &no_room), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_verify(&key, message, signature, NULL), ES256_E_ARG);
    CHECK_EQ_I64(t, es256_verify(&key, (es256_bytes_t){NULL, 0}, signature, &room), ES256_E_BAD);
}

CTEST_SUITE("es256_verify", {"the_examples_of_the_standard_pass", t_the_examples_of_the_standard_pass},
            {"one_changed_bit_fails", t_one_changed_bit_fails},
            {"the_key_or_signature_of_another_example_is_bad", t_the_key_or_signature_of_another_example_is_bad},
            {"a_number_at_or_above_the_group_order_is_bad", t_a_number_at_or_above_the_group_order_is_bad},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused})
