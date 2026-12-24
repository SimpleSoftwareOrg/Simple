#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static desk_root_kit e2e_kit;
static char e2e_expected_prefix[16384];
static char e2e_expected_tail[2048];
static char e2e_move_line[256];

static const char desk_e2e_none_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"none\\\"}\"}]}}";

static const char desk_e2e_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char desk_e2e_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake approved venue copy\\\",\\\"images\\\":[]}\"}]}}";

static const char desk_e2e_job_second_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"2122232425262728292a2b2c2d2e2f30\\\","
    "\\\"pub_id\\\":\\\"3132333435363738393a3b3c3d3e3f40\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":22,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"second fake copy\\\",\\\"images\\\":[]}\"}]}}";

static const char desk_e2e_caps_cmd[] = "{\"execute\":\"qmp_capabilities\",\"id\":1}\n";

static bool desk_e2e_setup(int64_t wall_utc, bool auto_verifiers) {
    desk_kit_reset(&e2e_kit, wall_utc);
    if (!desk_kit_start(&e2e_kit)) return false;
    if (!desk_kit_configure_desk(&e2e_kit)) return false;
    desk_kit_bring_qmp_up(&e2e_kit);
    e2e_kit.auto_answer_landmark = 1u;
    if (auto_verifiers) {
        e2e_kit.auto_answer_verifier = 1u;
        e2e_kit.auto_answer_preview = 1u;
        e2e_kit.auto_answer_readback = 1u;
        e2e_kit.auto_rb_live = 1u;
    }
    return true;
}

static bool desk_e2e_push_preview_fields(void) {
    work_preview_fields header = {0};
    work_field_ref refs[4];
    static const char *const names[4] = {"title", "event_date", "body_text", "image_1"};
    static const uint8_t codes[4] = {WORK_FIELD_TITLE, WORK_FIELD_EVENT_DATE,
                                     WORK_FIELD_BODY_TEXT, WORK_FIELD_IMAGE_COUNT};
    uint32_t bytes = 0u;
    const screen_state *screen = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_screen, &bytes);
    guest_screen_frame last_frame = {0};
    if (screen == NULL || !screen_last_frame(screen, &last_frame)) return false;
    memset(refs, 0, sizeof refs);
    memcpy(header.frame_hash, last_frame.hash, WORK_HASH_BYTES);
    header.run_id = 1u;
    header.step_index = 4u;
    header.field_count = 4u;
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        refs[idx].field_code = codes[idx];
        if (!sha256_of(names[idx], strlen(names[idx]), refs[idx].field_hash)) return false;
    }
    bytes = verify_pack_preview(&header, refs, e2e_kit.pack_buf, sizeof e2e_kit.pack_buf);
    return bytes != 0u &&
           desk_app_push_input(&e2e_kit.app, WORK_PREVIEW_FIELDS, e2e_kit.pack_buf, bytes) == DESK_APP_OK;
}

typedef struct desk_e2e_cmd_buf {
    char *buf;
    size_t cap;
    size_t pos;
    uint64_t cmd_id;
} desk_e2e_cmd_buf;

static void desk_e2e_maybe_push_preview(uint32_t *pv_pushed) {
    uint32_t cbytes = 0u;
    uint32_t vbytes = 0u;
    const verify_state *ver = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_verify, &vbytes);
    const run_state *run = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_run, &cbytes);
    if (*pv_pushed != 0u || ver == NULL || run == NULL) return;
    if (run_current_step(run) == 4u && run_current_phase(run) == WORK_PHASE_CHECK &&
        verify_preview_state(ver) == 0u && desk_e2e_push_preview_fields()) {
        *pv_pushed = 1u;
    }
}

static bool desk_e2e_drive_job_to_live(void) {
    uint32_t pv_pushed = 0u;
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_job_json};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_ok_json};
    desk_kit_queue_club(&e2e_kit, &job_rep);
    desk_kit_queue_club(&e2e_kit, &ack_rep);
    for (uint32_t turn = 0u; turn < 200u; turn++) {
        uint32_t cbytes = 0u;
        const club_calls_state *club = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_club_calls, &cbytes);
        if (club != NULL && club_calls_get_counters(club)->reports_acked == 1u) return true;
        desk_e2e_maybe_push_preview(&pv_pushed);
        if (!desk_kit_run_turns(&e2e_kit, 1u, 500u)) return false;
    }
    return false;
}

