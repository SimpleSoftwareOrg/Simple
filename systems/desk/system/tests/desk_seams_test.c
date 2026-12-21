#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

static desk_sys_kit seam_kit;
static _Alignas(8) unsigned char seam_pack[8192];

static void seam_init_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 20u;
    step->pos_x = 400u;
    step->pos_y = 300u;
    if (text_ref != NULL) {
        size_t len = strlen(text_ref);
        if (len >= WORK_NAME_BYTES) len = WORK_NAME_BYTES - 1u;
        memcpy(step->text_ref, text_ref, len);
    }
}

static bool seam_load_pb_and_rb(const work_step *steps, uint16_t count, uint16_t gate_step) {
    work_playbook_loaded playbook = {.wait_budget_ticks = 100u, .step_cap = 16u,
                                     .step_count = count, .gate_step = gate_step};
    work_readback_loaded readback = {.max_tries = 2u, .spacing_ticks = 5u, .step_count = 1u};
    work_step rb_step;
    uint32_t bytes;
    desk_sys_kit_fill(playbook.playbook_hash, WORK_HASH_BYTES, 17u);
    bytes = run_pack_playbook(&playbook, steps, seam_pack, sizeof seam_pack);
    if (bytes == 0u || !desk_sys_kit_step(&seam_kit, WORK_PLAYBOOK_LOADED, seam_pack, bytes)) return false;
    seam_init_step(&rb_step, WORK_STEP_WAIT, NULL, 0u);
    desk_sys_kit_fill(readback.playbook_hash, WORK_HASH_BYTES, 17u);
    bytes = verify_pack_readback(&readback, &rb_step, seam_pack, sizeof seam_pack);
    return bytes != 0u && desk_sys_kit_step(&seam_kit, WORK_READBACK_LOADED, seam_pack, bytes);
}

static bool seam_setup(const work_step *steps, uint16_t count, uint16_t gate_step) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_sys_kit_open(&seam_kit)) return false;
    if (!desk_sys_kit_monitor_up(&seam_kit, 1u)) return false;
    if (!desk_sys_kit_unlock_site(&seam_kit, 1u, 17u)) return false;
    if (!desk_sys_kit_configure_guest(&seam_kit, 64u, 8u, 4u)) return false;
    if (!desk_sys_kit_step(&seam_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    return seam_load_pb_and_rb(steps, count, gate_step);
}

static bool seam_screen_checks_loaded(const work_screen_check *records, uint16_t count) {
    work_screen_checks_loaded header = {0};
    uint32_t bytes;
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, 17u);
    header.record_count = count;
    memcpy(seam_pack, &header, sizeof header);
    memcpy(seam_pack + sizeof header, records, (size_t)count * WORK_SCREEN_CHECK_BYTES);
    bytes = WORK_SCREEN_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_SCREEN_CHECK_BYTES;
    return desk_sys_kit_step(&seam_kit, WORK_SCREEN_CHECKS_LOADED, seam_pack, bytes);
}

static bool seam_want_run(void) {
    work_run_wanted wanted = {.site_id = 1u};
    desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, 17u);
    desk_sys_kit_fill(wanted.content_hash, WORK_HASH_BYTES, 41u);
    return desk_sys_kit_step(&seam_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
}

static void t_desk_type_step_waits_for_last_key_before_capture(ctest_t *test) {
    work_step step;
    uint32_t sent_keys = 0u;
    seam_init_step(&step, WORK_STEP_TYPE, "ticket_note", 0u);
    step.cap_ticks = 40u;
    CHECK(test, seam_setup(&step, 1u, 0u) && seam_want_run());
    CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 0);
    while (seam_kit.has_pending_input != 0u) {
        guest_input_sent sent = {.request_id = seam_kit.pending_input_id};
        CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
        CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 0);
        seam_kit.has_pending_input = 0u;
        CHECK(test, desk_sys_kit_step(&seam_kit, GUEST_INPUT_SENT, &sent, sizeof sent));
        sent_keys += 1u;
        if (seam_kit.has_pending_input != 0u) CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 0);
    }
    CHECK(test, sent_keys >= 20u);
    CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 1);
    CHECK_EQ_U64(test, seam_kit.has_pending_screen, 1);
}

