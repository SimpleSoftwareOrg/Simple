#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

typedef struct chord_case {
    uint16_t key_code;
    uint8_t modifiers;
} chord_case;

static bench_trace chords_trace;

static void check_all_refused(ctest_t *test, const chord_case *cases, uint32_t count) {
    CHECK(test, input_bench_open());
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, bench_key(cases[index].key_code, cases[index].modifiers, 0, 0), EVTEST_OK);
        CHECK(test, bench_out_refused(2));
        CHECK_EQ_U64(test, bench_state()->active_kind, 0);
    }
}

static void t_devtools_and_address_bar_chords_refused(ctest_t *test) {
    const uint8_t ctrl_shift = GUEST_MOD_CTRL | GUEST_MOD_SHIFT;
    const chord_case cases[] = {
        {GUEST_KEY_F12, 0},
        {GUEST_KEY_I, ctrl_shift},
        {GUEST_KEY_J, ctrl_shift},
        {GUEST_KEY_C, ctrl_shift},
        {GUEST_KEY_L, GUEST_MOD_CTRL},
        {GUEST_KEY_D, GUEST_MOD_ALT},
        {GUEST_KEY_F6, 0},
    };
    check_all_refused(test, cases, (uint32_t)(sizeof cases / sizeof cases[0]));
}

static void t_tab_window_close_source_print_save_chords_refused(ctest_t *test) {
    const uint8_t ctrl_shift = GUEST_MOD_CTRL | GUEST_MOD_SHIFT;
    const chord_case cases[] = {
        {GUEST_KEY_T, GUEST_MOD_CTRL},
        {GUEST_KEY_N, GUEST_MOD_CTRL},
        {GUEST_KEY_N, ctrl_shift},
        {GUEST_KEY_W, GUEST_MOD_CTRL},
        {GUEST_KEY_W, ctrl_shift},
        {GUEST_KEY_Q, GUEST_MOD_CTRL},
        {GUEST_KEY_R, GUEST_MOD_CTRL},
        {GUEST_KEY_F5, 0},
        {GUEST_KEY_F4, GUEST_MOD_ALT},
        {GUEST_KEY_J, GUEST_MOD_CTRL},
        {GUEST_KEY_H, GUEST_MOD_CTRL},
        {GUEST_KEY_U, GUEST_MOD_CTRL},
        {GUEST_KEY_U, ctrl_shift},
        {GUEST_KEY_P, GUEST_MOD_CTRL},
        {GUEST_KEY_S, GUEST_MOD_CTRL},
    };
    check_all_refused(test, cases, (uint32_t)(sizeof cases / sizeof cases[0]));
}

static void t_switching_and_super_chords_refused(ctest_t *test) {
    const uint8_t ctrl_alt = GUEST_MOD_CTRL | GUEST_MOD_ALT;
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_TAB, GUEST_MOD_ALT, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(2));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_DELETE, ctrl_alt, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(2));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_SUPER, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(2));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_A, GUEST_MOD_SUPER, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(2));
    for (uint16_t fkey = GUEST_KEY_F1; fkey <= GUEST_KEY_F12; fkey++) {
        CHECK_EQ_I64(test, bench_key(fkey, ctrl_alt, 0, 0), EVTEST_OK);
        CHECK(test, bench_out_refused(2));
    }
}

typedef struct input_chord_expect {
    uint16_t key_code;
    uint8_t pressed;
    uint8_t reserved;
} input_chord_expect;

static void input_chords_check_step(ctest_t *test, const bench_trace *trace, uint32_t idx,
                                    input_chord_expect want) {
    guest_input_key item;
    memcpy(&item, trace->items[idx].bytes, sizeof item);
    CHECK_EQ_U64(test, item.key_code, want.key_code);
    CHECK_EQ_U64(test, item.pressed, want.pressed);
    CHECK(test, item.delay_us >= 20000u && item.delay_us <= 85000u);
}

static void t_allowed_single_keys_and_shift_tab_work(ctest_t *test) {
    static const uint16_t single_keys[7] = {49u, 50u, 52u, 51u, 55u, 54u, 48u};
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(19), EVTEST_OK);
    CHECK_EQ_I64(test, bench_set_caps(8, 2, 2), EVTEST_OK);
    for (uint32_t idx = 0u; idx < 7u; idx++) {
        input_chord_expect down = {single_keys[idx], 1u, 0u};
        input_chord_expect released = {single_keys[idx], 0u, 0u};
        chords_trace.count = 0u;
        CHECK_EQ_I64(test, bench_key(single_keys[idx], 0, 0, 0), EVTEST_OK);
        CHECK(test, bench_drain_sent(&chords_trace));
        CHECK_EQ_U64(test, chords_trace.count, 3u);
        input_chords_check_step(test, &chords_trace, 0u, down);
        input_chords_check_step(test, &chords_trace, 1u, released);
    }
    chords_trace.count = 0u;
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_TAB, GUEST_MOD_SHIFT, 0, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&chords_trace));
    CHECK_EQ_U64(test, chords_trace.count, 5u);
    input_chords_check_step(test, &chords_trace, 0u, (input_chord_expect){70u, 1u, 0u});
    input_chords_check_step(test, &chords_trace, 1u, (input_chord_expect){50u, 1u, 0u});
    input_chords_check_step(test, &chords_trace, 2u, (input_chord_expect){50u, 0u, 0u});
    input_chords_check_step(test, &chords_trace, 3u, (input_chord_expect){70u, 0u, 0u});
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 8u);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(9));
}

