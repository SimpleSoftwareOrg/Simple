#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static unsigned char run_mods_buf[WORK_PLAYBOOK_MODS_SET_BYTES + WORK_STEPS_MAX];

static evtest_rc run_mods_send(uint8_t hash_seed, uint16_t count, const uint8_t *mods) {
    work_playbook_mods_set hdr = {.step_count = count};
    uint32_t packed;
    run_bench_fill(hdr.playbook_hash, WORK_HASH_BYTES, hash_seed);
    packed = run_pack_playbook_mods(&hdr, mods, run_mods_buf, sizeof run_mods_buf);
    if (packed == 0u) return EVTEST_INVALID;
    return run_bench_step_raw(WORK_PLAYBOOK_MODS_SET, run_mods_buf, packed);
}

static bool run_mods_setup_two_steps(uint16_t first_key) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_KEY, 0u, 10u);
    steps[0].key_code = first_key;
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10u);
    return run_bench_open() && run_bench_load(steps, 2u, 1u, 100u) == EVTEST_OK;
}

static void t_run_mods_shift_tab_emits_modifier(ctest_t *test) {
    static const uint8_t mods[2] = {GUEST_MOD_SHIFT, 0u};
    work_guest_key_wanted key_ev;
    CHECK(test, run_mods_setup_two_steps(GUEST_KEY_TAB));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, mods), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0u);
    CHECK_EQ_I64(test, run_step_modifiers(run_bench_state(), 0u), 1u);
    CHECK_EQ_I64(test, run_step_modifiers(run_bench_state(), 1u), 0u);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_KEY));
    for (uint32_t idx = 0u; idx < run_bench_outputs(); idx++) {
        if (run_bench_out_kind(idx) != RUN_BENCH_FOREIGN_KEY) continue;
        memcpy(&key_ev, run_bench_out_payload(idx), sizeof key_ev);
        CHECK_EQ_U64(test, key_ev.key_code, 50u);
        CHECK_EQ_U64(test, key_ev.modifiers, 1u);
    }
}

static void t_run_mods_rejects_bad_chords_and_mismatch(ctest_t *test) {
    static const uint8_t bad_ctrl[2] = {GUEST_MOD_CTRL, 0u};
    static const uint8_t bad_alt[2] = {GUEST_MOD_ALT, 0u};
    static const uint8_t bad_bit[2] = {0x10u, 0u};
    static const uint8_t bad_click[2] = {0u, GUEST_MOD_SHIFT};
    static const uint8_t valid[2] = {GUEST_MOD_SHIFT, 0u};
    CHECK(test, run_mods_setup_two_steps(GUEST_KEY_TAB));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, bad_ctrl), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, bad_alt), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, bad_bit), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, bad_click), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_I64(test, run_mods_send(99u, 2u, valid), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_I64(test, run_mods_send(17u, 1u, valid), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_U64(test, run_step_modifiers(run_bench_state(), 0u), 0u);
    CHECK_EQ_I64(test, run_bench_want(0u, 17u), EVTEST_OK);
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, valid), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(1));
}

static void t_run_mods_shift_enter_refused_and_old_log_zero(ctest_t *test) {
    static const uint8_t shift_mod[2] = {GUEST_MOD_SHIFT, 0u};
    static run_step steps[2];
    CHECK(test, run_mods_setup_two_steps(GUEST_KEY_ENTER));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, shift_mod), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(4));
    CHECK_EQ_U64(test, run_step_modifiers(run_bench_state(), 0u), 0u);
    CHECK(test, run_mods_setup_two_steps(GUEST_KEY_TAB));
    CHECK_EQ_I64(test, run_mods_send(17u, 2u, shift_mod), EVTEST_OK);
    CHECK_EQ_U64(test, run_step_modifiers(run_bench_state(), 0u), 1u);
    run_bench_make_step(&steps[0], WORK_STEP_KEY, 0u, 10u);
    steps[0].key_code = GUEST_KEY_TAB;
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10u);
    CHECK_EQ_I64(test, run_bench_load(steps, 2u, 1u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_step_modifiers(run_bench_state(), 0u), 0u);
    CHECK_EQ_U64(test, run_step_modifiers(NULL, 0u), 0u);
    CHECK_EQ_U64(test, run_step_modifiers(run_bench_state(), 64u), 0u);
}

CTEST_SUITE("run_mods",
            {"run_mods_shift_tab_emits_modifier", t_run_mods_shift_tab_emits_modifier},
            {"run_mods_rejects_bad_chords_and_mismatch", t_run_mods_rejects_bad_chords_and_mismatch},
            {"run_mods_shift_enter_refused_and_old_log_zero", t_run_mods_shift_enter_refused_and_old_log_zero})
