#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DESK_CLUB_SITE_ONE = 1,
    DESK_CLUB_HASH_SEED = 17,
    DESK_CLUB_STEP_COUNT = 6,
    DESK_CLUB_GATE_STEP = 5,
    DESK_CLUB_PERSON_ID = 7
};

static desk_sys_kit club_kit;
static _Alignas(8) unsigned char club_pack_buf[8192];
static work_step club_steps[DESK_CLUB_STEP_COUNT];

static const char desk_club_none_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"none\\\"}\"}]}}";

static const char desk_club_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char desk_club_lost_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"lease_lost\\\"}\"}]}}";

static const char desk_club_withdrawn_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"isError\":true,\"content\":[{\"type\":\"text\","
    "\"text\":\"bad_content: the post was withdrawn\"}]}}";

static const char desk_club_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1700001800,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake approved venue copy\\\",\\\"images\\\":[]}\"}]}}";

static const char desk_club_bad_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":22,\\\"lease_end_utc\\\":1700001800,\\\"site_id\\\":1,\\\"flags\\\":9,"
    "\\\"text_hash\\\":\\\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\\\","
    "\\\"text_bytes\\\":10,\\\"images\\\":[]}\"}]}}";

static void desk_club_init_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 10u;
    step->pos_x = 920u;
    step->pos_y = 660u;
    if (text_ref != NULL) {
        size_t len = strlen(text_ref);
        if (len >= WORK_NAME_BYTES) len = WORK_NAME_BYTES - 1u;
        memcpy(step->text_ref, text_ref, len);
    }
}

static bool desk_club_load_playbook_and_rb(void) {
    work_playbook_loaded playbook = {0};
    work_readback_loaded readback = {0};
    work_step rb_step;
    uint32_t bytes;
    desk_club_init_step(&club_steps[0], WORK_STEP_TYPE, "title", 0u);
    desk_club_init_step(&club_steps[1], WORK_STEP_TYPE, "event_date", 0u);
    desk_club_init_step(&club_steps[2], WORK_STEP_TYPE, "body_text", 0u);
    desk_club_init_step(&club_steps[3], WORK_STEP_UPLOAD, "image_1", 0u);
    desk_club_init_step(&club_steps[4], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    desk_club_init_step(&club_steps[5], WORK_STEP_CLICK, NULL, WORK_STEP_FLAG_SUBMIT);
    desk_sys_kit_fill(playbook.playbook_hash, WORK_HASH_BYTES, DESK_CLUB_HASH_SEED);
    playbook.wait_budget_ticks = 100u;
    playbook.step_cap = 16u;
    playbook.step_count = DESK_CLUB_STEP_COUNT;
    playbook.gate_step = DESK_CLUB_GATE_STEP;
    bytes = run_pack_playbook(&playbook, club_steps, club_pack_buf, sizeof club_pack_buf);
    if (bytes == 0u || !desk_sys_kit_step(&club_kit, WORK_PLAYBOOK_LOADED, club_pack_buf, bytes)) return false;
    desk_club_init_step(&rb_step, WORK_STEP_WAIT, NULL, 0u);
    desk_sys_kit_fill(readback.playbook_hash, WORK_HASH_BYTES, DESK_CLUB_HASH_SEED);
    readback.max_tries = 3u;
    readback.spacing_ticks = 10u;
    readback.step_count = 1u;
    bytes = verify_pack_readback(&readback, &rb_step, club_pack_buf, sizeof club_pack_buf);
    return bytes != 0u && desk_sys_kit_step(&club_kit, WORK_READBACK_LOADED, club_pack_buf, bytes);
}

static bool desk_club_setup(uint32_t renew_s) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_sys_kit_open(&club_kit)) return false;
    if (!desk_sys_kit_monitor_up(&club_kit, 1u)) return false;
    if (!desk_sys_kit_unlock_site(&club_kit, DESK_CLUB_SITE_ONE, DESK_CLUB_HASH_SEED)) return false;
    if (!desk_sys_kit_configure_guest(&club_kit, 32u, 5u, 2u)) return false;
    if (!desk_sys_kit_step(&club_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    if (!desk_club_load_playbook_and_rb()) return false;
    return desk_sys_kit_config_club(&club_kit, renew_s, 5u, 300u);
}

static bool desk_club_drive_next_req(uint32_t skip_s) {
    if (skip_s > 0u && !desk_sys_kit_clock_tick(&club_kit, skip_s - 1u)) return false;
    for (uint32_t step = 0u; step < 3u; step++) {
        if (!desk_sys_kit_clock_tick(&club_kit, 0u)) return false;
        if (club_kit.has_pending_req != 0u) return true;
    }
    return false;
}

static bool desk_club_trigger_and_answer(const char *body, bool as_blob) {
    if (!desk_club_drive_next_req(0u)) return false;
    return desk_sys_kit_answer_club(&club_kit, 200u, body, as_blob);
}

static bool desk_club_headers_ok(void) {
    return desk_sys_kit_req_header_is(&club_kit, 0u, "MCP-Protocol-Version", "2026-07-28") &&
           desk_sys_kit_req_header_is(&club_kit, 1u, "Mcp-Method", "tools/call") &&
           desk_sys_kit_req_header_is(&club_kit, 2u, "Mcp-Name", "posting");
}

static void desk_club_assert_headers(ctest_t *test) {
    CHECK(test, desk_club_headers_ok());
}

static bool desk_club_body_has(const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || club_kit.pending_req_body_len < nlen) return false;
    for (uint32_t pos = 0u; pos + nlen <= club_kit.pending_req_body_len; pos++) {
        if (memcmp(club_kit.pending_req_body + pos, needle, nlen) == 0) return true;
    }
    return false;
}

