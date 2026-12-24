#include <string.h>

#include "ctest/ctest.h"
#include "tools/e2e/desk/desk_scene.h"
#include "tools/e2e/desk/kit/desk_scene_kit.h"

static desk_scene stage_scene;
static char stage_status[2048];
static char stage_listing_first[DESK_SCENE_LISTING_BYTES];
static char stage_listing_second[DESK_SCENE_LISTING_BYTES];
static char stage_listing_third[DESK_SCENE_LISTING_BYTES];
static char stage_outcome_first[512];
static char stage_outcome_second[512];
static char stage_qmp_first[DESK_SCENE_QMP_CAP];
static char stage_qmp_second[DESK_SCENE_QMP_CAP];
static char stage_keys[512];
static char stage_renew_request[256];
static char stage_renew_expected[256];
static char stage_renew_reply[512];
static core_buf_t stage_buf_first;
static core_buf_t stage_buf_second;
static core_buf_t stage_buf_third;
static core_buf_t stage_buf_outcome_first;
static core_buf_t stage_buf_outcome_second;

static const char desk_stage_title_keys[] =
    "alt_r:1;shift:1;bracket_left:1;bracket_left:0;shift:0;alt_r:0;"
    "alt_r:1;o:1;o:0;alt_r:0;alt_r:1;u:1;u:0;alt_r:0;spc:1;spc:0;1:1;1:0;";

static const char desk_stage_live_url[] = "https://form.test.example/p/41";
static const char desk_stage_field_hash[] =
    "b4ef09bfda1e1463c20ff2e65c17e49eb24cf114af455052aa6a33de15106ca4";

static void desk_stage_init_buffers(ctest_t *test) {
    CHECK(test, core_buf_init(&stage_buf_first, stage_listing_first, sizeof stage_listing_first));
    CHECK(test, core_buf_init(&stage_buf_second, stage_listing_second, sizeof stage_listing_second));
    CHECK(test, core_buf_init(&stage_buf_third, stage_listing_third, sizeof stage_listing_third));
    CHECK(test, core_buf_init(&stage_buf_outcome_first, stage_outcome_first, sizeof stage_outcome_first));
    CHECK(test, core_buf_init(&stage_buf_outcome_second, stage_outcome_second, sizeof stage_outcome_second));
}

static void desk_stage_check_listing_b(ctest_t *test, const core_buf_t *listing) {
    CHECK(test, core_str_find(core_buf_str(listing), core_str_from_cstr("  data/events.raw\n")) != CORE_NPOS);
    CHECK(test, core_buf_len(listing) > 200u);
}

static void desk_stage_check_same_listing(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_second)) == 0);
    desk_stage_check_listing_b(test, &stage_buf_first);
}

static void desk_stage_check_seed_outcome(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_outcome_first),
                       core_buf_cstr(&stage_buf_outcome_second)) == 0);
}

static void desk_stage_check_seed_listing(ctest_t *test) {
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_third)) == 0);
}

static void desk_stage_check_case_determinism(ctest_t *test, uint32_t case_id) {
    desk_stage_init_buffers(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_first));
    CHECK(test, desk_scene_outcome_text(&stage_scene, &stage_buf_outcome_first));
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_second));
    desk_stage_check_same_listing(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_SECOND, case_id, &stage_buf_third));
    CHECK(test, desk_scene_outcome_text(&stage_scene, &stage_buf_outcome_second));
    desk_stage_check_seed_outcome(test);
    desk_stage_check_seed_listing(test);
}

static void desk_stage_check_pacing(ctest_t *test) {
    core_buf_t listing;
    core_str_t record;
    CHECK(test, core_buf_init(&listing, stage_listing_third, sizeof stage_listing_third));
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_SUCCESS, &listing));
    record = desk_scene_qmp_text(&stage_scene);
    CHECK(test, record.len > 0u && record.len <= sizeof stage_qmp_first);
    memcpy(stage_qmp_first, record.ptr, record.len);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_SECOND, DESK_SCENE_CASE_SUCCESS, &listing));
    record = desk_scene_qmp_text(&stage_scene);
    CHECK(test, record.len > 0u && record.len <= sizeof stage_qmp_second);
    memcpy(stage_qmp_second, record.ptr, record.len);
    CHECK(test, strcmp(stage_qmp_first, stage_qmp_second) == 0);
}

