#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify/tests/verify_bench.h"

static void vb_rb_setup(ctest_t *test, uint16_t max_tries, uint16_t spacing) {
    static work_step pb_steps[3];
    static work_step rb_steps[2];
    vb_make_step(&pb_steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&pb_steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&pb_steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    vb_make_step(&rb_steps[0], WORK_STEP_CLICK, 0);
    vb_make_step(&rb_steps[1], WORK_STEP_WAIT, 0);
    CHECK(test, vb_open());
    CHECK_EQ_I64(test, vb_load_playbook(pb_steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_load_readback(rb_steps, 2, max_tries, spacing), EVTEST_OK);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
}

static void vb_rb_walk_one_try(ctest_t *test, uint8_t frame_seed) {
    CHECK_EQ_I64(test, vb_tick(1), EVTEST_OK);
    CHECK(test, vb_has_kind(VB_FOREIGN_SCREEN_WANTED));
    CHECK_EQ_I64(test, vb_frame(frame_seed, 0), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(frame_seed, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_VERIFY_ASKED));
}

static void t_readback_found_after_submit_reports_live_with_address(ctest_t *test) {
    const char *addr = "https://site.test.example/events/42";
    vb_ask ask = {1, 1, 81, 7};
    vb_rb_setup(test, 0, 0);
    CHECK_EQ_U64(test, verify_readback_max_tries(vb_state()), 3);
    CHECK_EQ_U64(test, verify_readback_spacing_ticks(vb_state()), 60);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, !vb_any_submit_emitted());
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 1);
    CHECK_EQ_I64(test, vb_address(1, 0, addr), EVTEST_OK);
    vb_rb_walk_one_try(test, 81);
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 3);
    CHECK_EQ_I64(test, vb_answer(ask, 4), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(1, 0, 0, 1));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 5);
    CHECK_EQ_U64(test, verify_readback_result(vb_state()), 1);
    CHECK_EQ_MEM(test, verify_readback_url(vb_state()), verify_readback_url_len(vb_state()), addr, strlen(addr));
}

static void t_readback_not_found_after_default_tries_asks_person(ctest_t *test) {
    vb_ask ask1 = {1, 1, 82, 7};
    vb_ask ask2 = {1, 1, 83, 7};
    vb_ask ask3 = {1, 1, 84, 7};
    vb_rb_setup(test, 0, 0);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    vb_rb_walk_one_try(test, 82);
    CHECK_EQ_I64(test, vb_answer(ask1, 5), EVTEST_OK);
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 4);
    CHECK_EQ_U64(test, verify_readback_tries(vb_state()), 1);
    CHECK_EQ_I64(test, vb_tick(59), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_READBACK_STARTED));
    CHECK_EQ_I64(test, vb_tick(1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_READBACK_STARTED));
    CHECK_EQ_U64(test, verify_readback_tries(vb_state()), 2);
    vb_rb_walk_one_try(test, 83);
    CHECK_EQ_I64(test, vb_answer(ask2, 5), EVTEST_OK);
    CHECK_EQ_I64(test, vb_tick(60), EVTEST_OK);
    CHECK_EQ_U64(test, verify_readback_tries(vb_state()), 3);
    vb_rb_walk_one_try(test, 84);
    CHECK_EQ_I64(test, vb_answer(ask3, 5), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(2, 2, 0, 3));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 6);
}