static bool desk_e2e_append_key_pair(desk_e2e_cmd_buf *cbuf, const char *qcode) {
    core_buf_t out;
    if (!core_buf_init(&out, cbuf->buf + cbuf->pos, cbuf->cap - cbuf->pos)) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr(qcode), true) != QMP_CODEC_OK) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr(qcode), false) != QMP_CODEC_OK) return false;
    cbuf->pos += core_buf_len(&out);
    return true;
}

static bool desk_e2e_append_shifted_key(desk_e2e_cmd_buf *cbuf, const char *qcode) {
    core_buf_t out;
    if (!core_buf_init(&out, cbuf->buf + cbuf->pos, cbuf->cap - cbuf->pos)) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr("shift"), true) != QMP_CODEC_OK) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr(qcode), true) != QMP_CODEC_OK) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr(qcode), false) != QMP_CODEC_OK) return false;
    if (qmp_cmd_key(&out, cbuf->cmd_id++, core_str_from_cstr("shift"), false) != QMP_CODEC_OK) return false;
    cbuf->pos += core_buf_len(&out);
    return true;
}

static bool desk_e2e_append_word(desk_e2e_cmd_buf *cbuf, const char *word) {
    for (size_t idx = 0u; word[idx] != '\0'; idx++) {
        char ch_buf[2] = {word[idx], '\0'};
        if (word[idx] == '_') {
            if (!desk_e2e_append_shifted_key(cbuf, "minus")) return false;
        } else if (!desk_e2e_append_key_pair(cbuf, ch_buf)) {
            return false;
        }
    }
    return true;
}

static void t_desk_e2e_no_job_sends_no_monitor_command(ctest_t *test) {
    desk_kit_club_reply none_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_none_json};
    CHECK(test, desk_e2e_setup(1800000000, false));
    desk_kit_queue_club(&e2e_kit, &none_rep);
    CHECK(test, desk_kit_run_turns(&e2e_kit, 24u, 250u));
    CHECK_EQ_U64(test, e2e_kit.club_req_count, 1u);
    CHECK(test, desk_kit_req_has(&e2e_kit, 0u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has_mcp_headers(&e2e_kit, 0u));
    CHECK_EQ_MEM(test, e2e_kit.club_reqs[0].auth, e2e_kit.club_reqs[0].auth_len,
                 "Bearer fake-club-secret-token-99", 32u);
    CHECK_EQ_STR(test, qmpsim_recorded(&e2e_kit.qmp).ptr, desk_e2e_caps_cmd);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "input-send-event"), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "screendump"), 0u);
}

static bool desk_e2e_append_shot(desk_e2e_cmd_buf *cbuf, const char *path) {
    core_buf_t out;
    if (!core_buf_init(&out, cbuf->buf + cbuf->pos, cbuf->cap - cbuf->pos)) return false;
    if (qmp_cmd_screendump(&out, cbuf->cmd_id++, core_str_from_cstr(path)) != QMP_CODEC_OK) return false;
    cbuf->pos += core_buf_len(&out);
    return true;
}

static bool desk_e2e_build_expected_cmds(size_t *out_pos, uint64_t *out_next_id) {
    static const char *const words[4] = {"title", "event_date", "body_text", "image_1"};
    static const char *const shots[5] = {
        "/var/shots/shot-0000000000000001.png", "/var/shots/shot-0000000000000002.png",
        "/var/shots/shot-0000000000000003.png", "/var/shots/shot-0000000000000004.png",
        "/var/shots/shot-0000000000000005.png",
    };
    desk_e2e_cmd_buf cbuf = {e2e_expected_prefix, sizeof e2e_expected_prefix, 0u, DESK_KIT_FIRST_JOB_COMMAND};
    for (size_t idx = 0u; idx < 4u; idx++) {
        if (!desk_e2e_append_word(&cbuf, words[idx]) || !desk_e2e_append_shot(&cbuf, shots[idx])) return false;
    }
    if (!desk_e2e_append_shot(&cbuf, shots[4])) return false;
    *out_pos = cbuf.pos;
    *out_next_id = cbuf.cmd_id;
    return true;
}