static void desk_stage_check_success_club(ctest_t *test) {
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_claim\""), 1u);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_blob\""), 1u);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_report\""), 1u);
    CHECK(test, desk_scene_club_request_has(&stage_scene, 1u, desk_stage_field_hash));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 1u, "\"lease_seq\":21"));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"result\":\"live\""));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, desk_stage_live_url));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"submitted\":true"));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"evidence_hashes\":[\""));
    CHECK(test, desk_scene_club_request_has_mcp_headers(&stage_scene, 0u));
    CHECK(test, desk_scene_club_request_has_mcp_headers(&stage_scene, 1u));
    CHECK(test, desk_scene_club_request_has_mcp_headers(&stage_scene, 2u));
}

static void desk_stage_check_success_report(ctest_t *test) {
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_url(&stage_scene), desk_stage_live_url);
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 1u);
    CHECK(test, !desk_scene_events_has(&stage_scene, "\xD0\xA8\xD0\xBE\xD1\x83 1"));
    CHECK(test, !desk_scene_events_has(&stage_scene, "\xD0\x92\xD1\x80\xD0\xB0\xD1\x82\xD0\xB8 20:00"));
    CHECK(test, !desk_scene_events_has(&stage_scene, "2027-03-14"));
}

static void desk_stage_check_success_run(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    core_buf_t keys;
    CHECK(test, desk_scene_preview_matched(&stage_scene));
    CHECK(test, desk_scene_gate_opened(&stage_scene));
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":true"), 4u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":false"), 4u + DESK_SCENE_START_UPS);
    CHECK(test, core_buf_init(&keys, stage_keys, sizeof stage_keys));
    CHECK(test, desk_scene_key_run(&stage_scene, 1u, &keys));
    CHECK_EQ_STR(test, core_buf_cstr(&keys), desk_stage_title_keys);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_DONE);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 12u);
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 0u);
}

static void desk_stage_t_success(ctest_t *test) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_SUCCESS));
    desk_stage_check_success_club(test);
    desk_stage_check_success_report(test);
    desk_stage_check_success_run(test);
}

static void desk_stage_t_unexpected_screen(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    uint32_t qmp_len;
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_UNEXPECTED_SCREEN));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "stopped");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "screen");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&stage_scene), WORK_STOP_UNEXPECTED_SCREEN);
    CHECK_EQ_U64(test, desk_scene_run_next_action(&stage_scene), WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 6u);
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 1u);
    CHECK_EQ_U64(test, site.stop_reason, WORK_STOP_UNEXPECTED_SCREEN);
    CHECK_EQ_U64(test, site.rest_length_s, 86400u);
    CHECK_EQ_U64(test, site.warnings_7d, 1u);
    qmp_len = desk_scene_qmp_length(&stage_scene);
    CHECK(test, desk_scene_advance(&stage_scene, 12u));
    CHECK_EQ_U64(test, desk_scene_qmp_length(&stage_scene), qmp_len);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_report\""), 1u);
}

static void desk_stage_t_landmark_failed(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_LANDMARK_FAILED));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "stopped");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "signin");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&stage_scene), WORK_STOP_LANDMARK_FAILED);
    CHECK_EQ_U64(test, desk_scene_run_next_action(&stage_scene), WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "input-send-event"), DESK_SCENE_START_INPUTS);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"down\":true"), 0u);
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 1u);
    CHECK_EQ_U64(test, site.stop_reason, WORK_STOP_LANDMARK_FAILED);
    CHECK_EQ_U64(test, site.rest_length_s, 0u);
}

static void desk_stage_t_kill_after_submit(ctest_t *test) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_KILL_AFTER_SUBMIT));
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_report\""), 1u);
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "unknown");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_report_stop_reason(&stage_scene), WORK_CLUB_STOP_NONE);
    CHECK_EQ_STR(test, desk_scene_report_url(&stage_scene), "");
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":true"), 4u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":false"), 4u + DESK_SCENE_START_UPS);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_claim\""), 1u);
    CHECK(test, stage_scene.restarted != 0u);
}