static bool seam_send_preview(uint32_t run_id, uint16_t step_index) {
    work_preview_fields header = {.run_id = run_id, .step_index = step_index, .field_count = 1u};
    work_field_ref ref = {.field_code = WORK_FIELD_TITLE};
    uint32_t bytes;
    desk_sys_kit_fill(header.frame_hash, WORK_HASH_BYTES, 50u);
    if (!sha256_of("title", 5u, ref.field_hash)) return false;
    bytes = verify_pack_preview(&header, &ref, seam_pack, sizeof seam_pack);
    return bytes != 0u && desk_sys_kit_step(&seam_kit, WORK_PREVIEW_FIELDS, seam_pack, bytes);
}

static void seam_check_step_timeout(ctest_t *test, const work_step *steps) {
    work_verify_timeout_set cfg = {.timeout_ticks = 2u};
    CHECK(test, seam_setup(steps, 2u, 1u));
    CHECK(test, desk_sys_kit_step(&seam_kit, WORK_VERIFY_TIMEOUT_SET, &cfg, sizeof cfg));
    CHECK(test, seam_want_run() && desk_sys_kit_answer_screen(&seam_kit, 10u));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK(test, run_is_active(desk_sys_kit_run(&seam_kit)));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK_EQ_U64(test, seam_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].stop_reason, 6);
}

static void seam_check_preview_timeout(ctest_t *test, const work_step *steps) {
    work_verify_timeout_set cfg = {.timeout_ticks = 2u};
    CHECK(test, seam_setup(steps, 2u, 1u));
    CHECK(test, desk_sys_kit_step(&seam_kit, WORK_VERIFY_TIMEOUT_SET, &cfg, sizeof cfg));
    CHECK(test, seam_want_run() && desk_sys_kit_answer_screen(&seam_kit, 11u));
    CHECK(test, desk_sys_kit_answer_verify(&seam_kit, WORK_VERIFY_YES));
    CHECK(test, desk_sys_kit_answer_screen(&seam_kit, 50u) && seam_send_preview(1u, 1u));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u) && desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK_EQ_U64(test, seam_kit.last_preview_ended.passed, 0);
    CHECK_EQ_U64(test, seam_kit.last_preview_ended.stop_reason, 6);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].stop_reason, 6);
}

static void t_desk_unanswered_questions_stop_verifier_unavailable(ctest_t *test) {
    work_step steps[2];
    seam_init_step(&steps[0], WORK_STEP_WAIT, NULL, 0u);
    seam_init_step(&steps[1], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    seam_check_step_timeout(test, steps);
    seam_check_preview_timeout(test, steps);
}

static void t_desk_refused_screen_wanted_never_reaches_driver_border(ctest_t *test) {
    work_step step;
    guest_console_probed held = {.status = GUEST_CONSOLE_PROBE_HELD};
    guest_screen_wanted req = {.step_num = 3u};
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    CHECK(test, seam_setup(&step, 1u, 0u));
    held.probe_time_us = seam_kit.time_us + 1;
    CHECK(test, desk_sys_kit_step(&seam_kit, GUEST_CONSOLE_PROBED, &held, sizeof held));
    CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 0);
    CHECK(test, desk_sys_kit_step(&seam_kit, GUEST_SCREEN_WANTED, &req, sizeof req));
    CHECK_EQ_U64(test, seam_kit.counts.captures_wanted, 0);
    CHECK_EQ_U64(test, seam_kit.counts.captures_while_locked, 0);
}

static void seam_check_monitor_down(ctest_t *test, const work_step *step) {
    CHECK(test, seam_setup(step, 1u, 0u));
    CHECK(test, desk_sys_kit_config_club(&seam_kit, 0u, 5u, 300u));
    CHECK(test, seam_want_run() && desk_sys_kit_monitor_down(&seam_kit, 1u, 2u));
    CHECK_EQ_U64(test, seam_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].stop_reason, 8);
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK_EQ_U64(test, seam_kit.counts.club_req_count, 0);
    CHECK(test, desk_sys_kit_monitor_up(&seam_kit, 2u));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK(test, seam_kit.counts.club_req_count >= 1u);
}

static void t_desk_monitor_down_and_vm_event_stop_run_and_block_claims(ctest_t *test) {
    work_step step;
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    seam_check_monitor_down(test, &step);
    CHECK(test, seam_setup(&step, 1u, 0u) && seam_want_run());
    CHECK(test, desk_sys_kit_vm_event(&seam_kit, 1u, 3u));
    CHECK_EQ_U64(test, seam_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].stop_reason, 9);
}