static void t_non_closed_chords_and_bad_modifiers_refused(ctest_t *test) {
    const chord_case cases[] = {
        {GUEST_KEY_A, GUEST_MOD_CTRL}, {GUEST_KEY_C, GUEST_MOD_CTRL}, {GUEST_KEY_V, GUEST_MOD_CTRL},
        {GUEST_KEY_ENTER, GUEST_MOD_SHIFT}, {GUEST_KEY_A, GUEST_MOD_SHIFT},
        {GUEST_KEY_F1, 0}, {GUEST_KEY_F4, 0}, {GUEST_KEY_F11, 0},
    };
    check_all_refused(test, cases, (uint32_t)(sizeof cases / sizeof cases[0]));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_TAB, 0x10u, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(3));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_CTRL, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(3));
    CHECK_EQ_I64(test, bench_key(0, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(3));
}

static void t_alt_home_is_four_steps(ctest_t *test) {
    CHECK(test, input_bench_open());
    chords_trace.count = 0u;
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_HOME, GUEST_MOD_ALT, 0, 0), EVTEST_OK);
    CHECK(test, bench_drain_sent(&chords_trace));
    CHECK_EQ_U64(test, chords_trace.count, 5u);
    input_chords_check_step(test, &chords_trace, 0u, (input_chord_expect){GUEST_KEY_ALT, 1u, 0u});
    input_chords_check_step(test, &chords_trace, 1u, (input_chord_expect){GUEST_KEY_HOME, 1u, 0u});
    input_chords_check_step(test, &chords_trace, 2u, (input_chord_expect){GUEST_KEY_HOME, 0u, 0u});
    input_chords_check_step(test, &chords_trace, 3u, (input_chord_expect){GUEST_KEY_ALT, 0u, 0u});
}

static void t_alt_home_waits_until_the_mouse_button_is_up(ctest_t *test) {
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_frame(1280u, 800u), EVTEST_OK);
    CHECK_EQ_I64(test, bench_click(100u, 100u, 1u, 0u), EVTEST_OK);
    for (uint32_t step = 0u; step < 3u; step++) {
        uint64_t request_id = bench_last_req_id();
        CHECK_EQ_I64(test, bench_key(GUEST_KEY_HOME, GUEST_MOD_ALT, 0, 0), EVTEST_OK);
        CHECK(test, bench_out_refused(GUEST_REFUSE_BUSY));
        CHECK_EQ_I64(test, input_bench_sent(request_id), EVTEST_OK);
    }
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_HOME, GUEST_MOD_ALT, 0, 0), EVTEST_OK);
    CHECK(test, bench_state()->active_kind != INPUT_ACTIVE_IDLE);
}

static void t_nine_of_all_keys_and_modifiers_go_out(ctest_t *test) {
    uint32_t sent = 0u;
    for (uint16_t key = 0u; key <= GUEST_KEY_MAX + 1u; key++) {
        for (uint8_t modifiers = 0u; modifiers < 32u; modifiers++) {
            CHECK(test, input_bench_open());
            CHECK_EQ_I64(test, bench_key(key, modifiers, 0, 0), EVTEST_OK);
            if (bench_state()->active_kind == INPUT_ACTIVE_IDLE) continue;
            sent++;
            CHECK(test, modifiers == 0u || (key == GUEST_KEY_TAB && modifiers == GUEST_MOD_SHIFT) ||
                            (key == GUEST_KEY_HOME && modifiers == GUEST_MOD_ALT));
        }
    }
    CHECK_EQ_U64(test, sent, 9u);
}

CTEST_SUITE("input_chords",
            {"alt_home_is_four_steps", t_alt_home_is_four_steps},
            {"alt_home_waits_until_the_mouse_button_is_up", t_alt_home_waits_until_the_mouse_button_is_up},
            {"nine_of_all_keys_and_modifiers_go_out", t_nine_of_all_keys_and_modifiers_go_out},
            {"devtools_and_address_bar_chords_refused", t_devtools_and_address_bar_chords_refused},
            {"tab_window_close_source_print_save_chords_refused", t_tab_window_close_source_print_save_chords_refused},
            {"switching_and_super_chords_refused", t_switching_and_super_chords_refused},
            {"allowed_single_keys_and_shift_tab_work", t_allowed_single_keys_and_shift_tab_work},
            {"non_closed_chords_and_bad_modifiers_refused", t_non_closed_chords_and_bad_modifiers_refused})