static void desk_stage_t_prepare_only(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_PREPARE_ONLY));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "stopped");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "gate");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_WAITS_PERSON);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&stage_scene), WORK_STOP_NONE);
    CHECK_EQ_U64(test, desk_scene_run_next_action(&stage_scene), WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":true"), 3u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":false"), 3u + DESK_SCENE_START_UPS);
    CHECK(test, desk_scene_preview_matched(&stage_scene));
    CHECK(test, !desk_scene_gate_opened(&stage_scene));
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 1u);
    CHECK_EQ_U64(test, site.stop_reason, WORK_STOP_NONE);
}

static void desk_stage_t_no_default_question(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST,
                               DESK_SCENE_CASE_NO_DEFAULT_QUESTION));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "");
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_DONE);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&stage_scene), WORK_STOP_NONE);
    CHECK(test, desk_scene_preview_matched(&stage_scene));
    CHECK(test, desk_scene_gate_opened(&stage_scene));
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 0u);
}

static void desk_stage_t_scripted_club_forms(ctest_t *test) {
    static const char request[] =
        "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"posting\","
        "\"arguments\":{\"action\":\"desk_renew\",\"job_id\":\"0102030405060708090a0b0c0d0e0f10\",\"lease_seq\":21}}}";
    static const char expected[] =
        "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"{\\\"status\\\":\\\"ok\\\",\\\"lease_end_utc\\\":1800100000}\"}],\"isError\":false}}";
    core_buf_t reply;
    memcpy(stage_renew_request, request, sizeof request);
    memcpy(stage_renew_expected, expected, sizeof expected);
    CHECK(test, core_buf_init(&reply, stage_renew_reply, sizeof stage_renew_reply));
    CHECK(test, desk_scene_build_renew_reply(core_str_from_cstr(stage_renew_request), &reply));
    CHECK_EQ_STR(test, core_buf_cstr(&reply), stage_renew_expected);
}

static void desk_stage_check_local_determinism(ctest_t *test, uint32_t case_id) {
    desk_stage_init_buffers(test);
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_first));
    CHECK(test, desk_scene_listing(&stage_scene, DESK_SCENE_SEED_FIRST, case_id, &stage_buf_second));
    CHECK(test, strcmp(core_buf_cstr(&stage_buf_first), core_buf_cstr(&stage_buf_second)) == 0);
    CHECK(test, core_str_find(core_buf_str(&stage_buf_first),
                              core_str_from_cstr("  data/events.raw\n")) != CORE_NPOS);
}

static void desk_stage_t_same_bytes_cases_0_to_2(ctest_t *test) {
    desk_stage_check_case_determinism(test, 0u);
    desk_stage_check_case_determinism(test, 1u);
    desk_stage_check_case_determinism(test, 2u);
}

static void desk_stage_t_same_bytes_cases_3_to_5(ctest_t *test) {
    desk_stage_check_case_determinism(test, 3u);
    desk_stage_check_case_determinism(test, 4u);
    desk_stage_check_case_determinism(test, 5u);
}

static void desk_stage_t_same_bytes_cases_6_to_8(ctest_t *test) {
    desk_stage_check_case_determinism(test, 6u);
    desk_stage_check_case_determinism(test, 7u);
    desk_stage_check_case_determinism(test, 8u);
}

static void desk_stage_t_local_same_bytes_cases_9_to_10(ctest_t *test) {
    desk_stage_check_local_determinism(test, 9u);
    desk_stage_check_local_determinism(test, 10u);
}

static void desk_stage_t_local_same_bytes_cases_11_to_12(ctest_t *test) {
    desk_stage_check_local_determinism(test, 11u);
    desk_stage_check_local_determinism(test, 12u);
}

static void desk_stage_t_second_seed_pacing(ctest_t *test) {
    desk_stage_check_pacing(test);
}


static void desk_stage_check_refused_report(ctest_t *test) {
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"action\":\"desk_report\""));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"result\":\"stopped\""));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"reason\":\"model_bad_reply\""));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"stop_reason\":10"));
    CHECK(test, desk_scene_club_request_has(&stage_scene, 2u, "\"submitted\":false"));
}

