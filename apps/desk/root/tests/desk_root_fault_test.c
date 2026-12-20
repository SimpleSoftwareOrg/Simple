#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static desk_root_kit fault_kit;

static const char desk_fault_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char desk_fault_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake fault copy\\\",\\\"images\\\":[]}\"}]}}";

static bool desk_fault_setup(bool auto_verifier) {
    desk_kit_reset(&fault_kit, 1800000000);
    if (!desk_kit_start(&fault_kit)) return false;
    if (!desk_kit_configure_desk(&fault_kit)) return false;
    desk_kit_bring_qmp_up(&fault_kit);
    fault_kit.auto_answer_landmark = 1u;
    if (auto_verifier) {
        fault_kit.auto_answer_verifier = 1u;
        fault_kit.auto_answer_preview = 1u;
        fault_kit.auto_answer_readback = 1u;
    }
    return true;
}

static bool desk_fault_push_preview(void) {
    work_preview_fields header = {0};
    work_field_ref refs[4];
    static const char *const names[4] = {"title", "event_date", "body_text", "image_1"};
    static const uint8_t codes[4] = {WORK_FIELD_TITLE, WORK_FIELD_EVENT_DATE,
                                     WORK_FIELD_BODY_TEXT, WORK_FIELD_IMAGE_COUNT};
    uint32_t bytes = 0u;
    const screen_state *screen = desk_app_selector_state(&fault_kit.app, fault_kit.app.sel_screen, &bytes);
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
    bytes = verify_pack_preview(&header, refs, fault_kit.pack_buf, sizeof fault_kit.pack_buf);
    return bytes != 0u &&
           desk_app_push_input(&fault_kit.app, WORK_PREVIEW_FIELDS, fault_kit.pack_buf, bytes) == DESK_APP_OK;
}

static void t_desk_fault_socket_close_mid_step_no_repeat(ctest_t *test) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_job_json};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_ok_json};
    uint32_t cmds_before_reconnect;
    uint32_t caps_before;
    CHECK(test, desk_fault_setup(true));
    caps_before = desk_kit_count_qmp_substr(&fault_kit, "qmp_capabilities");
    fault_kit.qmp_cmds_before_close = 4u;
    fault_kit.qmp_close_armed = 1u;
    desk_kit_queue_club(&fault_kit, &job_rep);
    desk_kit_queue_club(&fault_kit, &ack_rep);
    CHECK(test, desk_kit_run_turns(&fault_kit, 40u, 250u));
    cmds_before_reconnect = desk_kit_count_qmp_substr(&fault_kit, "input-send-event");
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"result\":\"stopped\""));
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"screen\""));
    CHECK(test, desk_kit_run_turns(&fault_kit, 16u, 500u));
    CHECK(test, desk_kit_count_qmp_substr(&fault_kit, "qmp_capabilities") > caps_before);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&fault_kit, "input-send-event"), cmds_before_reconnect);
}

static bool desk_fault_drive_to_submit(void) {
    uint32_t pv_pushed = 0u;
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_job_json};
    desk_kit_queue_club(&fault_kit, &job_rep);
    for (uint32_t turn = 0u; turn < 2000u; turn++) {
        uint32_t rbytes = 0u;
        const run_state *run = desk_app_selector_state(&fault_kit.app, fault_kit.app.sel_run, &rbytes);
        if (desk_kit_count_qmp_substr(&fault_kit, "\"button\":\"left\",\"down\":false") == 1u) return true;
        if (pv_pushed == 0u && run != NULL && run_current_step(run) == 4u &&
            run_current_phase(run) == WORK_PHASE_CHECK) {
            if (desk_fault_push_preview()) pv_pushed = 1u;
        }
        if (!desk_kit_run_turns(&fault_kit, 1u, 10u)) return false;
    }
    return false;
}

static void t_desk_fault_kill_between_submit_and_readback(ctest_t *test) {
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_ok_json};
    uint32_t submits_before;
    uint32_t keys_before;
    CHECK(test, desk_fault_setup(true));
    CHECK(test, desk_fault_drive_to_submit());
    submits_before = desk_kit_count_qmp_substr(&fault_kit, "\"button\":\"left\",\"down\":true");
    keys_before = desk_kit_count_qmp_substr(&fault_kit, "\"type\":\"key\"");
    CHECK_EQ_U64(test, submits_before, 1u);
    CHECK(test, desk_kit_restart(&fault_kit));
    desk_kit_queue_club(&fault_kit, &ack_rep);
    desk_kit_bring_qmp_up(&fault_kit);
    CHECK(test, desk_kit_run_turns(&fault_kit, 48u, 500u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&fault_kit, "\"button\":\"left\",\"down\":true"), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&fault_kit, "\"type\":\"key\""), keys_before);
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"result\":\"unknown\""));
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"submitted\":true"));
}