static void t_desk_console_unlock_emits_club_clock_wake(ctest_t *test) {
    work_step step;
    uint32_t wakes_before;
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    CHECK(test, desk_sys_kit_open(&seam_kit));
    CHECK(test, desk_sys_kit_monitor_up(&seam_kit, 1u));
    CHECK(test, desk_sys_kit_configure_guest(&seam_kit, 64u, 8u, 4u));
    CHECK(test, seam_load_pb_and_rb(&step, 1u, 0u));
    CHECK(test, desk_sys_kit_config_club(&seam_kit, 0u, 5u, 300u));
    wakes_before = seam_kit.counts.work_clock_wakes;
    CHECK(test, desk_sys_kit_unlock_site(&seam_kit, 1u, 17u));
    CHECK(test, seam_kit.counts.work_clock_wakes > wakes_before);
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK_EQ_U64(test, seam_kit.counts.club_req_count, 1);
}

static void t_desk_restart_defers_readback_until_unlock_then_reads_back_once(ctest_t *test) {
    work_step step;
    guest_console_probed free_ev;
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    CHECK(test, seam_setup(&step, 1u, 0u) && seam_want_run());
    CHECK(test, desk_sys_kit_restart(&seam_kit, 2u));
    CHECK_EQ_U64(test, seam_kit.run_ends[0].result, 3);
    CHECK_EQ_U64(test, seam_kit.counts.rb_started_count, 0);
    CHECK_EQ_U64(test, verify_readback_state(desk_sys_kit_verify(&seam_kit)), 7);
    free_ev = (guest_console_probed){.probe_time_us = seam_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_FREE};
    CHECK(test, desk_sys_kit_step(&seam_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev));
    CHECK(test, desk_sys_kit_answer_landmark(&seam_kit, GUEST_LANDMARK_PASSED));
    CHECK(test, desk_sys_kit_clock_tick(&seam_kit, 0u));
    CHECK_EQ_U64(test, seam_kit.counts.rb_started_count, 1);
    CHECK_EQ_U64(test, seam_kit.counts.submit_intents, 0);
    CHECK(test, desk_sys_kit_answer_screen(&seam_kit, 71u));
    CHECK(test, desk_sys_kit_answer_readback(&seam_kit, WORK_VERIFY_PRESENT));
    CHECK_EQ_U64(test, seam_kit.rb_ends[0].result, 1);
}

static void t_desk_system_bind_uses_caller_blob_system_number(ctest_t *test) {
    static desk_system_binding bad_binding;
    CHECK(test, !desk_system_bind(NULL, 1u));
    CHECK(test, !desk_system_bind(&bad_binding, 0u));
    CHECK(test, !desk_system_bind(&bad_binding, 17u));
    CHECK(test, desk_sys_kit_open_num(&seam_kit, 1u));
    CHECK_EQ_U64(test, seam_kit.binding.outcall_initial.blobs.system, 1);
    CHECK_EQ_U64(test, desk_sys_kit_open_num(&seam_kit, 8u), 1);
    CHECK_EQ_U64(test, seam_kit.binding.outcall_initial.blobs.system, 8);
}

static void t_desk_old_tick_logs_fold_equal_after_clock_migration(ctest_t *test) {
    work_step step;
    work_tick old_work_tick = {.count = 1u};
    guest_console_tick old_guest_tick = {.missed = 0u};
    ev_head head = {0};
    int64_t tick_time;
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    CHECK(test, seam_setup(&step, 1u, 0u));
    tick_time = seam_kit.time_us + 1000000;
    seam_kit.time_us = tick_time;
    CHECK(test, desk_sys_kit_step(&seam_kit, WORK_TICK, &old_work_tick, sizeof old_work_tick));
    CHECK(test, desk_sys_kit_step(&seam_kit, GUEST_CONSOLE_TICK, &old_guest_tick, sizeof old_guest_tick));
    head.kind = WORK_TICK;
    head.len = sizeof old_work_tick;
    head.time_us = tick_time;
    CHECK_EQ_I64(test, desk_sys_kit_site_rest(&seam_kit)->last_tick_time_us, tick_time);
    CHECK_EQ_I64(test, desk_sys_kit_evidence(&seam_kit)->last_tick_time_us, tick_time);
    CHECK_EQ_U64(test, desk_sys_kit_console(&seam_kit)->ticks_since_probe, 1);
    CHECK(test, desk_sys_kit_restart(&seam_kit, 2u));
    CHECK_EQ_I64(test, desk_sys_kit_site_rest(&seam_kit)->last_tick_time_us, tick_time);
    CHECK_EQ_I64(test, desk_sys_kit_evidence(&seam_kit)->last_tick_time_us, tick_time);
}