static void desk_stage_check_refused_site(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 1u);
    CHECK_EQ_U64(test, site.stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, site.rest_length_s, 86400u);
    CHECK_EQ_U64(test, site.warnings_7d, 1u);
}

static void desk_stage_check_refused_events(ctest_t *test) {
    CHECK(test, !desk_scene_events_has(&stage_scene, "\xD0\xA8\xD0\xBE\xD1\x83 1"));
    CHECK(test, !desk_scene_events_has(&stage_scene, "\xD0\x92\xD1\x80\xD0\xB0\xD1\x82\xD0\xB8 20:00"));
    CHECK(test, !desk_scene_events_has(&stage_scene, "2027-03-14"));
}

static void desk_stage_t_verifier_refused(ctest_t *test) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, DESK_SCENE_CASE_VERIFIER_REFUSED));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "stopped");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "model_bad_reply");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_report_stop_reason(&stage_scene), WORK_CLUB_STOP_MODEL_BAD_REPLY);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&stage_scene), WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, desk_scene_run_next_action(&stage_scene), WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 11u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":true"), 3u);
    desk_stage_check_refused_report(test);
    desk_stage_check_refused_site(test);
    desk_stage_check_refused_events(test);
}

static void desk_stage_check_console_yes_reports(ctest_t *test) {
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 2u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "");
    CHECK_EQ_STR(test, desk_scene_report_url(&stage_scene), desk_stage_live_url);
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_claim\""), 2u);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_blob\""), 2u);
    CHECK_EQ_U64(test, desk_scene_club_contains_count(&stage_scene, "\"action\":\"desk_report\""), 2u);
}

static void desk_stage_check_console_yes_run(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_DONE);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 12u);
    CHECK_EQ_U64(test, desk_scene_landmark_replies(&stage_scene), 2u);
    CHECK_EQ_U64(test, desk_scene_console_reason(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_qmp_count(&stage_scene, "\"button\":\"left\",\"down\":true"), 8u);
    CHECK(test, desk_scene_site_state(&stage_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 0u);
}

static void desk_stage_t_console_then_landmark(ctest_t *test) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST,
                               DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK));
    desk_stage_check_console_yes_reports(test);
    desk_stage_check_console_yes_run(test);
}

static void desk_stage_check_console_no_status(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, stage_status, sizeof stage_status));
    CHECK(test, desk_scene_status_text(&stage_scene, &out));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("console_locked=true\n")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("console_lock_reason=signin\n")) != CORE_NPOS);
}

static void desk_stage_t_console_then_landmark_no(ctest_t *test) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST,
                               DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK_NO));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_url(&stage_scene), desk_stage_live_url);
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 1u);
    CHECK_EQ_U64(test, stage_scene.claim_requests, 1u);
    CHECK_EQ_U64(test, stage_scene.blob_requests, 1u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_DONE);
    CHECK_EQ_U64(test, desk_scene_landmark_replies(&stage_scene), 2u);
    CHECK_EQ_U64(test, desk_scene_console_reason(&stage_scene), 8u);
    desk_stage_check_console_no_status(test);
}

static void desk_stage_check_outcomes(ctest_t *test, const uint8_t *expected, uint32_t count) {
    uint8_t outcomes[DESK_SCENE_FRAMECHECK_MAX];
    uint32_t got = 0u;
    memset(outcomes, 0, sizeof outcomes);
    CHECK(test, desk_scene_framecheck_outcomes(&stage_scene, outcomes, DESK_SCENE_FRAMECHECK_MAX, &got));
    CHECK_EQ_U64(test, got, count);
    if (got == count && count > 0u) CHECK_EQ_MEM(test, outcomes, got, expected, count);
}

static void desk_stage_check_local_run(ctest_t *test, uint32_t case_id, uint32_t step_answers) {
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST, case_id));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&stage_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_reason(&stage_scene), "");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&stage_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), WORK_RESULT_DONE);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 12u);
    CHECK_EQ_U64(test, desk_scene_step_answers(&stage_scene), step_answers);
    CHECK_EQ_U64(test, desk_scene_preview_answers(&stage_scene), 3u);
    CHECK_EQ_U64(test, desk_scene_readback_answers(&stage_scene), 1u);
}

