#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DESK_REFUSAL_SITE = 1,
    DESK_REFUSAL_HASH_SEED = 17,
    DESK_REFUSAL_STEP_COUNT = 6,
    DESK_REFUSAL_GATE_STEP = 5
};

static desk_sys_kit refusal_kit;
static _Alignas(8) unsigned char refusal_pack_buf[8192];
static work_step refusal_steps[DESK_REFUSAL_STEP_COUNT];

static const char desk_refusal_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";
static const char desk_refusal_job_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
    "\\\"lease_seq\\\":21,\\\"lease_end_utc\\\":1700001800,\\\"site_id\\\":1,\\\"flags\\\":0,"
    "\\\"text\\\":\\\"fake approved venue copy\\\",\\\"images\\\":[]}\"}]}}";

static void desk_refusal_init_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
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

static bool desk_refusal_load_playbook(void) {
    work_playbook_loaded playbook = {0};
    uint32_t bytes;
    desk_refusal_init_step(&refusal_steps[0], WORK_STEP_TYPE, "title", 0u);
    desk_refusal_init_step(&refusal_steps[1], WORK_STEP_TYPE, "event_date", 0u);
    desk_refusal_init_step(&refusal_steps[2], WORK_STEP_TYPE, "body_text", 0u);
    desk_refusal_init_step(&refusal_steps[3], WORK_STEP_UPLOAD, "image_1", 0u);
    desk_refusal_init_step(&refusal_steps[4], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    desk_refusal_init_step(&refusal_steps[5], WORK_STEP_CLICK, NULL, WORK_STEP_FLAG_SUBMIT);
    desk_sys_kit_fill(playbook.playbook_hash, WORK_HASH_BYTES, DESK_REFUSAL_HASH_SEED);
    playbook.wait_budget_ticks = 100u;
    playbook.step_cap = 16u;
    playbook.step_count = DESK_REFUSAL_STEP_COUNT;
    playbook.gate_step = DESK_REFUSAL_GATE_STEP;
    bytes = run_pack_playbook(&playbook, refusal_steps, refusal_pack_buf, sizeof refusal_pack_buf);
    return bytes != 0u &&
           desk_sys_kit_step(&refusal_kit, WORK_PLAYBOOK_LOADED, refusal_pack_buf, bytes);
}

static bool desk_refusal_load_readback(void) {
    work_readback_loaded readback = {0};
    work_step readback_step;
    uint32_t bytes;
    desk_refusal_init_step(&readback_step, WORK_STEP_WAIT, NULL, 0u);
    desk_sys_kit_fill(readback.playbook_hash, WORK_HASH_BYTES, DESK_REFUSAL_HASH_SEED);
    readback.max_tries = 3u;
    readback.spacing_ticks = 10u;
    readback.step_count = 1u;
    bytes = verify_pack_readback(&readback, &readback_step, refusal_pack_buf, sizeof refusal_pack_buf);
    return bytes != 0u &&
           desk_sys_kit_step(&refusal_kit, WORK_READBACK_LOADED, refusal_pack_buf, bytes);
}

static bool desk_refusal_setup(void) {
    work_site_rest_set rest = {.warning_rest_s = 86400u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_sys_kit_open(&refusal_kit)) return false;
    if (!desk_sys_kit_monitor_up(&refusal_kit, 1u)) return false;
    if (!desk_sys_kit_unlock_site(&refusal_kit, DESK_REFUSAL_SITE, DESK_REFUSAL_HASH_SEED)) return false;
    if (!desk_sys_kit_configure_guest(&refusal_kit, 32u, 5u, 2u)) return false;
    if (!desk_sys_kit_step(&refusal_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    if (!desk_refusal_load_playbook()) return false;
    if (!desk_refusal_load_readback()) return false;
    return desk_sys_kit_config_club(&refusal_kit, 0u, 5u, 300u);
}

static bool desk_refusal_drive_next_req(uint32_t skip_s) {
    if (skip_s > 0u && !desk_sys_kit_clock_tick(&refusal_kit, skip_s - 1u)) return false;
    for (uint32_t step = 0u; step < 3u; step++) {
        if (!desk_sys_kit_clock_tick(&refusal_kit, 0u)) return false;
        if (refusal_kit.has_pending_req != 0u) return true;
    }
    return false;
}

static bool desk_refusal_claim_job(void) {
    if (!desk_refusal_drive_next_req(0u)) return false;
    return desk_sys_kit_answer_club(&refusal_kit, 200u, desk_refusal_job_json, true);
}

static bool desk_refusal_body_has(const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || refusal_kit.pending_req_body_len < needle_len) return false;
    for (uint32_t pos = 0u; pos + needle_len <= refusal_kit.pending_req_body_len; pos++) {
        if (memcmp(refusal_kit.pending_req_body + pos, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool desk_refusal_finish_step(uint8_t frame_seed, uint8_t answer_code) {
    work_tick tick = {.count = 1u};
    if (!desk_sys_kit_drain_input(&refusal_kit)) return false;
    if (!desk_sys_kit_step(&refusal_kit, WORK_TICK, &tick, sizeof tick)) return false;
    if (!desk_sys_kit_answer_screen(&refusal_kit, frame_seed)) return false;
    return desk_sys_kit_answer_verify(&refusal_kit, answer_code);
}

static bool desk_refusal_first_four(void) {
    if (!desk_refusal_finish_step(10u, WORK_VERIFY_YES)) return false;
    if (!desk_refusal_finish_step(20u, WORK_VERIFY_YES)) return false;
    if (!desk_refusal_finish_step(30u, WORK_VERIFY_YES)) return false;
    return desk_refusal_finish_step(40u, WORK_VERIFY_YES);
}

static bool desk_refusal_send_preview_fields(void) {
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
    bytes = verify_pack_preview(&header, refs, refusal_pack_buf, sizeof refusal_pack_buf);
    return bytes != 0u &&
           desk_sys_kit_step(&refusal_kit, WORK_PREVIEW_FIELDS, refusal_pack_buf, bytes);
}

static bool desk_refusal_answer_all_preview_yes(void) {
    for (uint8_t index = 0u; index < 4u; index++) {
        if (!desk_sys_kit_answer_preview(&refusal_kit, WORK_VERIFY_YES)) return false;
    }
    return true;
}

static bool desk_refusal_drive_to_preview(void) {
    if (!desk_refusal_setup() || !desk_refusal_claim_job()) return false;
    if (!desk_refusal_first_four()) return false;
    if (!desk_sys_kit_answer_screen(&refusal_kit, 50u)) return false;
    return desk_refusal_send_preview_fields();
}

static bool desk_refusal_pass_preview(void) {
    return desk_refusal_drive_to_preview() && desk_refusal_answer_all_preview_yes();
}

static bool desk_refusal_drive_to_readback(void) {
    if (!desk_refusal_pass_preview()) return false;
    return desk_refusal_finish_step(60u, WORK_VERIFY_YES);
}

static void desk_refusal_assert_site_stopped(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_item_info items[4];
    site_rest_site_info info = {0};
    uint32_t count;
    site_rest_site_key(DESK_REFUSAL_SITE, site_key);
    count = site_rest_list_open(desk_sys_kit_site_rest(&refusal_kit), items, 4u);
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, items[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_MEM(test, items[0].site_key, WORK_HASH_BYTES, site_key, WORK_HASH_BYTES);
    CHECK(test, site_rest_get_site(desk_sys_kit_site_rest(&refusal_kit), site_key,
                                   refusal_kit.time_us, &info));
    CHECK_EQ_U64(test, info.open_item_count, 1);
    CHECK_EQ_U64(test, info.rest_length_s, 86400);
    CHECK_EQ_U64(test, info.warnings_7d, 1);
    CHECK_EQ_U64(test, info.wait_stop_reason, WORK_STOP_VERIFIER_REFUSED);
}

static void desk_refusal_assert_report(ctest_t *test, uint8_t expected_result, uint8_t expected_submitted) {
    const char *result_text = expected_result == WORK_CLUB_RES_UNKNOWN ?
                              "\"result\":\"unknown\"" : "\"result\":\"stopped\"";
    const char *submitted_text = expected_submitted != 0u ? "\"submitted\":true" : "\"submitted\":false";
    CHECK_EQ_U64(test, refusal_kit.counts.club_report_queued_count, 1);
    CHECK_EQ_U64(test, refusal_kit.reports[0].result, expected_result);
    CHECK_EQ_U64(test, refusal_kit.reports[0].stop_reason, WORK_CLUB_STOP_MODEL_BAD_REPLY);
    CHECK_EQ_U64(test, refusal_kit.reports[0].submitted, expected_submitted);
    CHECK(test, desk_refusal_drive_next_req(0u));
    CHECK(test, desk_refusal_body_has(result_text));
    CHECK(test, desk_refusal_body_has("\"stop_reason\":10"));
    CHECK(test, desk_refusal_body_has("\"reason\":\"model_bad_reply\""));
    CHECK(test, desk_refusal_body_has(submitted_text));
    CHECK(test, desk_sys_kit_answer_club(&refusal_kit, 200u, desk_refusal_ok_json, false));
}

static void t_desk_refusal_at_step_question(ctest_t *test) {
    CHECK(test, desk_refusal_setup());
    CHECK(test, desk_refusal_claim_job());
    CHECK(test, desk_refusal_finish_step(11u, WORK_VERIFY_REFUSED));
    CHECK_EQ_U64(test, refusal_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].result, WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].next_action, WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, refusal_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, refusal_kit.has_pending_input, 0);
    CHECK_EQ_U64(test, refusal_kit.counts.person_needed_count, 1);
    desk_refusal_assert_site_stopped(test);
    desk_refusal_assert_report(test, WORK_CLUB_RES_STOPPED, 0);
}

static void t_desk_refusal_at_preview(ctest_t *test) {
    CHECK(test, desk_refusal_drive_to_preview());
    CHECK_EQ_U64(test, refusal_kit.has_pending_preview, 1);
    CHECK(test, desk_sys_kit_answer_preview(&refusal_kit, WORK_VERIFY_REFUSED));
    CHECK_EQ_U64(test, refusal_kit.last_preview_ended.passed, 0);
    CHECK_EQ_U64(test, refusal_kit.last_preview_ended.stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.last_preview_ended.field_code, WORK_FIELD_TITLE);
    CHECK_EQ_U64(test, refusal_kit.counts.gate_opened_count, 0);
    CHECK_EQ_U64(test, refusal_kit.counts.gate_refused_count, 1);
    CHECK_EQ_U64(test, refusal_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].result, WORK_RESULT_STOPPED);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.counts.submit_intents, 0);
    CHECK_EQ_U64(test, refusal_kit.has_pending_input, 0);
    desk_refusal_assert_site_stopped(test);
    desk_refusal_assert_report(test, WORK_CLUB_RES_STOPPED, 0);
}

static void t_desk_refusal_at_gate(ctest_t *test) {
    CHECK(test, desk_refusal_pass_preview());
    CHECK_EQ_U64(test, refusal_kit.counts.gate_opened_count, 1);
    CHECK(test, desk_refusal_finish_step(60u, WORK_VERIFY_REFUSED));
    CHECK_EQ_U64(test, refusal_kit.counts.submit_intents, 1);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].result, WORK_RESULT_UNKNOWN);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].next_action, WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, refusal_kit.has_pending_input, 0);
    desk_refusal_assert_site_stopped(test);
    desk_refusal_assert_report(test, WORK_CLUB_RES_UNKNOWN, 1);
}

