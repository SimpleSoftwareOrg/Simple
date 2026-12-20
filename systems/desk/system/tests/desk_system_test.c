#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    TEST_SITE_ONE = 1,
    TEST_SITE_TWO = 2,
    TEST_HASH_SITE_A = 17,
    TEST_HASH_SITE_B = 29,
    TEST_HASH_CONTENT = 41,
    TEST_STEP_COUNT = 6,
    TEST_GATE_STEP = 5,
    TEST_RB_STEP_COUNT = 1,
    TEST_PERSON_ID = 7
};

static desk_sys_kit sys_kit;
static _Alignas(8) unsigned char sys_pack_buf[8192];
static work_step sys_steps[TEST_STEP_COUNT];
static evidence_item sys_ev_items[32];

static void sys_init_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 10u;
    step->pos_x = 920u;
    step->pos_y = 660u;
    if (text_ref != NULL) {
        size_t length = strlen(text_ref);
        if (length >= WORK_NAME_BYTES) length = WORK_NAME_BYTES - 1u;
        memcpy(step->text_ref, text_ref, length);
    }
}

static bool sys_load_playbook(uint8_t hash_seed) {
    work_playbook_loaded header = {0};
    uint32_t bytes;
    sys_init_step(&sys_steps[0], WORK_STEP_TYPE, "title", 0u);
    sys_init_step(&sys_steps[1], WORK_STEP_TYPE, "event_date", 0u);
    sys_init_step(&sys_steps[2], WORK_STEP_TYPE, "body_text", 0u);
    sys_init_step(&sys_steps[3], WORK_STEP_UPLOAD, "image_1", 0u);
    sys_init_step(&sys_steps[4], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    sys_init_step(&sys_steps[5], WORK_STEP_CLICK, NULL, WORK_STEP_FLAG_SUBMIT);
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, hash_seed);
    header.wait_budget_ticks = 100u;
    header.step_cap = 16u;
    header.step_count = TEST_STEP_COUNT;
    header.gate_step = TEST_GATE_STEP;
    bytes = run_pack_playbook(&header, sys_steps, sys_pack_buf, sizeof sys_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&sys_kit, WORK_PLAYBOOK_LOADED, sys_pack_buf, bytes);
}

static bool sys_load_readback(uint8_t hash_seed) {
    work_step step;
    work_readback_loaded header = {0};
    uint32_t bytes;
    sys_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, hash_seed);
    header.max_tries = 3u;
    header.spacing_ticks = 10u;
    header.step_count = TEST_RB_STEP_COUNT;
    header.address_step = 0u;
    bytes = verify_pack_readback(&header, &step, sys_pack_buf, sizeof sys_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&sys_kit, WORK_READBACK_LOADED, sys_pack_buf, bytes);
}