static bool desk_e2e_append_move(desk_e2e_cmd_buf *cbuf, uint16_t pos_x, uint16_t pos_y) {
    core_buf_t out;
    if (!core_buf_init(&out, cbuf->buf + cbuf->pos, cbuf->cap - cbuf->pos)) return false;
    if (qmp_cmd_abs_move(&out, cbuf->cmd_id++, pos_x, pos_y) != QMP_CODEC_OK) return false;
    cbuf->pos += core_buf_len(&out);
    return true;
}

static bool desk_e2e_append_button(desk_e2e_cmd_buf *cbuf, bool down) {
    core_buf_t out;
    if (!core_buf_init(&out, cbuf->buf + cbuf->pos, cbuf->cap - cbuf->pos)) return false;
    if (qmp_cmd_button(&out, cbuf->cmd_id++, QMP_BTN_LEFT, down) != QMP_CODEC_OK) return false;
    cbuf->pos += core_buf_len(&out);
    return true;
}

static bool desk_e2e_line_is_abs_move(const char *line, size_t line_len) {
    static const char prefix[] =
        "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":[{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":";
    size_t pref_len = strlen(prefix);
    if (line_len <= pref_len || memcmp(line, prefix, pref_len) != 0) return false;
    if (!desk_kit_has_bytes(line, line_len, "{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":")) return false;
    return !desk_kit_has_bytes(line, line_len, "\"btn\"") && !desk_kit_has_bytes(line, line_len, "\"type\":\"key\"");
}

static size_t desk_e2e_scan_move_segment(ctest_t *test, core_str_t slice, uint32_t *out_count,
                                         core_str_t *out_last) {
    size_t pos = 0u;
    *out_count = 0u;
    *out_last = (core_str_t){NULL, 0u};
    while (pos < slice.len) {
        const char *nl_ptr = memchr(slice.ptr + pos, '\n', slice.len - pos);
        size_t line_len;
        if (nl_ptr == NULL) break;
        line_len = (size_t)(nl_ptr - (slice.ptr + pos)) + 1u;
        if (desk_kit_has_bytes(slice.ptr + pos, line_len, "\"screendump\"")) return pos;
        CHECK(test, desk_e2e_line_is_abs_move(slice.ptr + pos, line_len));
        *out_last = (core_str_t){slice.ptr + pos, line_len};
        *out_count += 1u;
        pos += line_len;
    }
    return slice.len;
}

static bool desk_e2e_build_click_tail(uint64_t shot6_id, size_t *out_pos) {
    desk_e2e_cmd_buf cbuf = {e2e_expected_tail, sizeof e2e_expected_tail, 0u, shot6_id};
    if (!desk_e2e_append_shot(&cbuf, "/var/shots/shot-0000000000000006.png")) return false;
    if (!desk_e2e_append_move(&cbuf, 23569u, 27066u)) return false;
    if (!desk_e2e_append_button(&cbuf, true)) return false;
    if (!desk_e2e_append_button(&cbuf, false)) return false;
    if (!desk_e2e_append_shot(&cbuf, "/var/shots/shot-0000000000000007.png")) return false;
    if (!desk_e2e_append_shot(&cbuf, "/var/shots/shot-0000000000000008.png")) return false;
    *out_pos = cbuf.pos;
    return true;
}

static void desk_e2e_check_move_and_click(ctest_t *test, core_str_t tail, uint64_t start_id) {
    uint32_t move_count = 0u;
    core_str_t last_move = {NULL, 0u};
    size_t shot6_off = desk_e2e_scan_move_segment(test, tail, &move_count, &last_move);
    desk_e2e_cmd_buf mbuf = {e2e_move_line, sizeof e2e_move_line, 0u, 0u};
    size_t expected_len = 0u;
    CHECK_EQ_U64(test, move_count, 1u);
    CHECK(test, shot6_off < tail.len);
    mbuf.cmd_id = start_id + move_count - 1u;
    CHECK(test, desk_e2e_append_move(&mbuf, 23569u, 27066u));
    CHECK_EQ_MEM(test, last_move.ptr, last_move.len, mbuf.buf, mbuf.pos);
    CHECK(test, desk_e2e_build_click_tail(start_id + move_count, &expected_len));
    CHECK_EQ_MEM(test, tail.ptr + shot6_off, tail.len - shot6_off, e2e_expected_tail, expected_len);
}

static bool desk_e2e_live_counts_ok(void) {
    return desk_kit_count_qmp_substr(&e2e_kit, "\"button\":\"left\",\"down\":true") == 1u &&
           desk_kit_count_qmp_substr(&e2e_kit, "\"button\":\"left\",\"down\":false") == 1u &&
           desk_kit_count_qmp_substr(&e2e_kit, "\"axis\":\"x\",\"value\":23569") == 2u &&
           desk_kit_count_qmp_substr(&e2e_kit, "\"axis\":\"y\",\"value\":27066") == 2u &&
           desk_kit_count_qmp_substr(&e2e_kit, "\"screendump\"") == 8u &&
           desk_kit_count_blobs(&e2e_kit) == 9u;
}

static bool desk_e2e_log_clean_and_replays(void) {
    return desk_kit_replay_matches_live(&e2e_kit) &&
           !desk_kit_scan_events_for(&e2e_kit, "fake-club-secret-token-99") &&
           !desk_kit_scan_events_for(&e2e_kit, "fake-verifier-secret-key-77") &&
           !desk_kit_scan_events_for(&e2e_kit, "fake approved venue copy") &&
           desk_kit_req_has_mcp_headers(&e2e_kit, 0u) &&
           desk_kit_req_has_mcp_headers(&e2e_kit, 1u);
}

static bool desk_e2e_live_report_and_log_ok(void) {
    uint16_t sel_blobs = evhost_selector(&e2e_kit.app.host, DESK_APP_SYSTEM, "outcall.blobs");
    uint32_t bbytes = 0u;
    const outcall_blobs *blobs = desk_app_selector_state(&e2e_kit.app, sel_blobs, &bbytes);
    return e2e_kit.club_req_count == 2u &&
           blobs != NULL && bbytes == sizeof *blobs && blobs->system == 1u &&
           blobs->by_outcome[0] >= 1u &&
           desk_kit_req_has(&e2e_kit, 1u, "\"result\":\"live\"") &&
           desk_kit_req_has(&e2e_kit, 1u, "\"lease_seq\":21") &&
           desk_kit_req_has(&e2e_kit, 1u, "\"evidence_hashes\":[\"") &&
           desk_e2e_log_clean_and_replays();
}

static void t_desk_e2e_job_to_live_exact_commands_and_report(ctest_t *test) {
    size_t pos = 0u;
    uint64_t next_id = 0u;
    size_t caps_len = strlen(desk_e2e_caps_cmd);
    core_str_t rec;
    core_str_t after_prefix;
    CHECK(test, desk_e2e_setup(1800000000, true));
    CHECK(test, desk_e2e_drive_job_to_live());
    rec = qmpsim_recorded(&e2e_kit.qmp);
    CHECK(test, rec.len > caps_len);
    CHECK_EQ_MEM(test, rec.ptr, caps_len, desk_e2e_caps_cmd, caps_len);
    CHECK(test, desk_e2e_build_expected_cmds(&pos, &next_id));
    CHECK(test, rec.len >= caps_len + pos);
    CHECK_EQ_MEM(test, rec.ptr + caps_len, pos, e2e_expected_prefix, pos);
    after_prefix = (core_str_t){rec.ptr + caps_len + pos, rec.len - (caps_len + pos)};
    desk_e2e_check_move_and_click(test, after_prefix, next_id);
    CHECK(test, desk_e2e_live_counts_ok());
    CHECK(test, desk_e2e_live_report_and_log_ok());
}

static void t_desk_e2e_a_preview_that_differs_clicks_nothing(ctest_t *test) {
    CHECK(test, desk_e2e_setup(1800000000, true));
    e2e_kit.auto_preview_no = 1u;
    CHECK(test, desk_e2e_drive_job_to_live());
    CHECK(test, desk_kit_req_has(&e2e_kit, 1u, "\"result\":\"stopped\""));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"type\":\"btn\""), 0u);
}

static bool desk_e2e_load_no_btn_playbook(void) {
    work_step steps[3];
    memset(steps, 0, sizeof steps);
    steps[0].kind = WORK_STEP_MOVE;
    steps[0].cap_ticks = 30u;
    steps[0].pos_x = 400u;
    steps[0].pos_y = 300u;
    steps[1].kind = WORK_STEP_WAIT;
    steps[1].cap_ticks = 30u;
    steps[2].kind = WORK_STEP_KEY;
    steps[2].cap_ticks = 30u;
    steps[2].key_code = GUEST_KEY_TAB;
    return desk_kit_load_custom_playbook(&e2e_kit, steps, 3u, 0u);
}

static bool desk_e2e_drive_no_btn_to_ack(void) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_job_json};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_ok_json};
    desk_kit_queue_club(&e2e_kit, &job_rep);
    desk_kit_queue_club(&e2e_kit, &ack_rep);
    for (uint32_t turn = 0u; turn < 200u; turn++) {
        uint32_t cbytes = 0u;
        const club_calls_state *club = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_club_calls, &cbytes);
        if (club != NULL && club_calls_get_counters(club)->reports_acked == 1u) return true;
        if (!desk_kit_run_turns(&e2e_kit, 1u, 500u)) return false;
    }
    return false;
}

