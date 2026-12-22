#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DESK_LOCATE_SITE = 1,
    DESK_LOCATE_HASH_SEED = 17,
    DESK_LOCATE_STEP_COUNT = 2,
    DESK_LOCATE_GATE_STEP = 1
};

static desk_sys_kit locate_kit;
static _Alignas(8) unsigned char locate_pack_buf[8192];
static work_step locate_steps[DESK_LOCATE_STEP_COUNT];
static unsigned char locate_checks_buf[WORK_CONTROL_CHECKS_LOADED_BYTES + WORK_CONTROL_CHECK_BYTES];

static const char locate_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1700001800,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake approved venue copy\\\",\\\"images\\\":[]}\"}]}}";

static const char locate_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static void desk_locate_init_step(work_step *step, uint8_t kind, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 10u;
    step->pos_x = 100u;
    step->pos_y = 200u;
}

static bool desk_locate_load_playbook(void) {
    work_playbook_loaded playbook = {0};
    uint32_t bytes;
    desk_locate_init_step(&locate_steps[0], WORK_STEP_MOVE, WORK_STEP_FLAG_LOCATE);
    desk_locate_init_step(&locate_steps[1], WORK_STEP_WAIT, 0u);
    desk_sys_kit_fill(playbook.playbook_hash, WORK_HASH_BYTES, DESK_LOCATE_HASH_SEED);
    playbook.wait_budget_ticks = 100u;
    playbook.step_cap = 16u;
    playbook.step_count = DESK_LOCATE_STEP_COUNT;
    playbook.gate_step = DESK_LOCATE_GATE_STEP;
    bytes = run_pack_playbook(&playbook, locate_steps, locate_pack_buf, sizeof locate_pack_buf);
    if (bytes == 0u) return false;
    return desk_sys_kit_step(&locate_kit, WORK_PLAYBOOK_LOADED, locate_pack_buf, bytes);
}

static bool desk_locate_load_control(void) {
    work_control_checks_loaded header = {0};
    work_control_check record;
    memset(&record, 0, sizeof record);
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, DESK_LOCATE_HASH_SEED);
    header.record_count = 1u;
    record.step_index = 0u;
    record.has_crop = 1u;
    record.left = 200u;
    record.top = 120u;
    record.width = 400u;
    record.height = 40u;
    desk_sys_kit_fill(record.crop_hash, WORK_HASH_BYTES, 61u);
    memcpy(locate_checks_buf, &header, sizeof header);
    memcpy(locate_checks_buf + sizeof header, &record, sizeof record);
    return desk_sys_kit_step(&locate_kit, WORK_CONTROL_CHECKS_LOADED,
                             locate_checks_buf, sizeof locate_checks_buf);
}