static bool desk_club_work_tick(uint32_t count) {
    work_tick tick = {.count = count};
    return desk_sys_kit_step(&club_kit, WORK_TICK, &tick, sizeof tick);
}

static bool desk_club_finish_step(uint8_t frame_seed, uint8_t answer_code) {
    if (!desk_sys_kit_drain_input(&club_kit)) return false;
    if (!desk_club_work_tick(1u)) return false;
    if (!desk_sys_kit_answer_screen(&club_kit, frame_seed)) return false;
    return desk_sys_kit_answer_verify(&club_kit, answer_code);
}

static bool desk_club_send_preview(void) {
    work_preview_fields header = {0};
    work_field_ref refs[4];
    static const char *const names[4] = {"title", "event_date", "body_text", "image_1"};
    static const uint8_t codes[4] = {WORK_FIELD_TITLE, WORK_FIELD_EVENT_DATE,
                                     WORK_FIELD_BODY_TEXT, WORK_FIELD_IMAGE_COUNT};
    uint32_t bytes;
    memset(refs, 0, sizeof refs);
    desk_sys_kit_fill(header.frame_hash, WORK_HASH_BYTES, 50u);
    header.run_id = 1u;
    header.step_index = 4u;
    header.field_count = 4u;
    for (uint32_t index = 0u; index < 4u; index++) {
        refs[index].field_code = codes[index];
        if (!sha256_of(names[index], strlen(names[index]), refs[index].field_hash)) return false;
    }
    bytes = verify_pack_preview(&header, refs, club_pack_buf, sizeof club_pack_buf);
    if (bytes == 0u || !desk_sys_kit_step(&club_kit, WORK_PREVIEW_FIELDS, club_pack_buf, bytes)) return false;
    for (uint8_t index = 0u; index < 4u; index++) {
        if (!desk_sys_kit_answer_preview(&club_kit, WORK_VERIFY_YES)) return false;
    }
    return true;
}

static bool desk_club_drive_to_readback(void) {
    if (!desk_club_finish_step(10u, WORK_VERIFY_YES)) return false;
    if (!desk_club_finish_step(20u, WORK_VERIFY_YES)) return false;
    if (!desk_club_finish_step(30u, WORK_VERIFY_YES)) return false;
    if (!desk_club_finish_step(40u, WORK_VERIFY_YES)) return false;
    if (!desk_sys_kit_answer_screen(&club_kit, 50u)) return false;
    if (!desk_club_send_preview()) return false;
    return desk_club_finish_step(60u, WORK_VERIFY_YES);
}

static void t_desk_club_no_job(ctest_t *test) {
    CHECK(test, desk_club_setup(0u));
    CHECK(test, desk_club_trigger_and_answer(desk_club_none_json, true));
    CHECK_EQ_U64(test, club_kit.counts.club_claim_done_count, 1);
    CHECK_EQ_U64(test, club_kit.last_claim_done.outcome, 1);
    CHECK_EQ_U64(test, club_kit.counts.steps_started, 0);
    CHECK_EQ_U64(test, club_kit.counts.club_report_queued_count, 0);
}