static void t_desk_e2e_move_wait_key_only_zero_buttons(ctest_t *test) {
    const run_state *run;
    CHECK(test, desk_e2e_setup(1800000000, true));
    CHECK(test, desk_e2e_load_no_btn_playbook());
    CHECK(test, desk_e2e_drive_no_btn_to_ack());
    run = desk_app_selector_state(&e2e_kit.app, e2e_kit.app.sel_run, NULL);
    CHECK(test, run != NULL && run_last_result(run) == 1u && run_steps_taken(run) == 3u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"type\":\"btn\""), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"button\":"), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"type\":\"abs\""), 2u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"axis\":\"x\",\"value\":10247"), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"axis\":\"y\",\"value\":12303"), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "{\"type\":\"qcode\",\"data\":\"tab\"},\"down\":true"), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "{\"type\":\"qcode\",\"data\":\"tab\"},\"down\":false"), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"screendump\""), 3u);
}

static bool desk_e2e_wait_cmds(uint32_t target) {
    for (uint32_t turn = 0u; turn < 400u && e2e_kit.qmp_cmd_count < target; turn++) {
        if (!desk_kit_run_turns(&e2e_kit, 1u, 10u)) return false;
    }
    return e2e_kit.qmp_cmd_count >= target;
}

static void t_desk_e2e_console_lock_mid_run_stops_and_waits_clear(ctest_t *test) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_job_json};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_ok_json};
    desk_kit_club_reply job2_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_job_second_json};
    desk_kit_club_reply ack2_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_ok_json};
    uint32_t cmds_at_lock;
    CHECK(test, desk_e2e_setup(1800000000, true));
    desk_kit_queue_club(&e2e_kit, &job_rep);
    desk_kit_queue_club(&e2e_kit, &ack_rep);
    CHECK(test, desk_e2e_wait_cmds(4u));
    cmds_at_lock = e2e_kit.qmp_cmd_count;
    e2e_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&e2e_kit, 1u, 1000u));
    CHECK(test, desk_kit_run_turns(&e2e_kit, 16u, 500u));
    CHECK_EQ_U64(test, e2e_kit.qmp_cmd_count, cmds_at_lock);
    CHECK(test, desk_kit_req_has(&e2e_kit, 1u, "\"result\":\"stopped\""));
    CHECK(test, desk_kit_req_has(&e2e_kit, 1u, "\"locked\""));
    e2e_kit.lock_file_present = 0u;
    desk_kit_queue_club(&e2e_kit, &job2_rep);
    desk_kit_queue_club(&e2e_kit, &ack2_rep);
    CHECK(test, desk_kit_run_turns(&e2e_kit, 32u, 500u));
    CHECK_EQ_U64(test, e2e_kit.qmp_cmd_count, cmds_at_lock + 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "\"down\":true"),
                 desk_kit_count_qmp_substr(&e2e_kit, "\"down\":false"));
    CHECK(test, desk_kit_req_has(&e2e_kit, 3u, "site waits person"));
}