static bool sys_setup_ready(uint32_t action_cap) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_sys_kit_open(&sys_kit)) return false;
    if (!desk_sys_kit_unlock_site(&sys_kit, TEST_SITE_ONE, TEST_HASH_SITE_A)) return false;
    if (!desk_sys_kit_configure_guest(&sys_kit, action_cap, 5u, 2u)) return false;
    if (!desk_sys_kit_step(&sys_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    if (!sys_load_playbook(TEST_HASH_SITE_A)) return false;
    return sys_load_readback(TEST_HASH_SITE_A);
}

static bool sys_want_run(uint16_t site_id, uint8_t hash_seed, uint8_t flags) {
    work_run_wanted wanted = {0};
    desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, hash_seed);
    desk_sys_kit_fill(wanted.content_hash, WORK_HASH_BYTES, TEST_HASH_CONTENT);
    wanted.site_id = site_id;
    wanted.flags = flags;
    return desk_sys_kit_step(&sys_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
}

static bool sys_send_tick(uint32_t count) {
    work_tick tick = {.count = count};
    return desk_sys_kit_step(&sys_kit, WORK_TICK, &tick, sizeof tick);
}

static bool sys_finish_act_step(uint8_t frame_seed, uint8_t answer_code) {
    if (!desk_sys_kit_drain_input(&sys_kit)) return false;
    if (!sys_send_tick(1u)) return false;
    if (!desk_sys_kit_answer_screen(&sys_kit, frame_seed)) return false;
    return desk_sys_kit_answer_verify(&sys_kit, answer_code);
}

static bool sys_run_first_four(void) {
    if (!sys_finish_act_step(10u, WORK_VERIFY_YES)) return false;
    if (!sys_finish_act_step(20u, WORK_VERIFY_YES)) return false;
    if (!sys_finish_act_step(30u, WORK_VERIFY_YES)) return false;
    return sys_finish_act_step(40u, WORK_VERIFY_YES);
}

static bool sys_send_preview_fields(uint32_t run_id, uint8_t frame_seed, uint8_t flip_index) {
    work_preview_fields header = {0};
    work_field_ref refs[4];
    static const char *const names[4] = {"title", "event_date", "body_text", "image_1"};
    static const uint8_t codes[4] = {WORK_FIELD_TITLE, WORK_FIELD_EVENT_DATE,
                                     WORK_FIELD_BODY_TEXT, WORK_FIELD_IMAGE_COUNT};
    uint32_t bytes;
    memset(refs, 0, sizeof refs);
    desk_sys_kit_fill(header.frame_hash, WORK_HASH_BYTES, frame_seed);
    header.run_id = run_id;
    header.step_index = 4u;
    header.field_count = 4u;
    for (uint32_t index = 0; index < 4u; index++) {
        refs[index].field_code = codes[index];
        if (!sha256_of(names[index], strlen(names[index]), refs[index].field_hash)) return false;
        if (index == flip_index) refs[index].field_hash[0] ^= 0x5Au;
    }
    bytes = verify_pack_preview(&header, refs, sys_pack_buf, sizeof sys_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&sys_kit, WORK_PREVIEW_FIELDS, sys_pack_buf, bytes);
}

static bool sys_answer_all_preview(uint8_t fail_index) {
    for (uint8_t index = 0; index < 4u; index++) {
        uint8_t code = index == fail_index ? WORK_VERIFY_NO : WORK_VERIFY_YES;
        if (sys_kit.has_pending_preview == 0u) return index > fail_index;
        if (!desk_sys_kit_answer_preview(&sys_kit, code)) return false;
    }
    return true;
}

static bool sys_send_readback_url(uint32_t run_id, const char *url) {
    work_readback_address header = {0};
    size_t len = strlen(url);
    if (len > WORK_READBACK_URL_MAX) return false;
    header.run_id = run_id;
    header.step_index = 0u;
    header.url_bytes = (uint16_t)len;
    memcpy(sys_pack_buf, &header, sizeof header);
    memcpy(sys_pack_buf + sizeof header, url, len);
    return desk_sys_kit_step(&sys_kit, WORK_READBACK_ADDRESS, sys_pack_buf,
                             (uint32_t)sizeof header + (uint32_t)len);
}

static bool sys_drive_to_preview(uint8_t flags, uint8_t fail_index) {
    if (!sys_setup_ready(32u)) return false;
    if (!sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, flags)) return false;
    if (!sys_run_first_four()) return false;
    if (!desk_sys_kit_answer_screen(&sys_kit, 50u)) return false;
    if (!sys_send_preview_fields(1u, 50u, 99u)) return false;
    return sys_answer_all_preview(fail_index);
}