static bool desk_club_finish_live_readback(const char *live_url) {
    work_readback_address addr = {.run_id = 1u, .step_index = 0u};
    size_t len = strlen(live_url);
    if (len > WORK_READBACK_URL_MAX) return false;
    addr.url_bytes = (uint16_t)len;
    memcpy(club_pack_buf, &addr, sizeof addr);
    memcpy(club_pack_buf + sizeof addr, live_url, len);
    if (!desk_sys_kit_step(&club_kit, WORK_READBACK_ADDRESS, club_pack_buf, (uint32_t)sizeof addr + addr.url_bytes)) {
        return false;
    }
    return desk_sys_kit_answer_screen(&club_kit, 70u) && desk_sys_kit_answer_readback(&club_kit, WORK_VERIFY_PRESENT);
}

static void t_desk_club_job_to_live_reported_once(ctest_t *test) {
    static const char live_url[] = "https://site.test.example/live/99";
    CHECK(test, desk_club_setup(0u) && desk_club_trigger_and_answer(desk_club_job_json, true));
    desk_club_assert_headers(test);
    CHECK(test, !desk_sys_kit_journal_has(&club_kit, "fake approved venue copy"));
    CHECK(test, desk_club_drive_to_readback() && desk_club_finish_live_readback(live_url));
    CHECK_EQ_U64(test, club_kit.counts.club_report_queued_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].lease_seq, 21);
    CHECK(test, desk_club_drive_next_req(0u) && desk_club_body_has("\"result\":\"live\""));
    CHECK(test, desk_club_body_has(live_url));
    desk_club_assert_headers(test);
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK_EQ_U64(test, club_kit.counts.club_report_done_count, 1);
    CHECK_EQ_U64(test, club_kit.last_report_done.outcome, 1);
    CHECK_EQ_U64(test, club_calls_get_counters(desk_sys_kit_club_calls(&club_kit))->reports_acked, 1);
}