static void t_desk_e2e_working_hours_blocks_claim_outside_window(ctest_t *test) {
    work_site_hours_set hours = {.start_min_utc = 540u, .end_min_utc = 1020u, .enabled = 1u};
    desk_kit_club_reply none_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_none_json};
    CHECK(test, desk_e2e_setup(1799974800, false));
    CHECK_EQ_I64(test, desk_app_push_input(&e2e_kit.app, WORK_SITE_HOURS_SET, &hours, sizeof hours), DESK_APP_OK);
    desk_kit_queue_club(&e2e_kit, &none_rep);
    CHECK(test, desk_kit_run_turns(&e2e_kit, 24u, 500u));
    CHECK_EQ_U64(test, e2e_kit.club_req_count, 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "input-send-event"), 0u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&e2e_kit, "screendump"), 0u);
    simclock_wall_set(&e2e_kit.clock, 1800003600, 0u);
    CHECK(test, desk_kit_run_turns(&e2e_kit, 65u, 1000u));
    CHECK(test, e2e_kit.club_req_count >= 1u);
}

static bool desk_e2e_set_renew(uint32_t renew_s) {
    club_calls_config_text parts = {
        .host = core_str_from_cstr("club.test.example"),
        .path = core_str_from_cstr("/mcp"),
        .secret_name = core_str_from_cstr("DESK_CLUB_TOKEN"),
    };
    work_club_config_set hdr = {
        .lease_renew_s = renew_s, .report_backoff_base_s = 5u, .report_backoff_max_s = 300u,
        .host_bytes = 17u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 10000u,
    };
    unsigned char buf[128];
    uint32_t len = club_calls_pack_config(&hdr, &parts, buf, sizeof buf);
    return len > 0u && desk_app_push_input(&e2e_kit.app, WORK_CLUB_CONFIG_SET, buf, len) == DESK_APP_OK;
}