static void sys_check_frames_in_order(ctest_t *test, uint32_t expected_count) {
    const evidence_state *ev_state = desk_sys_kit_evidence(&sys_kit);
    uint32_t count = evidence_list_run(ev_state, 1u, sys_ev_items, 32u);
    uint32_t frames = 0u;
    uint8_t expected_seed = 10u;
    CHECK_EQ_U64(test, count >= expected_count, 1);
    for (uint32_t index = 0; index < count; index++) {
        uint8_t expected_hash[WORK_HASH_BYTES];
        if (sys_ev_items[index].kind != EVIDENCE_ITEM_FRAME) continue;
        desk_sys_kit_fill(expected_hash, WORK_HASH_BYTES, expected_seed);
        CHECK_EQ_MEM(test, sys_ev_items[index].hash, WORK_HASH_BYTES, expected_hash, WORK_HASH_BYTES);
        expected_seed += 10u;
        frames += 1u;
    }
    CHECK_EQ_U64(test, frames, expected_count);
}

static void t_desk_system_wires_strict_and_fails_closed(ctest_t *test) {
    desk_sys_kit_describe(&sys_kit);
    CHECK_EQ_STR(test, desk_system.name, "desk");
    CHECK_EQ_U64(test, desk_system.subsystem_count, 2);
    CHECK_EQ_U64(test, desk_system.subsystems[0].instance_count, 4);
    CHECK_EQ_U64(test, desk_system.subsystems[1].instance_count, 4);
    CHECK_EQ_I64(test, desk_sys_kit_build(&sys_kit, EVWIRE_BENCH), EVPLAN_OK);
    desk_sys_kit_describe(&sys_kit);
    CHECK_EQ_I64(test, desk_sys_kit_build(&sys_kit, EVWIRE_STRICT), EVPLAN_OK);
    CHECK(test, guest_gate_is_locked(desk_sys_kit_gate(&sys_kit)));
    CHECK(test, screen_is_console_locked(desk_sys_kit_screen(&sys_kit)));
    CHECK(test, run_console_is_locked(desk_sys_kit_run(&sys_kit)));
}

static void t_desk_happy_path_submits_once_and_reads_back_live(ctest_t *test) {
    static const char expected_url[] = "https://form.test.example/posts/42";
    CHECK(test, sys_drive_to_preview(0u, 99u));
    CHECK_EQ_U64(test, sys_kit.counts.gate_opened_count, 1);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 1);
    CHECK(test, sys_finish_act_step(60u, WORK_VERIFY_YES));
    CHECK_EQ_U64(test, sys_kit.counts.run_ended_count, 0);
    CHECK(test, run_waiting_readback(desk_sys_kit_run(&sys_kit)));
    CHECK_EQ_U64(test, sys_kit.counts.rb_started_count, 1);
    CHECK(test, sys_send_readback_url(1u, expected_url));
    CHECK(test, desk_sys_kit_answer_screen(&sys_kit, 70u));
    CHECK(test, desk_sys_kit_answer_readback(&sys_kit, WORK_VERIFY_PRESENT));
    CHECK_EQ_U64(test, sys_kit.counts.rb_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.rb_ends[0].result, 1);
    CHECK_EQ_U64(test, sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 1);
    CHECK_EQ_U64(test, sys_kit.counts.rejected_count, 0);
    CHECK_EQ_U64(test, sys_kit.last_rb_url_len, sizeof expected_url - 1u);
    CHECK_EQ_MEM(test, sys_kit.last_rb_url, sys_kit.last_rb_url_len, expected_url, sizeof expected_url - 1u);
    CHECK_EQ_U64(test, sys_kit.counts.submit_while_locked, 0);
    CHECK_EQ_U64(test, sys_kit.counts.submit_while_gate_closed, 0);
    sys_check_frames_in_order(test, 7u);
}

static bool sys_run_readback_absent_tries(void) {
    if (!sys_send_readback_url(1u, "https://form.test.example/posts/43")) return false;
    if (!desk_sys_kit_answer_screen(&sys_kit, 70u)) return false;
    if (!desk_sys_kit_answer_readback(&sys_kit, WORK_VERIFY_ABSENT)) return false;
    if (!sys_send_tick(10u)) return false;
    if (!desk_sys_kit_answer_screen(&sys_kit, 80u)) return false;
    if (!desk_sys_kit_answer_readback(&sys_kit, WORK_VERIFY_ABSENT)) return false;
    if (!sys_send_tick(10u)) return false;
    if (!desk_sys_kit_answer_screen(&sys_kit, 90u)) return false;
    return desk_sys_kit_answer_readback(&sys_kit, WORK_VERIFY_ABSENT);
}