static bool desk_fault_wait_reqs(uint32_t target) {
    for (uint32_t turn = 0u; turn < 60u && fault_kit.club_req_count < target; turn++) {
        if (!desk_kit_run_turns(&fault_kit, 1u, 500u)) return false;
    }
    return fault_kit.club_req_count == target;
}

static bool desk_fault_wait_ack(void) {
    for (uint32_t turn = 0u; turn < 40u; turn++) {
        uint32_t cbytes = 0u;
        const club_calls_state *club = desk_app_selector_state(&fault_kit.app, fault_kit.app.sel_club_calls, &cbytes);
        if (club != NULL && club_calls_get_counters(club)->reports_acked == 1u) return true;
        if (!desk_kit_run_turns(&fault_kit, 1u, 500u)) return false;
    }
    return false;
}

static void t_desk_fault_lost_report_repeated_across_restart(ctest_t *test) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_job_json};
    desk_kit_club_reply lost_rep = {HTTPS_TIMEOUT, 0u, 1u, 0u, NULL};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_ok_json};
    CHECK(test, desk_fault_setup(false));
    desk_kit_queue_club(&fault_kit, &job_rep);
    desk_kit_queue_club(&fault_kit, &lost_rep);
    CHECK(test, desk_fault_wait_reqs(2u));
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"action\":\"desk_report\""));
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"lease_seq\":21"));
    CHECK(test, desk_kit_restart(&fault_kit));
    desk_kit_queue_club(&fault_kit, &ack_rep);
    desk_kit_bring_qmp_up(&fault_kit);
    CHECK(test, desk_fault_wait_ack());
    CHECK_EQ_U64(test, fault_kit.club_req_count, 3u);
    CHECK(test, desk_kit_req_has(&fault_kit, 2u, "\"action\":\"desk_report\""));
    CHECK(test, desk_kit_req_has(&fault_kit, 2u, "\"lease_seq\":21"));
    CHECK_EQ_U64(test, club_calls_get_counters(
                     desk_app_selector_state(&fault_kit.app, fault_kit.app.sel_club_calls, NULL))->claims_sent, 1u);
}

static void t_desk_fault_verifier_no_answer_stops_unavailable(ctest_t *test) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_job_json};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_fault_ok_json};
    const run_state *run;
    CHECK(test, desk_fault_setup(false));
    desk_kit_queue_club(&fault_kit, &job_rep);
    desk_kit_queue_club(&fault_kit, &ack_rep);
    CHECK(test, desk_kit_run_turns(&fault_kit, 60u, 500u));
    run = desk_app_selector_state(&fault_kit.app, fault_kit.app.sel_run, NULL);
    CHECK(test, run != NULL);
    CHECK_EQ_U64(test, run_last_stop_reason(run), 6);
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"result\":\"stopped\""));
    CHECK(test, desk_kit_req_has(&fault_kit, 1u, "\"model_bad_reply\""));
}

static void t_desk_fault_unmapped_key_refused_and_stops_run(ctest_t *test) {
    desk_app_mon_req req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u,
                            .key_or_pad = GUEST_KEY_F12, .request_id = 77u};
    CHECK(test, desk_fault_setup(false));
    CHECK(test, desk_kit_run_turns(&fault_kit, 4u, 250u));
    CHECK(test, desk_app_enqueue_mon(&fault_kit.app, &req));
    desk_app_step_drivers(&fault_kit.app, 0u, false);
    CHECK_EQ_U64(test, desk_app_get_counts(&fault_kit.app)->unmapped_keys, 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&fault_kit, "input-send-event"), 0u);
}

CTEST_SUITE("desk_root_fault",
            {"desk_fault_socket_close_mid_step_no_repeat", t_desk_fault_socket_close_mid_step_no_repeat},
            {"desk_fault_kill_between_submit_and_readback", t_desk_fault_kill_between_submit_and_readback},
            {"desk_fault_lost_report_repeated_across_restart", t_desk_fault_lost_report_repeated_across_restart},
            {"desk_fault_verifier_no_answer_stops_unavailable", t_desk_fault_verifier_no_answer_stops_unavailable},
            {"desk_fault_unmapped_key_refused_and_stops_run", t_desk_fault_unmapped_key_refused_and_stops_run})
