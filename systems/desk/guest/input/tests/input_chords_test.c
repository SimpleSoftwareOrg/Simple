#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

typedef struct chord_case {
    uint16_t key_code;
    uint8_t modifiers;
} chord_case;

static void check_all_refused(ctest_t *test, const chord_case *cases, uint32_t count) {
    CHECK(test, bench_open());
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
    CHECK(test, bench_open());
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

static void t_allowed_single_keys_and_shift_tab_work(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_seed(19), EVTEST_OK);
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_ENTER, 0, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_TAB, GUEST_MOD_SHIFT, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
    CHECK(test, bench_drain_sent(NULL));
    CHECK_EQ_I64(test, bench_key(GUEST_KEY_CTRL, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(3));
    CHECK_EQ_I64(test, bench_key(0, 0, 0, 0), EVTEST_OK);
    CHECK(test, bench_out_refused(3));
}

CTEST_SUITE("input_chords",
            {"devtools_and_address_bar_chords_refused", t_devtools_and_address_bar_chords_refused},
            {"tab_window_close_source_print_save_chords_refused", t_tab_window_close_source_print_save_chords_refused},
            {"switching_and_super_chords_refused", t_switching_and_super_chords_refused},
            {"allowed_single_keys_and_shift_tab_work", t_allowed_single_keys_and_shift_tab_work})