static void t_desk_readback_absent_ends_run_unknown_without_second_submit(ctest_t *test) {
    CHECK(test, sys_drive_to_preview(0u, 99u));
    CHECK(test, sys_finish_act_step(60u, WORK_VERIFY_YES));
    CHECK_EQ_U64(test, sys_kit.counts.run_ended_count, 0);
    CHECK(test, sys_run_readback_absent_tries());
    CHECK_EQ_U64(test, sys_kit.counts.rb_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.rb_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 3);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].next_action, 2);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 1);
    CHECK_EQ_U64(test, sys_kit.counts.person_needed_count, 1);
    CHECK_EQ_U64(test, sys_kit.counts.rejected_count, 0);
    sys_check_frames_in_order(test, 9u);
}

static void t_desk_dry_run_and_prepare_only_send_no_submit(ctest_t *test) {
    CHECK(test, sys_drive_to_preview(WORK_RUN_FLAG_DRY_RUN, 99u));
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, sys_kit.counts.gate_opened_count, 0);
    CHECK_EQ_U64(test, sys_kit.last_gate_result.result, 4);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 1);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].next_action, 0);
    CHECK(test, sys_drive_to_preview(WORK_RUN_FLAG_PREPARE_ONLY, 99u));
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, sys_kit.counts.gate_opened_count, 0);
    CHECK_EQ_U64(test, sys_kit.last_gate_result.result, 3);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 4);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].next_action, 2);
}

static void t_desk_preview_mismatch_refuses_gate_and_stops(ctest_t *test) {
    CHECK(test, sys_drive_to_preview(0u, 1u));
    CHECK_EQ_U64(test, sys_kit.counts.preview_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.last_preview_ended.passed, 0);
    CHECK_EQ_U64(test, sys_kit.last_preview_ended.stop_reason, 3);
    CHECK_EQ_U64(test, sys_kit.last_preview_ended.field_code, 4);
    CHECK_EQ_U64(test, sys_kit.has_last_stop_detail, 1);
    CHECK_EQ_U64(test, sys_kit.last_stop_detail.detail, 1);
    CHECK_EQ_U64(test, run_last_stop_detail(desk_sys_kit_run(&sys_kit)), 1);
    CHECK_EQ_U64(test, sys_kit.counts.gate_opened_count, 0);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].stop_reason, 3);
    CHECK_EQ_U64(test, sys_kit.counts.rejected_count, 0);
}

static void t_desk_preview_field_hash_diff_stops_before_gate_with_index(ctest_t *test) {
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_run_first_four());
    CHECK(test, desk_sys_kit_answer_screen(&sys_kit, 50u));
    CHECK(test, sys_send_preview_fields(1u, 50u, 2u));
    CHECK_EQ_U64(test, sys_kit.has_pending_preview, 0);
    CHECK_EQ_U64(test, sys_kit.counts.gate_opened_count, 0);
    CHECK_EQ_U64(test, sys_kit.counts.preview_ended_count, 1);
    CHECK_EQ_U64(test, sys_kit.last_preview_ended.field_code, 3);
    CHECK_EQ_U64(test, sys_kit.last_preview_ended.fields_checked, 3);
    CHECK_EQ_U64(test, sys_kit.has_last_stop_detail, 1);
    CHECK_EQ_U64(test, sys_kit.last_stop_detail.detail, 2);
    CHECK_EQ_U64(test, run_last_stop_detail(desk_sys_kit_run(&sys_kit)), 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].stop_reason, 3);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, sys_kit.counts.rejected_count, 0);
}

