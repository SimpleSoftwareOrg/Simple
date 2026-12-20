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

static void check_unicode_prefix(ctest_t *test, uint32_t start) {
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 0u).key_code, GUEST_KEY_CTRL);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 0u).pressed, 1);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 1u).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 1u).pressed, 1);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 2u).key_code, GUEST_KEY_U);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 2u).pressed, 1);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 3u).key_code, GUEST_KEY_U);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 3u).pressed, 0);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 4u).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 4u).pressed, 0);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 5u).key_code, GUEST_KEY_CTRL);
    CHECK_EQ_U64(test, key_at(&typing_trace, start + 5u).pressed, 0);
}

static void t_ascii_typing_uses_us_layout_shift_and_varied_delays(ctest_t *test) {
    const unsigned char text[] = {'A', 'b', '!'};
    uint32_t first_delay;
    bool varied = false;
    memset(&typing_trace, 0, sizeof typing_trace);
    CHECK(test, bench_open());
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
    first_delay = key_at(&typing_trace, 0).delay_us;
    for (uint32_t index = 0; index < 10u; index++) {
        uint32_t delay = key_at(&typing_trace, index).delay_us;
        CHECK(test, delay >= 20000 && delay <= 85000);
        if (delay != first_delay) varied = true;
    }
    CHECK(test, varied);
}

static void t_cyrillic_string_uses_unicode_codepoint_entry(ctest_t *test) {
    const unsigned char text[] = {0xD0, 0x9F, 0xD1, 0x80};
    memset(&typing_trace, 0, sizeof typing_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_seed(202), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type(text, 4), EVTEST_OK);
    CHECK(test, bench_drain_sent(&typing_trace));
    CHECK_EQ_U64(test, typing_trace.count, 29);
    CHECK_EQ_U64(test, typing_trace.items[28].kind, 4128);
    check_unicode_prefix(test, 0);
    check_key_pair(test, 6, GUEST_KEY_4);
    check_key_pair(test, 8, GUEST_KEY_1);
    check_key_pair(test, 10, GUEST_KEY_F);
    check_key_pair(test, 12, GUEST_KEY_ENTER);
    check_unicode_prefix(test, 14);
    check_key_pair(test, 20, GUEST_KEY_4);
    check_key_pair(test, 22, GUEST_KEY_4);
    check_key_pair(test, 24, GUEST_KEY_0);
    check_key_pair(test, 26, GUEST_KEY_ENTER);
}

static void t_mixed_ascii_and_cyrillic_string(ctest_t *test) {
    const unsigned char text[] = {'h', 'i', ' ', 0xD0, 0x90, '!'};
    memset(&typing_trace, 0, sizeof typing_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_seed(303), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type(text, 6), EVTEST_OK);
    CHECK(test, bench_drain_sent(&typing_trace));
    CHECK_EQ_U64(test, typing_trace.count, 25);
    CHECK_EQ_U64(test, typing_trace.items[24].kind, 4128);
    check_key_pair(test, 0, GUEST_KEY_H);
    check_key_pair(test, 2, GUEST_KEY_I);
    check_key_pair(test, 4, GUEST_KEY_SPACE);
    check_unicode_prefix(test, 6);
    check_key_pair(test, 12, GUEST_KEY_4);
    check_key_pair(test, 14, GUEST_KEY_1);
    check_key_pair(test, 16, GUEST_KEY_0);
    check_key_pair(test, 18, GUEST_KEY_ENTER);
    CHECK_EQ_U64(test, key_at(&typing_trace, 20).key_code, GUEST_KEY_SHIFT);
    CHECK_EQ_U64(test, key_at(&typing_trace, 21).key_code, GUEST_KEY_1);
}

static void t_invalid_utf8_and_empty_text_refused(ctest_t *test) {
    const unsigned char bad_lead[] = {0xFF};
    const unsigned char overlong[] = {0xC0, 0xAF};
    const unsigned char surrogate[] = {0xED, 0xA0, 0x80};
    const unsigned char ctrl[] = {0x07};
    CHECK(test, bench_open());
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
            {"ascii_typing_uses_us_layout_shift_and_varied_delays",
             t_ascii_typing_uses_us_layout_shift_and_varied_delays},
            {"cyrillic_string_uses_unicode_codepoint_entry", t_cyrillic_string_uses_unicode_codepoint_entry},
            {"mixed_ascii_and_cyrillic_string", t_mixed_ascii_and_cyrillic_string},
            {"invalid_utf8_and_empty_text_refused", t_invalid_utf8_and_empty_text_refused})