static void t_desk_local_hash_check_passes_before_model(ctest_t *test) {
    work_step step;
    work_screen_check record;
    framecheck_wanted expected = {.request_num = 1u, .width = 1u, .height = 1u, .kind = FRAMECHECK_KIND_HASH};
    framecheck_done done = {.request_num = 1u, .outcome = FRAMECHECK_MATCH};
    seam_init_step(&step, WORK_STEP_WAIT, NULL, 0u);
    memset(&record, 0, sizeof record);
    record.kind = WORK_SCREEN_KIND_HASH;
    record.width = 1u;
    record.height = 1u;
    CHECK(test, seam_setup(&step, 1u, 0u));
    CHECK(test, seam_screen_checks_loaded(&record, 1u));
    CHECK(test, seam_want_run());
    CHECK(test, desk_sys_kit_answer_screen(&seam_kit, 10u));
    desk_sys_kit_fill(expected.frame_hash, WORK_HASH_BYTES, 10u);
    CHECK(test, desk_sys_kit_journal_has_bytes(&seam_kit, &expected, sizeof expected));
    CHECK(test, desk_sys_kit_step(&seam_kit, WORK_FRAMECHECK_DONE, &done, sizeof done));
    CHECK_EQ_U64(test, seam_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].result, WORK_RESULT_DONE);
    CHECK_EQ_U64(test, seam_kit.counts.rejected_count, 0);
    CHECK_EQ_U64(test, verify_client_local_matched(desk_sys_kit_verify_client(&seam_kit)), 1);
}

static void t_desk_verify_client_without_codec_questions_time_out(ctest_t *test) {
    work_step steps[2];
    const verify_client_state *client;
    seam_init_step(&steps[0], WORK_STEP_WAIT, NULL, 0u);
    seam_init_step(&steps[1], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    CHECK(test, desk_sys_kit_open(&seam_kit));
    client = desk_sys_kit_verify_client(&seam_kit);
    CHECK(test, client != NULL);
    CHECK_EQ_U64(test, client->codec == NULL, 1);
    seam_check_step_timeout(test, steps);
    client = desk_sys_kit_verify_client(&seam_kit);
    CHECK(test, client != NULL);
    CHECK_EQ_U64(test, client->items[0].used, 0);
    CHECK_EQ_U64(test, seam_kit.run_ends[0].stop_reason, 6);
}

CTEST_SUITE("desk_seams",
            {"desk_type_step_waits_for_last_key_before_capture",
             t_desk_type_step_waits_for_last_key_before_capture},
            {"desk_unanswered_questions_stop_verifier_unavailable",
             t_desk_unanswered_questions_stop_verifier_unavailable},
            {"desk_refused_screen_wanted_never_reaches_driver_border",
             t_desk_refused_screen_wanted_never_reaches_driver_border},
            {"desk_monitor_down_and_vm_event_stop_run_and_block_claims",
             t_desk_monitor_down_and_vm_event_stop_run_and_block_claims},
            {"desk_console_unlock_emits_club_clock_wake",
             t_desk_console_unlock_emits_club_clock_wake},
            {"desk_restart_defers_readback_until_unlock_then_reads_back_once",
             t_desk_restart_defers_readback_until_unlock_then_reads_back_once},
            {"desk_system_bind_uses_caller_blob_system_number",
             t_desk_system_bind_uses_caller_blob_system_number},
            {"desk_old_tick_logs_fold_equal_after_clock_migration",
             t_desk_old_tick_logs_fold_equal_after_clock_migration},
            {"desk_local_hash_check_passes_before_model",
             t_desk_local_hash_check_passes_before_model},
            {"desk_verify_client_without_codec_questions_time_out",
             t_desk_verify_client_without_codec_questions_time_out})
