#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/es256/es256.h"
#include "lib/io/es256/tests/examples.h"

enum { ROOM = 80 };

static es256_rc_t check(const uint8_t *signature, size_t size) {
    static _Alignas(16) uint8_t work[ES256_WORK_BYTES];
    const es256_example_t *good = &es256_examples[0];
    es256_work_t room = {work, sizeof work, 0};
    es256_key_t key;
    es256_rc_t code = es256_key_set(&key, good->x, good->y);
    return code != ES256_OK ? code
                            : es256_verify(&key, (es256_bytes_t){good->message, sizeof good->message},
                                           (es256_bytes_t){signature, size}, &room);
}

static void t_the_smallest_right_form_is_only_a_bad_signature(ctest_t *t) {
    static const uint8_t one_one[] = {0x30, 6, 2, 1, 1, 2, 1, 1};
    static const uint8_t high_one[] = {0x30, 7, 2, 2, 0, 0x80, 2, 1, 1};
    CHECK_EQ_I64(t, check(one_one, sizeof one_one), ES256_E_BAD);
    CHECK_EQ_I64(t, check(high_one, sizeof high_one), ES256_E_BAD);
}

static void t_a_signature_with_a_byte_behind_it_is_refused(ctest_t *t) {
    static const uint8_t inside[] = {0x30, 7, 2, 1, 1, 2, 1, 1, 0};
    for (size_t at = 0; at < ES256_EXAMPLES; at++) {
        const es256_example_t *good = &es256_examples[at];
        uint8_t longer[ROOM] = {0};
        memcpy(longer, good->signature, good->signature_size);
        CHECK_EQ_I64(t, check(longer, good->signature_size + 1), ES256_E_FORM);
        longer[1]++;
        CHECK_EQ_I64(t, check(longer, good->signature_size + 1), ES256_E_FORM);
    }
    CHECK_EQ_I64(t, check(inside, sizeof inside), ES256_E_FORM);
}

static void t_every_shorter_length_is_refused(ctest_t *t) {
    for (size_t size = 0; size < es256_examples[0].signature_size; size++) {
        uint8_t shorter[ROOM];
        memcpy(shorter, es256_examples[0].signature, ES256_SIGNATURE_MAX_BYTES);
        CHECK_EQ_I64(t, check(shorter, size), ES256_E_FORM);
        shorter[1] = size < 2 ? 0 : (uint8_t)(size - 2);
        CHECK_EQ_I64(t, check(shorter, size), ES256_E_FORM);
    }
}

static void t_a_needless_zero_a_negative_number_and_zero_are_refused(ctest_t *t) {
    static const uint8_t needless_first[] = {0x30, 7, 2, 2, 0, 1, 2, 1, 1};
    static const uint8_t needless_second[] = {0x30, 7, 2, 1, 1, 2, 2, 0, 0x7f};
    static const uint8_t negative_first[] = {0x30, 6, 2, 1, 0x80, 2, 1, 1};
    static const uint8_t negative_second[] = {0x30, 6, 2, 1, 1, 2, 1, 0xff};
    static const uint8_t zero_first[] = {0x30, 6, 2, 1, 0, 2, 1, 1};
    static const uint8_t zero_second[] = {0x30, 6, 2, 1, 1, 2, 1, 0};
    static const uint8_t empty_number[] = {0x30, 5, 2, 0, 2, 1, 1};
    CHECK_EQ_I64(t, check(needless_first, sizeof needless_first), ES256_E_FORM);
    CHECK_EQ_I64(t, check(needless_second, sizeof needless_second), ES256_E_FORM);
    CHECK_EQ_I64(t, check(negative_first, sizeof negative_first), ES256_E_FORM);
    CHECK_EQ_I64(t, check(negative_second, sizeof negative_second), ES256_E_FORM);
    CHECK_EQ_I64(t, check(zero_first, sizeof zero_first), ES256_E_FORM);
    CHECK_EQ_I64(t, check(zero_second, sizeof zero_second), ES256_E_FORM);
    CHECK_EQ_I64(t, check(empty_number, sizeof empty_number), ES256_E_FORM);
}

static void t_other_tags_and_long_lengths_are_refused(ctest_t *t) {
    static const uint8_t set[] = {0x31, 6, 2, 1, 1, 2, 1, 1};
    static const uint8_t octets[] = {0x30, 6, 4, 1, 1, 2, 1, 1};
    static const uint8_t long_length[] = {0x30, 0x81, 6, 2, 1, 1, 2, 1, 1};
    static const uint8_t past_the_end[] = {0x30, 6, 2, 1, 1, 2, 2, 1};
    CHECK_EQ_I64(t, check(set, sizeof set), ES256_E_FORM);
    CHECK_EQ_I64(t, check(octets, sizeof octets), ES256_E_FORM);
    CHECK_EQ_I64(t, check(long_length, sizeof long_length), ES256_E_FORM);
    CHECK_EQ_I64(t, check(past_the_end, sizeof past_the_end), ES256_E_FORM);
}

static void t_a_number_of_more_than_32_bytes_is_refused(ctest_t *t) {
    uint8_t wide[ROOM] = {0x30, 38, 2, 33, 1};
    wide[37] = 2;
    wide[38] = 1;
    wide[39] = 1;
    CHECK_EQ_I64(t, check(wide, 40), ES256_E_FORM);
    wide[4] = 0;
    wide[5] = 0x80;
    CHECK_EQ_I64(t, check(wide, 40), ES256_E_BAD);
    wide[1] = 39;
    wide[3] = 34;
    wide[38] = 2;
    wide[39] = 1;
    wide[40] = 1;
    CHECK_EQ_I64(t, check(wide, 41), ES256_E_FORM);
}

CTEST_SUITE("es256_form",
            {"the_smallest_right_form_is_only_a_bad_signature", t_the_smallest_right_form_is_only_a_bad_signature},
            {"a_signature_with_a_byte_behind_it_is_refused", t_a_signature_with_a_byte_behind_it_is_refused},
            {"every_shorter_length_is_refused", t_every_shorter_length_is_refused},
            {"a_needless_zero_a_negative_number_and_zero_are_refused",
             t_a_needless_zero_a_negative_number_and_zero_are_refused},
            {"other_tags_and_long_lengths_are_refused", t_other_tags_and_long_lengths_are_refused},
            {"a_number_of_more_than_32_bytes_is_refused", t_a_number_of_more_than_32_bytes_is_refused})