static void desk_stage_t_local_hash_match(ctest_t *test) {
    static const uint8_t expected[] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    desk_stage_check_local_run(test, DESK_SCENE_CASE_LOCAL_HASH_MATCH, 0u);
    desk_stage_check_outcomes(test, expected, 12u);
}

static void desk_stage_t_local_crop_pass(ctest_t *test) {
    static const uint8_t expected[] = {1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    desk_stage_check_local_run(test, DESK_SCENE_CASE_LOCAL_CROP_PASS, 0u);
    desk_stage_check_outcomes(test, expected, 13u);
}

static void desk_stage_t_local_crop_model(ctest_t *test) {
    static const uint8_t expected[] = {1u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    desk_stage_check_local_run(test, DESK_SCENE_CASE_LOCAL_CROP_MODEL, 1u);
    desk_stage_check_outcomes(test, expected, 13u);
}

static void desk_stage_t_local_crop_missing(ctest_t *test) {
    core_buf_t out;
    CHECK(test, desk_scene_run(&stage_scene, DESK_SCENE_SEED_FIRST,
                               DESK_SCENE_CASE_LOCAL_CROP_MISSING));
    CHECK_EQ_U64(test, desk_scene_report_count(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_club_request_count(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&stage_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_result(&stage_scene), 0u);
    desk_stage_check_outcomes(test, NULL, 0u);
    CHECK(test, core_buf_init(&out, stage_status, sizeof stage_status));
    CHECK(test, desk_scene_status_text(&stage_scene, &out));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("settings_errors=1\n")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr(
        "settings_error_reason=crop_blob_missing:"
        "2d4013f3c9bee01cffa39cc29f5795634e9df9ecc1cb2fc1e04ffbb7b609bde7")) != CORE_NPOS);
}


CTEST_SUITE("desk_e2e",
            {"desk_e2e_success_claim_type_preview_gate_submit_readback_live", desk_stage_t_success},
            {"desk_e2e_unexpected_screen_stops_untouched_report_rests", desk_stage_t_unexpected_screen},
            {"desk_e2e_landmark_failed_stops_before_typing_signin", desk_stage_t_landmark_failed},
            {"desk_e2e_kill_after_submit_reports_unknown_once", desk_stage_t_kill_after_submit},
            {"desk_e2e_prepare_only_waits_at_gate_no_submit", desk_stage_t_prepare_only},
            {"desk_e2e_screen_own_question_reaches_verifier", desk_stage_t_no_default_question},
            {"desk_e2e_scripted_club_forms_are_real_bytes", desk_stage_t_scripted_club_forms},
            {"desk_e2e_same_bytes_cases_0_to_2", desk_stage_t_same_bytes_cases_0_to_2},
            {"desk_e2e_same_bytes_cases_3_to_5", desk_stage_t_same_bytes_cases_3_to_5},
            {"desk_e2e_same_bytes_cases_6_to_8", desk_stage_t_same_bytes_cases_6_to_8},
            {"desk_e2e_second_seed_same_outcome_and_pacing", desk_stage_t_second_seed_pacing},
            {"desk_e2e_verifier_refused_preview_stops_model_bad_reply",
             desk_stage_t_verifier_refused},
            {"desk_e2e_console_then_landmark_yes_unlocks_next_claim",
             desk_stage_t_console_then_landmark},
            {"desk_e2e_console_then_landmark_no_stays_signin",
             desk_stage_t_console_then_landmark_no},
            {"desk_e2e_local_hash_match_asks_only_preview_and_readback",
             desk_stage_t_local_hash_match},
            {"desk_e2e_local_crop_passes_while_hash_misses",
             desk_stage_t_local_crop_pass},
            {"desk_e2e_local_crop_outside_tolerance_asks_one_step_question",
             desk_stage_t_local_crop_model},
            {"desk_e2e_local_crop_blob_missing_refuses_playbook",
             desk_stage_t_local_crop_missing},
            {"desk_e2e_local_same_bytes_cases_9_to_10",
             desk_stage_t_local_same_bytes_cases_9_to_10},
            {"desk_e2e_local_same_bytes_cases_11_to_12",
             desk_stage_t_local_same_bytes_cases_11_to_12})