static void sys_check_unlock_still_waits_clear(ctest_t *test) {
    guest_console_probed free_ev = {.probe_time_us = sys_kit.time_us + 2, .status = GUEST_CONSOLE_PROBE_FREE};
    uint8_t site_key[WORK_HASH_BYTES];
    uint32_t inputs_before = sys_kit.counts.driver_moves + sys_kit.counts.driver_buttons + sys_kit.counts.driver_keys;
    CHECK(test, desk_sys_kit_step(&sys_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev));
    CHECK(test, desk_sys_kit_answer_landmark(&sys_kit, GUEST_LANDMARK_PASSED));
    CHECK(test, !guest_gate_is_locked(desk_sys_kit_gate(&sys_kit)));
    site_rest_site_key(TEST_SITE_ONE, site_key);
    CHECK_EQ_U64(test, site_rest_may_start(desk_sys_kit_site_rest(&sys_kit), site_key, sys_kit.time_us).reason, 1);
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK_EQ_U64(test, sys_kit.counts.site_refused_count, 1);
    CHECK_EQ_U64(test, sys_kit.last_site_refused.reason, 1);
    CHECK(test, !run_is_active(desk_sys_kit_run(&sys_kit)));
    CHECK_EQ_U64(test, sys_kit.counts.driver_moves + sys_kit.counts.driver_buttons + sys_kit.counts.driver_keys,
                 inputs_before);
}

static void t_desk_console_lock_mid_run_blocks_all_io_and_waits_clear(ctest_t *test) {
    guest_console_probed held = {.probe_time_us = sys_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_HELD};
    guest_screen_wanted cap_req = {.step_num = 9u};
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_kit.has_pending_input != 0u);
    CHECK(test, desk_sys_kit_step(&sys_kit, GUEST_CONSOLE_PROBED, &held, sizeof held));
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].stop_reason, 5);
    CHECK(test, desk_sys_kit_drain_input(&sys_kit));
    CHECK(test, desk_sys_kit_step(&sys_kit, GUEST_SCREEN_WANTED, &cap_req, sizeof cap_req));
    CHECK(test, !screen_is_capturing(desk_sys_kit_screen(&sys_kit)));
    CHECK_EQ_U64(test, sys_kit.counts.driver_after_lock, 0);
    CHECK_EQ_U64(test, sys_kit.counts.captures_after_lock, 0);
    CHECK_EQ_U64(test, sys_kit.counts.driver_without_landmark, 0);
    CHECK_EQ_U64(test, sys_kit.counts.captures_without_landmark, 0);
    sys_check_unlock_still_waits_clear(test);
}

static void t_desk_verifier_unavailable_and_input_cap_stop_run(ctest_t *test) {
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_finish_act_step(11u, WORK_VERIFY_UNAVAILABLE));
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].stop_reason, 6);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK(test, sys_setup_ready(1u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_finish_act_step(12u, WORK_VERIFY_YES));
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].stop_reason, 4);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
}

static void t_desk_restart_mid_run_marks_unknown_and_runs_readback(ctest_t *test) {
    uint32_t steps_before;
    uint32_t ev_count;
    uint8_t rb_hash[WORK_HASH_BYTES];
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_finish_act_step(15u, WORK_VERIFY_YES));
    steps_before = sys_kit.counts.steps_started;
    CHECK(test, desk_sys_kit_restart(&sys_kit, 2u));
    CHECK_EQ_U64(test, sys_kit.counts.steps_started, steps_before);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].result, 3);
    CHECK_EQ_U64(test, sys_kit.run_ends[0].next_action, 1);
    CHECK_EQ_U64(test, sys_kit.counts.rb_started_count, 1);
    CHECK_EQ_U64(test, sys_kit.counts.submit_intents, 0);
    CHECK(test, sys_send_readback_url(1u, "https://form.test.example/posts/44"));
    CHECK(test, desk_sys_kit_answer_screen(&sys_kit, 25u));
    ev_count = evidence_list_run(desk_sys_kit_evidence(&sys_kit), 1u, sys_ev_items, 32u);
    CHECK_EQ_U64(test, ev_count >= 2u, 1);
    desk_sys_kit_fill(rb_hash, WORK_HASH_BYTES, 25u);
    uint32_t found_rb = 0u;
    for (uint32_t index = 0; index < ev_count; index++) {
        if (sys_ev_items[index].kind == EVIDENCE_ITEM_FRAME &&
            memcmp(sys_ev_items[index].hash, rb_hash, WORK_HASH_BYTES) == 0) found_rb = 1u;
    }
    CHECK_EQ_U64(test, found_rb, 1);
}