static void t_desk_club_job_stops_for_person_reported_stopped(ctest_t *test) {
    CHECK(test, desk_club_setup(0u));
    CHECK(test, desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK(test, desk_club_finish_step(11u, WORK_VERIFY_UNAVAILABLE));
    CHECK_EQ_U64(test, club_kit.counts.club_report_queued_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 4);
    CHECK_EQ_U64(test, club_kit.reports[0].stop_reason, 10);
    CHECK(test, desk_club_drive_next_req(0u));
    CHECK(test, desk_club_body_has("\"result\":\"stopped\""));
    CHECK(test, desk_club_body_has("model_bad_reply"));
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK_EQ_U64(test, club_kit.last_report_done.outcome, 1);
}

static bool club_calls_send_and_has(uint32_t skip_s, const char *needle) {
    return desk_club_drive_next_req(skip_s) && desk_club_body_has(needle);
}

static bool desk_club_start_stopped_job(void) {
    return desk_club_setup(0u) && desk_club_trigger_and_answer(desk_club_job_json, true) &&
           desk_club_finish_step(11u, WORK_VERIFY_UNAVAILABLE);
}

static bool desk_club_restart_locked_pending(void) {
    const club_calls_state *state;
    if (!desk_sys_kit_restart(&club_kit, 2u)) return false;
    state = desk_sys_kit_club_calls(&club_kit);
    return club_calls_console_locked(state) && club_calls_has_pending_report(state);
}

static void t_desk_club_lost_report_repeated_until_acked(ctest_t *test) {
    CHECK(test, desk_club_start_stopped_job());
    CHECK(test, club_calls_send_and_has(0u, "\"lease_seq\":21"));
    CHECK(test, desk_sys_kit_answer_club_outcome(&club_kit, OUTCALL_OUTCOME_TIMEOUT, 0u));
    CHECK(test, club_calls_has_pending_report(desk_sys_kit_club_calls(&club_kit)));
    CHECK_EQ_U64(test, club_kit.counts.club_report_done_count, 0);
    CHECK(test, desk_sys_kit_clock_tick(&club_kit, 0u));
    CHECK(test, club_calls_send_and_has(10u, "\"lease_seq\":21"));
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK(test, !club_calls_has_pending_report(desk_sys_kit_club_calls(&club_kit)));
    CHECK_EQ_U64(test, club_calls_get_counters(desk_sys_kit_club_calls(&club_kit))->reports_sent, 2);
    CHECK_EQ_U64(test, club_calls_get_counters(desk_sys_kit_club_calls(&club_kit))->reports_acked, 1);
}

static void t_desk_club_restart_between_run_end_and_report(ctest_t *test) {
    CHECK(test, desk_club_start_stopped_job());
    CHECK(test, club_calls_has_pending_report(desk_sys_kit_club_calls(&club_kit)));
    CHECK(test, desk_club_restart_locked_pending());
    CHECK(test, club_calls_send_and_has(0u, "\"action\":\"desk_report\""));
    CHECK(test, desk_club_body_has("\"lease_seq\":21"));
    CHECK_EQ_U64(test, club_calls_get_counters(desk_sys_kit_club_calls(&club_kit))->claims_sent, 1);
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK(test, !club_calls_has_pending_report(desk_sys_kit_club_calls(&club_kit)));
}

static void t_desk_club_bad_job_never_started_and_reported(ctest_t *test) {
    CHECK(test, desk_club_setup(0u));
    CHECK(test, desk_club_trigger_and_answer(desk_club_bad_job_json, true));
    CHECK_EQ_U64(test, club_kit.counts.steps_started, 0);
    CHECK_EQ_U64(test, club_kit.counts.club_claim_done_count, 1);
    CHECK_EQ_U64(test, club_kit.last_claim_done.outcome, 2);
    CHECK_EQ_U64(test, club_kit.counts.club_report_queued_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 2);
    CHECK_EQ_U64(test, club_kit.reports[0].bad_job, 1);
    CHECK(test, desk_club_drive_next_req(0u));
    CHECK(test, desk_club_body_has("\"result\":\"failed\""));
    CHECK(test, desk_club_body_has("\"reason\":\"bad job\""));
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK_EQ_U64(test, club_kit.last_report_done.outcome, 1);
}

static void t_desk_club_lost_lease_stops_run_before_next_step(ctest_t *test) {
    uint32_t steps_before;
    CHECK(test, desk_club_setup(5u));
    CHECK(test, desk_club_trigger_and_answer(desk_club_job_json, true));
    steps_before = club_kit.counts.steps_started;
    CHECK(test, desk_sys_kit_clock_tick(&club_kit, 0u));
    CHECK(test, desk_club_drive_next_req(5u));
    CHECK(test, desk_club_body_has("\"action\":\"desk_renew\""));
    desk_club_assert_headers(test);
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_lost_json, false));
    CHECK_EQ_U64(test, club_kit.counts.club_stop_wanted_count, 1);
    CHECK_EQ_U64(test, club_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, club_kit.run_ends[0].result, 2);
    CHECK_EQ_U64(test, club_kit.counts.steps_started, steps_before);
    CHECK(test, !run_is_active(desk_sys_kit_run(&club_kit)));
}

static bool desk_club_renew_withdrawn(void) {
    return desk_sys_kit_clock_tick(&club_kit, 0u) && desk_club_drive_next_req(5u) &&
           desk_club_body_has("\"action\":\"desk_renew\"") &&
           desk_sys_kit_answer_club(&club_kit, 200u, desk_club_withdrawn_json, false);
}

