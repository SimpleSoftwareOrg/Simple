#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

static bench_trace typing_trace;

static guest_input_key key_at(const bench_trace *trace, uint32_t index) {
    guest_input_key item;
    memcpy(&item, trace->items[index].bytes, sizeof item);
    return item;
}

static void check_key_pair(ctest_t *test, uint32_t start, uint16_t key_code) {
    guest_input_key down = key_at(&typing_trace, start);
    guest_input_key released = key_at(&typing_trace, start + 1u);
    CHECK_EQ_U64(test, down.key_code, key_code);
    CHECK_EQ_U64(test, down.pressed, 1);
    CHECK_EQ_U64(test, released.key_code, key_code);
    CHECK_EQ_U64(test, released.pressed, 0);
}

static void t_ascii_typing_uses_us_layout_shift_and_one_pace(ctest_t *test) {
    const unsigned char text[] = {'A', 'b', '!'};
    memset(&typing_trace, 0, sizeof typing_trace);
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(101), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type(text, 3), EVTEST_OK);
    CHECK(test, bench_drain_sent(&typing_trace));
    CHECK_EQ_U64(test, typing_trace.count, 11);
    CHECK_EQ_U64(test, typing_trace.items[10].kind, 4128);
    CHECK_EQ_U64(test, key_at(&typing_trace, 0).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 1).key_code, GUEST_KEY_A);
    CHECK_EQ_U64(test, key_at(&typing_trace, 2).key_code, GUEST_KEY_A);
    CHECK_EQ_U64(test, key_at(&typing_trace, 3).key_code, GUEST_KEY_SHIFT);
    check_key_pair(test, 4, GUEST_KEY_B);
    CHECK_EQ_U64(test, key_at(&typing_trace, 6).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 7).key_code, GUEST_KEY_1);
    for (uint32_t index = 0; index < 10u; index++) CHECK_EQ_U64(test, key_at(&typing_trace, index).delay_us, 20000);
}

static void t_cyrillic_uses_the_right_alt_layer(ctest_t *test) {
    const unsigned char text[] = {0xD0, 0x9F, 0xD1, 0x80};
    memset(&typing_trace, 0, sizeof typing_trace);
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_type(text, 4), EVTEST_OK);
    CHECK(test, bench_drain_sent(&typing_trace));
    CHECK_EQ_U64(test, typing_trace.count, 11);
    CHECK_EQ_U64(test, typing_trace.items[10].kind, 4128);
    CHECK_EQ_U64(test, key_at(&typing_trace, 0).key_code, GUEST_KEY_ALT_RIGHT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 1).key_code, GUEST_KEY_SHIFT);
    check_key_pair(test, 2, GUEST_KEY_P);
    CHECK_EQ_U64(test, key_at(&typing_trace, 4).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 5).key_code, GUEST_KEY_ALT_RIGHT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 6).key_code, GUEST_KEY_ALT_RIGHT);
    check_key_pair(test, 7, GUEST_KEY_R);
    CHECK_EQ_U64(test, key_at(&typing_trace, 9).key_code, GUEST_KEY_ALT_RIGHT);
}

static void t_a_character_that_needs_a_number_is_refused_before_the_first_key(ctest_t *test) {
    const unsigned char text[] = {'h', 0xC3, 0xA9};
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_type(text, 3), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
}

static void t_a_line_break_and_a_tab_are_refused_before_the_first_key(ctest_t *test) {
    const unsigned char line[] = {'a', '\n'};
    const unsigned char tab[] = {'a', '\t'};
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_type(line, 2), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
    CHECK_EQ_I64(test, bench_type(tab, 2), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
}

static void t_invalid_utf8_and_empty_text_refused(ctest_t *test) {
    const unsigned char bad_lead[] = {0xFF};
    const unsigned char overlong[] = {0xC0, 0xAF};
    const unsigned char surrogate[] = {0xED, 0xA0, 0x80};
    const unsigned char ctrl[] = {0x07};
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_type(bad_lead, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
    CHECK_EQ_I64(test, bench_type(bad_lead, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
    CHECK_EQ_I64(test, bench_type(overlong, 2), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
    CHECK_EQ_I64(test, bench_type(surrogate, 3), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
    CHECK_EQ_I64(test, bench_type(ctrl, 1), EVTEST_OK);
    CHECK(test, bench_out_refused(5));
}

CTEST_SUITE("input_typing",
            {"a_line_break_and_a_tab_are_refused_before_the_first_key",
             t_a_line_break_and_a_tab_are_refused_before_the_first_key},
            {"ascii_typing_uses_us_layout_shift_and_one_pace", t_ascii_typing_uses_us_layout_shift_and_one_pace},
            {"cyrillic_uses_the_right_alt_layer", t_cyrillic_uses_the_right_alt_layer},
            {"a_character_that_needs_a_number_is_refused_before_the_first_key",
             t_a_character_that_needs_a_number_is_refused_before_the_first_key},
            {"invalid_utf8_and_empty_text_refused", t_invalid_utf8_and_empty_text_refused})