static bool sys_lock_and_unlock_site_one(void) {
    guest_console_probed held = {.probe_time_us = sys_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_HELD};
    guest_console_probed free_ev = {.probe_time_us = sys_kit.time_us + 2, .status = GUEST_CONSOLE_PROBE_FREE};
    if (!sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u)) return false;
    if (!desk_sys_kit_step(&sys_kit, GUEST_CONSOLE_PROBED, &held, sizeof held)) return false;
    if (!desk_sys_kit_drain_input(&sys_kit)) return false;
    if (!desk_sys_kit_step(&sys_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev)) return false;
    return desk_sys_kit_answer_landmark(&sys_kit, GUEST_LANDMARK_PASSED);
}

static void t_desk_site_rest_blocks_stopped_site_and_allows_other(ctest_t *test) {
    work_site_cleared clear_ev = {.cleared_time_us = sys_kit.time_us + 3, .person_id = TEST_PERSON_ID};
    uint8_t site_a[WORK_HASH_BYTES];
    uint8_t site_b[WORK_HASH_BYTES];
    CHECK(test, sys_setup_ready(32u));
    site_rest_site_key(TEST_SITE_ONE, site_a);
    site_rest_site_key(TEST_SITE_TWO, site_b);
    CHECK(test, sys_lock_and_unlock_site_one());
    CHECK_EQ_U64(test, sys_kit.counts.person_needed_count, 1);
    CHECK_EQ_U64(test, site_rest_may_start(desk_sys_kit_site_rest(&sys_kit), site_a, sys_kit.time_us).reason, 1);
    CHECK_EQ_U64(test, site_rest_may_start(desk_sys_kit_site_rest(&sys_kit), site_b, sys_kit.time_us).allowed, 1);
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_B, 0u));
    CHECK_EQ_U64(test, sys_kit.last_site_refused.reason, 1);
    memcpy(clear_ev.site_key, site_a, WORK_HASH_BYTES);
    CHECK(test, desk_sys_kit_step(&sys_kit, WORK_SITE_CLEARED, &clear_ev, sizeof clear_ev));
    CHECK_EQ_U64(test, site_rest_may_start(desk_sys_kit_site_rest(&sys_kit), site_a, sys_kit.time_us).allowed, 1);
    CHECK(test, sys_want_run(TEST_SITE_TWO, TEST_HASH_SITE_A, 0u));
    CHECK_EQ_U64(test, sys_kit.counts.site_refused_count, 1);
    CHECK(test, run_is_active(desk_sys_kit_run(&sys_kit)));
}