static void t_desk_club_withdrawn_post_stops_run_and_is_reported(ctest_t *test) {
    CHECK(test, desk_club_setup(5u) && desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK(test, desk_club_renew_withdrawn());
    CHECK_EQ_U64(test, club_kit.last_claim_done.outcome, WORK_CLUB_CLAIM_STOPPED);
    CHECK_EQ_U64(test, club_kit.last_claim_done.detail, WORK_CLUB_WHY_WITHDRAWN);
    CHECK_EQ_U64(test, club_kit.last_stop_wanted.reason, WORK_STOP_REQ_NOT_SENDABLE);
    CHECK_EQ_U64(test, club_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, club_kit.counts.submit_intents, 0);
    CHECK(test, !run_is_active(desk_sys_kit_run(&club_kit)));
    CHECK(test, desk_club_drive_next_req(0u) && desk_club_body_has("\"result\":\"stopped\""));
    CHECK(test, desk_club_body_has("\"submitted\":false"));
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
    CHECK_EQ_U64(test, club_kit.last_report_done.outcome, WORK_CLUB_REP_ACKED);
}

static void t_desk_club_withdrawn_after_submit_still_reports_the_link(ctest_t *test) {
    static const char live_url[] = "https://site.test.example/live/77";
    CHECK(test, desk_club_setup(5u) && desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK(test, desk_club_drive_to_readback());
    CHECK_EQ_U64(test, club_kit.counts.submit_intents, 1);
    CHECK(test, desk_club_renew_withdrawn());
    CHECK_EQ_U64(test, club_kit.last_claim_done.outcome, WORK_CLUB_CLAIM_STOPPED);
    CHECK_EQ_U64(test, club_kit.counts.run_ended_count, 0);
    CHECK(test, desk_club_finish_live_readback(live_url));
    CHECK_EQ_U64(test, club_kit.reports[0].result, WORK_CLUB_RES_LIVE);
    CHECK(test, desk_club_drive_next_req(0u) && desk_club_body_has("\"result\":\"live\""));
    CHECK(test, desk_club_body_has(live_url) && desk_club_body_has("\"submitted\":true"));
    CHECK_EQ_U64(test, club_kit.counts.submit_intents, 1);
}

static void t_desk_club_site_at_rest_refused_and_reported_stopped(ctest_t *test) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 3600u, .run_gap_s = 0u};
    work_site_cleared clr = {.cleared_time_us = 0, .person_id = DESK_CLUB_PERSON_ID,
                             .stop_reason = WORK_STOP_VERIFIER_UNAVAILABLE};
    work_run_wanted wanted = {0};
    uint32_t inputs_before;
    CHECK(test, desk_club_setup(0u));
    CHECK(test, desk_sys_kit_step(&club_kit, WORK_SITE_REST_SET, &rest, sizeof rest));
    desk_sys_kit_fill(wanted.job_id, 16u, 9u);
    desk_sys_kit_fill(wanted.pub_id, 16u, 8u);
    desk_sys_kit_fill(wanted.playbook_hash, 32u, DESK_CLUB_HASH_SEED);
    wanted.site_id = DESK_CLUB_SITE_ONE;
    CHECK(test, desk_sys_kit_step(&club_kit, WORK_RUN_WANTED, &wanted, sizeof wanted));
    CHECK(test, desk_club_finish_step(11u, WORK_VERIFY_UNAVAILABLE));
    site_rest_site_key(DESK_CLUB_SITE_ONE, clr.site_key);
    clr.cleared_time_us = club_kit.time_us + 2;
    CHECK(test, desk_sys_kit_step(&club_kit, WORK_SITE_CLEARED, &clr, sizeof clr));
    inputs_before = club_kit.counts.driver_moves + club_kit.counts.driver_buttons + club_kit.counts.driver_keys;
    CHECK(test, desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK_EQ_U64(test, club_kit.counts.site_refused_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 4);
    CHECK_EQ_U64(test, club_kit.reports[0].reason_detail, 2);
    CHECK(test, desk_club_drive_next_req(0u));
    CHECK(test, desk_club_body_has("site resting"));
    CHECK_EQ_U64(test, club_kit.counts.driver_moves + club_kit.counts.driver_buttons + club_kit.counts.driver_keys,
                 inputs_before);
}

static void t_desk_club_site_refused_reason_reaches_club(ctest_t *test) {
    guest_console_probed held = {0};
    guest_console_probed free_ev = {0};
    work_run_wanted wanted = {0};
    CHECK(test, desk_club_setup(0u));
    desk_sys_kit_fill(wanted.job_id, 16u, 9u);
    desk_sys_kit_fill(wanted.pub_id, 16u, 8u);
    desk_sys_kit_fill(wanted.playbook_hash, 32u, DESK_CLUB_HASH_SEED);
    wanted.site_id = DESK_CLUB_SITE_ONE;
    CHECK(test, desk_sys_kit_step(&club_kit, WORK_RUN_WANTED, &wanted, sizeof wanted));
    held = (guest_console_probed){.probe_time_us = club_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_HELD};
    free_ev = (guest_console_probed){.probe_time_us = club_kit.time_us + 2, .status = GUEST_CONSOLE_PROBE_FREE};
    CHECK(test, desk_sys_kit_step(&club_kit, GUEST_CONSOLE_PROBED, &held, sizeof held));
    CHECK(test, desk_sys_kit_drain_input(&club_kit));
    CHECK(test, desk_sys_kit_step(&club_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev));
    CHECK(test, desk_sys_kit_answer_landmark(&club_kit, GUEST_LANDMARK_PASSED));
    CHECK(test, desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK_EQ_U64(test, club_kit.counts.site_refused_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 4);
    CHECK_EQ_U64(test, club_kit.reports[0].reason_detail, 1);
    CHECK(test, desk_club_drive_next_req(0u));
    CHECK(test, desk_club_body_has("site waits person"));
}

static void t_desk_club_readback_never_comes_ends_unknown(ctest_t *test) {
    CHECK(test, desk_club_setup(0u));
    CHECK(test, desk_club_trigger_and_answer(desk_club_job_json, true));
    CHECK(test, desk_club_drive_to_readback());
    CHECK_EQ_U64(test, club_kit.counts.submit_intents, 1);
    CHECK(test, desk_club_work_tick(600u));
    CHECK_EQ_U64(test, club_kit.counts.submit_intents, 1);
    CHECK_EQ_U64(test, club_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, club_kit.run_ends[0].result, 3);
    CHECK_EQ_U64(test, club_kit.counts.club_report_queued_count, 1);
    CHECK_EQ_U64(test, club_kit.reports[0].result, 3);
    CHECK(test, desk_club_drive_next_req(0u));
    CHECK(test, desk_club_body_has("\"result\":\"unknown\""));
    CHECK(test, desk_sys_kit_answer_club(&club_kit, 200u, desk_club_ok_json, false));
}

static bool desk_club_setup_and_restart(void) {
    return desk_club_setup(0u) && desk_sys_kit_restart(&club_kit, 2u);
}

static void t_desk_club_console_locked_after_restart_until_probe(ctest_t *test) {
    guest_console_probed free_ev = {0};
    CHECK(test, desk_club_setup_and_restart());
    CHECK(test, guest_gate_is_locked(desk_sys_kit_gate(&club_kit)));
    CHECK_EQ_U64(test, console_lock_reason(desk_sys_kit_console(&club_kit)), 1);
    CHECK(test, !desk_club_drive_next_req(2u));
    free_ev = (guest_console_probed){.probe_time_us = club_kit.time_us + 1, .status = GUEST_CONSOLE_PROBE_FREE};
    CHECK(test, desk_sys_kit_step(&club_kit, GUEST_CONSOLE_PROBED, &free_ev, sizeof free_ev));
    CHECK(test, guest_gate_is_locked(desk_sys_kit_gate(&club_kit)));
    CHECK(test, desk_sys_kit_answer_landmark(&club_kit, GUEST_LANDMARK_PASSED));
    CHECK(test, !guest_gate_is_locked(desk_sys_kit_gate(&club_kit)));
    CHECK(test, desk_sys_kit_monitor_up(&club_kit, 2u));
    CHECK(test, club_calls_send_and_has(0u, "\"action\":\"desk_claim\""));
}

CTEST_SUITE("desk_club",
            {"desk_club_no_job", t_desk_club_no_job},
            {"desk_club_job_to_live_reported_once", t_desk_club_job_to_live_reported_once},
            {"desk_club_job_stops_for_person_reported_stopped",
             t_desk_club_job_stops_for_person_reported_stopped},
            {"desk_club_lost_report_repeated_until_acked", t_desk_club_lost_report_repeated_until_acked},
            {"desk_club_restart_between_run_end_and_report", t_desk_club_restart_between_run_end_and_report},
            {"desk_club_bad_job_never_started_and_reported", t_desk_club_bad_job_never_started_and_reported},
            {"desk_club_lost_lease_stops_run_before_next_step",
             t_desk_club_lost_lease_stops_run_before_next_step},
            {"desk_club_withdrawn_post_stops_run_and_is_reported",
             t_desk_club_withdrawn_post_stops_run_and_is_reported},
            {"desk_club_withdrawn_after_submit_still_reports_the_link",
             t_desk_club_withdrawn_after_submit_still_reports_the_link},
            {"desk_club_site_at_rest_refused_and_reported_stopped",
             t_desk_club_site_at_rest_refused_and_reported_stopped},
            {"desk_club_site_refused_reason_reaches_club", t_desk_club_site_refused_reason_reaches_club},
            {"desk_club_readback_never_comes_ends_unknown", t_desk_club_readback_never_comes_ends_unknown},
            {"desk_club_console_locked_after_restart_until_probe",
             t_desk_club_console_locked_after_restart_until_probe})