static void desk_e2e_check_renew_requests(ctest_t *test) {
    CHECK(test, desk_kit_req_has(&e2e_kit, 0u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_kit_req_has(&e2e_kit, 1u, "\"action\":\"desk_renew\""));
    CHECK(test, desk_kit_req_has_mcp_headers(&e2e_kit, 0u));
    CHECK(test, desk_kit_req_has_mcp_headers(&e2e_kit, 1u));
}

static void t_desk_e2e_renew_request_carries_mcp_headers(ctest_t *test) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_e2e_job_json};
    uint32_t turn;
    CHECK(test, desk_e2e_setup(1800000000, false));
    CHECK(test, desk_e2e_set_renew(1u));
    desk_kit_queue_club(&e2e_kit, &job_rep);
    for (turn = 0u; turn < 100u && e2e_kit.club_req_count < 2u; turn++) {
        CHECK(test, desk_kit_run_turns(&e2e_kit, 1u, 500u));
    }
    CHECK(test, e2e_kit.club_req_count >= 2u);
    desk_e2e_check_renew_requests(test);
}

CTEST_SUITE("desk_root_e2e",
            {"desk_e2e_no_job_sends_no_monitor_command", t_desk_e2e_no_job_sends_no_monitor_command},
            {"desk_e2e_job_to_live_exact_commands_and_report", t_desk_e2e_job_to_live_exact_commands_and_report},
            {"desk_e2e_a_preview_that_differs_clicks_nothing", t_desk_e2e_a_preview_that_differs_clicks_nothing},
            {"desk_e2e_move_wait_key_only_zero_buttons", t_desk_e2e_move_wait_key_only_zero_buttons},
            {"desk_e2e_console_lock_mid_run_stops_and_waits_clear",
             t_desk_e2e_console_lock_mid_run_stops_and_waits_clear},
            {"desk_e2e_working_hours_blocks_claim_outside_window",
             t_desk_e2e_working_hours_blocks_claim_outside_window},
            {"desk_e2e_renew_request_carries_mcp_headers", t_desk_e2e_renew_request_carries_mcp_headers})