static bool desk_locate_setup(void) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_sys_kit_open(&locate_kit)) return false;
    if (!desk_sys_kit_monitor_up(&locate_kit, 1u)) return false;
    if (!desk_sys_kit_unlock_site(&locate_kit, DESK_LOCATE_SITE, DESK_LOCATE_HASH_SEED)) return false;
    if (!desk_sys_kit_configure_guest(&locate_kit, 32u, 5u, 2u)) return false;
    if (!desk_sys_kit_step(&locate_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    if (!desk_locate_load_playbook()) return false;
    if (!desk_locate_load_control()) return false;
    return desk_sys_kit_config_club(&locate_kit, 0u, 5u, 300u);
}

static bool desk_locate_drive_next_req(void) {
    for (uint32_t attempt = 0u; attempt < 3u; attempt++) {
        if (!desk_sys_kit_clock_tick(&locate_kit, 0u)) return false;
        if (locate_kit.has_pending_req != 0u) return true;
    }
    return false;
}

static bool desk_locate_trigger_job(void) {
    work_tick tick = {.count = 1u};
    if (!desk_locate_drive_next_req()) return false;
    if (!desk_sys_kit_answer_club(&locate_kit, 200u, locate_job_json, true)) return false;
    return desk_sys_kit_step(&locate_kit, WORK_TICK, &tick, sizeof tick);
}

static bool desk_locate_body_has(const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || locate_kit.pending_req_body_len < needle_len) return false;
    for (uint32_t pos = 0u; pos + needle_len <= locate_kit.pending_req_body_len; pos++) {
        if (memcmp(locate_kit.pending_req_body + pos, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool desk_locate_last_move_is(uint32_t pos_x, uint32_t pos_y) {
    bool found = false;
    uint32_t last_x = 0u;
    uint32_t last_y = 0u;
    for (uint32_t index = 0u; index < locate_kit.drv_trace_count; index++) {
        const desk_kit_driver_ev *row = &locate_kit.drv_trace[index];
        if (row->kind != GUEST_DRIVER_POINTER_MOVE) continue;
        found = true;
        last_x = row->pos_x;
        last_y = row->pos_y;
    }
    return found && last_x == pos_x && last_y == pos_y;
}

static void desk_locate_assert_report_control(ctest_t *test) {
    const run_state *run = desk_sys_kit_run(&locate_kit);
    CHECK_EQ_U64(test, locate_kit.run_ends[0].result, WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, locate_kit.run_ends[0].stop_reason, WORK_STOP_CONTROL_MISSING);
    CHECK_EQ_U64(test, locate_kit.run_ends[0].next_action, WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, run_last_stop_reason(run), 11u);
    CHECK_EQ_U64(test, locate_kit.counts.club_report_queued_count, 1u);
    CHECK_EQ_U64(test, locate_kit.reports[0].result, WORK_CLUB_RES_STOPPED);
    CHECK_EQ_U64(test, locate_kit.reports[0].stop_reason, WORK_CLUB_STOP_CONTROL);
    CHECK(test, desk_locate_drive_next_req());
    CHECK(test, desk_locate_body_has("\"result\":\"stopped\""));
    CHECK(test, desk_locate_body_has("\"reason\":\"control\""));
    CHECK(test, desk_locate_body_has("\"stop_reason\":6"));
    CHECK(test, desk_sys_kit_answer_club(&locate_kit, 200u, locate_ok_json, false));
}

static const run_state *desk_locate_crop_begin(ctest_t *test, const framecheck_done *done) {
    const run_state *run;
    CHECK(test, desk_locate_setup());
    run = desk_sys_kit_run(&locate_kit);
    CHECK(test, desk_locate_trigger_job());
    CHECK(test, run_is_active(run));
    CHECK_EQ_U64(test, locate_kit.pending_screen_step, 0u);
    CHECK_EQ_U64(test, run_current_phase(run), WORK_PHASE_LOCATE);
    CHECK(test, desk_sys_kit_answer_screen(&locate_kit, 1u));
    CHECK(test, desk_sys_kit_step(&locate_kit, WORK_FRAMECHECK_DONE, done, sizeof *done));
    CHECK(test, desk_sys_kit_drain_input(&locate_kit));
    return run;
}

static void t_desk_locate_crop_point_moves_to_centre_and_step_goes_on(ctest_t *test) {
    framecheck_done done = {.request_num = 1u, .outcome = FRAMECHECK_MATCH};
    const run_state *run = desk_locate_crop_begin(test, &done);
    CHECK(test, desk_locate_last_move_is(400u, 140u));
    CHECK_EQ_U64(test, run_current_phase(run), WORK_PHASE_CAPTURE);
    CHECK_EQ_U64(test, locate_kit.pending_screen_step, 0u);
    CHECK(test, desk_sys_kit_answer_screen(&locate_kit, 2u));
    CHECK_EQ_U64(test, run_current_phase(run), WORK_PHASE_CHECK);
    CHECK_EQ_U64(test, locate_kit.pending_verify.question_code, WORK_QID_SCREEN_MATCHES);
    CHECK(test, desk_sys_kit_answer_verify(&locate_kit, WORK_VERIFY_YES));
    CHECK(test, run_is_active(run));
    CHECK_EQ_U64(test, run_current_step(run), 1u);
    CHECK_EQ_U64(test, run_current_phase(run), WORK_PHASE_CAPTURE);
    CHECK_EQ_U64(test, locate_kit.pending_screen_step, 1u);
}

static void t_desk_locate_no_stops_control_missing_reported_control(ctest_t *test) {
    framecheck_done done = {.request_num = 1u, .outcome = FRAMECHECK_NO_MATCH};
    CHECK(test, desk_locate_setup());
    CHECK(test, desk_locate_trigger_job());
    CHECK(test, desk_sys_kit_answer_screen(&locate_kit, 1u));
    CHECK(test, desk_sys_kit_step(&locate_kit, WORK_FRAMECHECK_DONE, &done, sizeof done));
    desk_locate_assert_report_control(test);
}

static void t_desk_locate_timeout_stops_control_missing_reported_control(ctest_t *test) {
    work_tick tick = {.count = 5u};
    CHECK(test, desk_locate_setup());
    CHECK(test, desk_locate_trigger_job());
    CHECK(test, desk_sys_kit_answer_screen(&locate_kit, 1u));
    CHECK(test, desk_sys_kit_step(&locate_kit, WORK_TICK, &tick, sizeof tick));
    desk_locate_assert_report_control(test);
}

CTEST_SUITE("desk_locate",
            {"desk_locate_crop_point_moves_to_centre_and_step_goes_on",
             t_desk_locate_crop_point_moves_to_centre_and_step_goes_on},
            {"desk_locate_no_stops_control_missing_reported_control",
             t_desk_locate_no_stops_control_missing_reported_control},
            {"desk_locate_timeout_stops_control_missing_reported_control",
             t_desk_locate_timeout_stops_control_missing_reported_control})