static void t_desk_refusal_at_readback(ctest_t *test) {
    CHECK(test, desk_refusal_drive_to_readback());
    CHECK_EQ_U64(test, refusal_kit.counts.rb_started_count, 1);
    CHECK_EQ_U64(test, refusal_kit.counts.submit_intents, 1);
    CHECK(test, desk_sys_kit_answer_screen(&refusal_kit, 70u));
    CHECK_EQ_U64(test, refusal_kit.has_pending_readback, 1);
    CHECK(test, desk_sys_kit_answer_readback(&refusal_kit, WORK_VERIFY_REFUSED));
    CHECK_EQ_U64(test, refusal_kit.counts.rb_ended_count, 1);
    CHECK_EQ_U64(test, refusal_kit.rb_ends[0].result, WORK_RB_RES_UNKNOWN);
    CHECK_EQ_U64(test, refusal_kit.rb_ends[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.rb_ends[0].next_action, WORK_NEXT_PERSON);
    CHECK_EQ_U64(test, refusal_kit.counts.run_ended_count, 1);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].result, WORK_RESULT_UNKNOWN);
    CHECK_EQ_U64(test, refusal_kit.run_ends[0].stop_reason, WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, refusal_kit.counts.submit_intents, 1);
    CHECK_EQ_U64(test, refusal_kit.has_pending_input, 0);
    desk_refusal_assert_site_stopped(test);
    desk_refusal_assert_report(test, WORK_CLUB_RES_UNKNOWN, 1);
}

CTEST_SUITE("desk_refusal",
            {"desk_refusal_at_step_question", t_desk_refusal_at_step_question},
            {"desk_refusal_at_preview", t_desk_refusal_at_preview},
            {"desk_refusal_at_gate", t_desk_refusal_at_gate},
            {"desk_refusal_at_readback", t_desk_refusal_at_readback})