static void t_desk_site_rest_refuses_resting_and_outside_hours(ctest_t *test) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 3600u, .run_gap_s = 0u};
    work_site_hours_set hours = {.start_min_utc = 60u, .end_min_utc = 120u, .enabled = 1u};
    work_site_cleared clear_ev = {.cleared_time_us = sys_kit.time_us + 2, .person_id = TEST_PERSON_ID,
                                  .stop_reason = WORK_STOP_VERIFIER_UNAVAILABLE};
    uint32_t inputs_before;
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, desk_sys_kit_step(&sys_kit, WORK_SITE_REST_SET, &rest, sizeof rest));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, sys_finish_act_step(11u, WORK_VERIFY_UNAVAILABLE));
    site_rest_site_key(TEST_SITE_ONE, clear_ev.site_key);
    CHECK(test, desk_sys_kit_step(&sys_kit, WORK_SITE_CLEARED, &clear_ev, sizeof clear_ev));
    inputs_before = sys_kit.counts.driver_moves + sys_kit.counts.driver_buttons + sys_kit.counts.driver_keys;
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK_EQ_U64(test, sys_kit.last_site_refused.reason, 2);
    CHECK(test, desk_sys_kit_step(&sys_kit, WORK_SITE_HOURS_SET, &hours, sizeof hours));
    CHECK(test, sys_want_run(TEST_SITE_TWO, TEST_HASH_SITE_A, 0u));
    CHECK_EQ_U64(test, sys_kit.last_site_refused.reason, 3);
    CHECK_EQ_U64(test, sys_kit.counts.driver_moves + sys_kit.counts.driver_buttons + sys_kit.counts.driver_keys,
                 inputs_before);
}

static void t_desk_legacy_verify_answered_still_folds(ctest_t *test) {
    work_verify_answered legacy = {0};
    CHECK(test, sys_setup_ready(32u));
    CHECK(test, sys_want_run(TEST_SITE_ONE, TEST_HASH_SITE_A, 0u));
    CHECK(test, desk_sys_kit_drain_input(&sys_kit));
    CHECK(test, sys_send_tick(1u));
    CHECK(test, desk_sys_kit_answer_screen(&sys_kit, 10u));
    memcpy(legacy.frame_hash, sys_kit.pending_verify.frame_hash, WORK_HASH_BYTES);
    legacy.run_id = sys_kit.pending_verify.run_id;
    legacy.step_index = sys_kit.pending_verify.step_index;
    legacy.question_code = sys_kit.pending_verify.question_code;
    legacy.answer_code = WORK_VERIFY_YES;
    CHECK(test, desk_sys_kit_step(&sys_kit, WORK_VERIFY_ANSWERED, &legacy, sizeof legacy));
    CHECK_EQ_U64(test, run_current_step(desk_sys_kit_run(&sys_kit)), 1);
    CHECK_EQ_U64(test, sys_kit.counts.rejected_count, 1);
}

CTEST_SUITE("desk_system",
            {"desk_system_wires_strict_and_fails_closed", t_desk_system_wires_strict_and_fails_closed},
            {"desk_happy_path_submits_once_and_reads_back_live",
             t_desk_happy_path_submits_once_and_reads_back_live},
            {"desk_readback_absent_ends_run_unknown_without_second_submit",
             t_desk_readback_absent_ends_run_unknown_without_second_submit},
            {"desk_dry_run_and_prepare_only_send_no_submit", t_desk_dry_run_and_prepare_only_send_no_submit},
            {"desk_preview_mismatch_refuses_gate_and_stops", t_desk_preview_mismatch_refuses_gate_and_stops},
            {"desk_preview_field_hash_diff_stops_before_gate_with_index",
             t_desk_preview_field_hash_diff_stops_before_gate_with_index},
            {"desk_console_lock_mid_run_blocks_all_io_and_waits_clear",
             t_desk_console_lock_mid_run_blocks_all_io_and_waits_clear},
            {"desk_verifier_unavailable_and_input_cap_stop_run",
             t_desk_verifier_unavailable_and_input_cap_stop_run},
            {"desk_restart_mid_run_marks_unknown_and_runs_readback",
             t_desk_restart_mid_run_marks_unknown_and_runs_readback},
            {"desk_site_rest_blocks_stopped_site_and_allows_other",
             t_desk_site_rest_blocks_stopped_site_and_allows_other},
            {"desk_site_rest_refuses_resting_and_outside_hours",
             t_desk_site_rest_refuses_resting_and_outside_hours},
            {"desk_legacy_verify_answered_still_folds", t_desk_legacy_verify_answered_still_folds})