static void t_readback_after_unknown_and_restart_in_flight(ctest_t *test) {
    vb_ask ask = {1, 1, 85, 7};
    vb_rb_setup(test, 3, 60);
    CHECK_EQ_I64(test, vb_run_ended(1, 3, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, !vb_any_submit_emitted());
    CHECK_EQ_U64(test, verify_readback_tries(vb_state()), 1);
    CHECK_EQ_I64(test, vb_restart(), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, vb_has_kind(VB_FOREIGN_CLOCK_WAKE));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 7);
    CHECK_EQ_I64(test, vb_unlock(), EVTEST_OK);
    CHECK_EQ_U64(test, vb_state()->wake_s, 1);
    CHECK_EQ_I64(test, vb_tick(1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, !vb_any_submit_emitted());
    CHECK_EQ_U64(test, verify_readback_tries(vb_state()), 2);
    vb_rb_walk_one_try(test, 85);
    CHECK_EQ_I64(test, vb_answer(ask, 4), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(1, 0, 0, 2));
}

static void t_readback_refuses_submit_step_and_never_emits_submit(ctest_t *test) {
    work_step bad_step;
    work_readback_loaded bad_hdr = {0};
    unsigned char bad_buf[WORK_READBACK_LOADED_BYTES + WORK_STEP_BYTES];
    uint32_t seed = 0x13579BDFu;
    vb_rb_setup(test, 4, 10);
    vb_make_step(&bad_step, WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    CHECK_EQ_I64(test, vb_load_readback(&bad_step, 1, 3, 60), EVTEST_INVALID);
    bad_hdr.step_count = 1;
    memcpy(bad_buf, &bad_hdr, sizeof bad_hdr);
    memcpy(bad_buf + sizeof bad_hdr, &bad_step, sizeof bad_step);
    CHECK_EQ_I64(test, vb_step_raw(WORK_READBACK_LOADED, bad_buf, sizeof bad_buf), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_REJECTED));
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    CHECK(test, !vb_any_submit_emitted());
    for (uint32_t step = 0; step < 80; step++) {
        uint32_t choice;
        vb_ask ask = {1, 1, 0, 7};
        seed = seed * 1664525u + 1013904223u;
        choice = (seed >> 16) % 4u;
        ask.frame_seed = (uint8_t)(seed & 0xFFu);
        if (choice == 0u) CHECK_EQ_I64(test, vb_tick(5), EVTEST_OK);
        if (choice == 1u) CHECK_EQ_I64(test, vb_frame(ask.frame_seed, step % 2u), EVTEST_OK);
        if (choice == 2u) CHECK_EQ_I64(test, vb_answer(ask, 5), EVTEST_OK);
        if (choice == 3u) CHECK_EQ_I64(test, vb_restart(), EVTEST_OK);
        CHECK(test, !vb_any_submit_emitted());
    }
}

static void t_readback_ambiguous_and_bad_reply_ask_person(ctest_t *test) {
    vb_ask ask1 = {1, 1, 86, 7};
    vb_ask ask2 = {1, 1, 87, 7};
    vb_rb_setup(test, 3, 60);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    vb_rb_walk_one_try(test, 86);
    CHECK_EQ_I64(test, vb_answer(ask1, 6), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(2, 2, 0, 1));
    vb_rb_setup(test, 3, 60);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    vb_rb_walk_one_try(test, 87);
    CHECK_EQ_I64(test, vb_answer(ask2, 1), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(2, 2, 6, 1));
}

static void t_readback_refused_ends_unknown_asking_person(ctest_t *test) {
    vb_ask ask = {1, 1, 88, 7};
    vb_rb_setup(test, 3, 60);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    vb_rb_walk_one_try(test, 88);
    CHECK_EQ_I64(test, vb_answer(ask, WORK_VERIFY_REFUSED), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_VERIFIER_REFUSED, 1));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 6);
    CHECK_EQ_U64(test, verify_readback_result(vb_state()), WORK_RB_RES_UNKNOWN);
    CHECK(test, !vb_any_submit_emitted());
}

static void t_readback_frame_ignores_corrupt_step_count(ctest_t *test) {
    static verify_state preset;
    memset(&preset, 0, sizeof preset);
    preset.readback_phase = VERIFY_RB_WAIT_FRAME;
    preset.readback_step_count = 200;
    preset.readback_step_index = 15;
    CHECK(test, vb_open());
    CHECK(test, vb_preset(&preset));
    CHECK_EQ_I64(test, vb_frame(42, 15), EVTEST_OK);
    CHECK_EQ_U64(test, verify_readback_step(vb_state()), 15);
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 2);
}

static void t_verify_readback_move_and_key_zero_safe(ctest_t *test) {
    static work_step pb_steps[3];
    static work_step rb_steps[2];
    guest_input_key_wanted key_ev;
    vb_make_step(&pb_steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&pb_steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&pb_steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    vb_make_step(&rb_steps[0], WORK_STEP_MOVE, 0);
    vb_make_step(&rb_steps[1], WORK_STEP_KEY, 0);
    CHECK(test, vb_open());
    CHECK_EQ_I64(test, vb_load_playbook(pb_steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_load_readback(rb_steps, 2, 2, 10), EVTEST_OK);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(VB_FOREIGN_MOVE));
    CHECK(test, !vb_has_kind(VB_FOREIGN_CLICK));
    CHECK_EQ_I64(test, vb_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(91, 0), EVTEST_OK);
    CHECK(test, vb_has_kind(VB_FOREIGN_KEY));
    memcpy(&key_ev, vb_out_payload(0), sizeof key_ev);
    CHECK_EQ_U64(test, key_ev.key_code, 0);
    CHECK_EQ_U64(test, key_ev.flags, 0);
}

CTEST_SUITE("verify_readback",
            {"readback_found_after_submit_reports_live_with_address",
             t_readback_found_after_submit_reports_live_with_address},
            {"readback_not_found_after_default_tries_asks_person",
             t_readback_not_found_after_default_tries_asks_person},
            {"readback_after_unknown_and_restart_in_flight",
             t_readback_after_unknown_and_restart_in_flight},
            {"readback_refuses_submit_step_and_never_emits_submit",
             t_readback_refuses_submit_step_and_never_emits_submit},
            {"readback_ambiguous_and_bad_reply_ask_person",
             t_readback_ambiguous_and_bad_reply_ask_person},
            {"readback_refused_ends_unknown_asking_person",
             t_readback_refused_ends_unknown_asking_person},
            {"readback_frame_ignores_corrupt_step_count", t_readback_frame_ignores_corrupt_step_count},
            {"verify_readback_move_and_key_zero_safe", t_verify_readback_move_and_key_zero_safe})
