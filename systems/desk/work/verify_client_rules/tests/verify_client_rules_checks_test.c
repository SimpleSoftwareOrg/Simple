#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

static void verify_client_rules_test_bytes(uint8_t *bytes, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0u; index < count; index++) bytes[index] = (uint8_t)(seed + index);
}

static void t_verify_client_rules_bytes_zero(ctest_t *test) {
    uint8_t bytes[4] = {0u, 0u, 0u, 0u};
    CHECK(test, verify_client_rules_bytes_zero(bytes, 0u));
    CHECK(test, verify_client_rules_bytes_zero(bytes, 4u));
    bytes[2] = 1u;
    CHECK(test, !verify_client_rules_bytes_zero(bytes, 4u));
    CHECK(test, verify_client_rules_bytes_zero(bytes, 2u));
}

static void t_verify_client_rules_add_sat(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_add_sat(0u, 0u), 0);
    CHECK_EQ_U64(test, verify_client_rules_add_sat(4u, 5u), 9);
    CHECK_EQ_U64(test, verify_client_rules_add_sat(UINT32_MAX - 1u, 1u), UINT32_MAX);
    CHECK_EQ_U64(test, verify_client_rules_add_sat(UINT32_MAX - 1u, 2u), UINT32_MAX);
    CHECK_EQ_U64(test, verify_client_rules_add_sat(UINT32_MAX, 1u), UINT32_MAX);
}

static void t_verify_client_rules_bump(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_bump(0u), 1);
    CHECK_EQ_U64(test, verify_client_rules_bump(41u), 42);
    CHECK_EQ_U64(test, verify_client_rules_bump(UINT32_MAX), UINT32_MAX);
}

static void t_verify_client_rules_timeout_limit(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(0u, 0u), 5);
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(0u, 7u), 5);
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(1u, 0u), 5);
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(1u, 1u), 1);
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(1u, 60u), 60);
    CHECK_EQ_U64(test, verify_client_rules_timeout_limit(1u, 61u), 5);
}

static void t_verify_client_rules_tick_delta(ctest_t *test) {
    clock_tick event = {.missed = 4u, .at_s = 9u, .asked_s = 2u, .reserved = 0u};
    CHECK_EQ_U64(test, verify_client_rules_tick_delta(1u, &event), 1);
    CHECK_EQ_U64(test, verify_client_rules_tick_delta(0u, &event), 5);
    event.missed = UINT32_MAX;
    CHECK_EQ_U64(test, verify_client_rules_tick_delta(0u, &event), UINT32_MAX);
}

static void t_verify_client_rules_tick_expires(ctest_t *test) {
    clock_tick event = {.missed = 4u, .at_s = 2u, .asked_s = 1u, .reserved = 0u};
    verify_client_rules_wait wait = {.ticks = 0u, .fresh = 1u, .expired = 0u};
    CHECK(test, !verify_client_rules_tick_expires(5u, &wait, &event));
    wait.ticks = 4u;
    CHECK(test, verify_client_rules_tick_expires(5u, &wait, &event));
    wait.ticks = 0u;
    wait.fresh = 0u;
    CHECK(test, verify_client_rules_tick_expires(5u, &wait, &event));
    CHECK(test, !verify_client_rules_tick_expires(6u, &wait, &event));
    wait.expired = 1u;
    CHECK(test, verify_client_rules_tick_expires(UINT32_MAX, &wait, &event));
}

static void t_verify_client_rules_asked_ok(ctest_t *test) {
    work_verify_asked event = {0};
    event.question_code = WORK_QID_SESSION_ALIVE;
    CHECK(test, verify_client_rules_asked_ok(&event));
    event.question_code = 0u;
    CHECK(test, !verify_client_rules_asked_ok(&event));
    event.question_code = 9u;
    CHECK(test, !verify_client_rules_asked_ok(&event));
    event.question_code = WORK_QID_MAX;
    event.step_index = WORK_STEP_INDEX_MAX;
    CHECK(test, verify_client_rules_asked_ok(&event));
    event.step_index = 64u;
    CHECK(test, !verify_client_rules_asked_ok(&event));
    event.step_index = 0u;
    event.reserved[3] = 1u;
    CHECK(test, !verify_client_rules_asked_ok(&event));
}

static void t_verify_client_rules_preview_ok(ctest_t *test) {
    work_preview_asked event = {0};
    event.question_code = WORK_QID_PREVIEW_MATCHES;
    event.field_code = WORK_FIELD_TITLE;
    CHECK(test, verify_client_rules_preview_ok(&event));
    event.question_code = 0u;
    CHECK(test, !verify_client_rules_preview_ok(&event));
    event.question_code = WORK_QID_MAX;
    event.field_code = 0u;
    CHECK(test, !verify_client_rules_preview_ok(&event));
    event.field_code = 11u;
    CHECK(test, !verify_client_rules_preview_ok(&event));
    event.field_code = WORK_FIELD_MAX;
    event.step_index = 64u;
    CHECK(test, !verify_client_rules_preview_ok(&event));
    event.step_index = 0u;
    event.reserved[7] = 1u;
    CHECK(test, !verify_client_rules_preview_ok(&event));
}

static void t_verify_client_rules_screen_payload_ok(ctest_t *test) {
    work_screen_checks_loaded event = {0};
    unsigned char tail[4] = {0u, 0u, 0u, 0u};
    ev_bytes bytes = {.bytes = tail, .len = 96u, .reserved = 0u};
    event.record_count = 2u;
    CHECK(test, !verify_client_rules_screen_payload_ok(NULL, bytes));
    CHECK(test, verify_client_rules_screen_payload_ok(&event, bytes));
    bytes.len = 95u;
    CHECK(test, !verify_client_rules_screen_payload_ok(&event, bytes));
    bytes.len = 96u;
    bytes.bytes = NULL;
    CHECK(test, !verify_client_rules_screen_payload_ok(&event, bytes));
    bytes.bytes = tail;
    event.record_count = 0u;
    CHECK(test, !verify_client_rules_screen_payload_ok(&event, bytes));
    event.record_count = 129u;
    CHECK(test, !verify_client_rules_screen_payload_ok(&event, bytes));
    event.record_count = 128u;
    bytes.len = 128u * 48u;
    CHECK(test, verify_client_rules_screen_payload_ok(&event, bytes));
}

static void t_verify_client_rules_asked_fields_ok(ctest_t *test) {
    work_verify_asked event = {0};
    CHECK(test, !verify_client_rules_asked_fields_ok(NULL));
    CHECK(test, verify_client_rules_asked_fields_ok(&event));
    event.step_index = 64u;
    CHECK(test, !verify_client_rules_asked_fields_ok(&event));
    event.step_index = 0u;
    event.question_code = 9u;
    CHECK(test, !verify_client_rules_asked_fields_ok(&event));
    event.question_code = 0u;
    event.reserved[8] = 1u;
    CHECK(test, !verify_client_rules_asked_fields_ok(&event));
}

static void t_verify_client_rules_done_ok(ctest_t *test) {
    framecheck_done event = {0};
    CHECK(test, !verify_client_rules_done_ok(NULL));
    CHECK(test, verify_client_rules_done_ok(&event));
    event.reserved[1] = 1u;
    CHECK(test, !verify_client_rules_done_ok(&event));
}

static void t_verify_client_rules_run_started_ok(ctest_t *test) {
    work_run_started event = {0};
    event.step_count = 1u;
    CHECK(test, !verify_client_rules_run_started_ok(NULL));
    CHECK(test, verify_client_rules_run_started_ok(&event));
    event.step_count = 0u;
    CHECK(test, !verify_client_rules_run_started_ok(&event));
    event.step_count = 65u;
    CHECK(test, !verify_client_rules_run_started_ok(&event));
    event.step_count = 64u;
    event.flags = 3u;
    CHECK(test, verify_client_rules_run_started_ok(&event));
    event.flags = 4u;
    CHECK(test, !verify_client_rules_run_started_ok(&event));
    event.flags = 0u;
    event.reserved[5] = 1u;
    CHECK(test, !verify_client_rules_run_started_ok(&event));
}

static void t_verify_client_rules_request_next(ctest_t *test) {
    uint64_t next = 0u;
    CHECK(test, verify_client_rules_request_next(4u, &next));
    CHECK_EQ_U64(test, next, 5);
    CHECK(test, !verify_client_rules_request_next(UINT64_MAX, &next));
    CHECK_EQ_U64(test, next, 5);
    CHECK(test, !verify_client_rules_request_next(0u, NULL));
}

static void t_verify_client_rules_frame_bytes_match(ctest_t *test) {
    uint8_t stored[WORK_HASH_BYTES];
    uint8_t hash[WORK_HASH_BYTES];
    verify_client_rules_test_bytes(stored, WORK_HASH_BYTES, 1u);
    verify_client_rules_test_bytes(hash, WORK_HASH_BYTES, 1u);
    CHECK_EQ_U64(test, verify_client_rules_frame_bytes_match(1u, stored, hash, 240u), 240);
    CHECK_EQ_U64(test, verify_client_rules_frame_bytes_match(0u, stored, hash, 240u), 0);
    hash[4] = 9u;
    CHECK_EQ_U64(test, verify_client_rules_frame_bytes_match(1u, stored, hash, 240u), 0);
    CHECK_EQ_U64(test, verify_client_rules_frame_bytes_match(1u, stored, stored, 0u), 0);
}

static void t_verify_client_rules_pending_screen_step(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_pending_screen_step(0x1234u), 0x34);
    CHECK_EQ_U64(test, verify_client_rules_pending_screen_step(0u), 0);
}

static void t_verify_client_rules_control_candidate_steps_ok(ctest_t *test) {
    unsigned char bytes[WORK_CONTROL_CHECKS_LOADED_BYTES + 2u * WORK_CONTROL_CHECK_BYTES];
    work_control_check record;
    memset(bytes, 0, sizeof bytes);
    CHECK(test, verify_client_rules_control_candidate_steps_ok(bytes, 2u));
    memset(&record, 0, sizeof record);
    record.step_index = 64u;
    memcpy(bytes + WORK_CONTROL_CHECKS_LOADED_BYTES + WORK_CONTROL_CHECK_BYTES, &record, sizeof record);
    CHECK(test, verify_client_rules_control_candidate_steps_ok(bytes, 1u));
    CHECK(test, !verify_client_rules_control_candidate_steps_ok(bytes, 2u));
    record.step_index = 63u;
    memcpy(bytes + WORK_CONTROL_CHECKS_LOADED_BYTES + WORK_CONTROL_CHECK_BYTES, &record, sizeof record);
    CHECK(test, verify_client_rules_control_candidate_steps_ok(bytes, 2u));
}

static void t_verify_client_rules_control_replied(ctest_t *test) {
    work_verify_asked event = {0};
    work_verify_replied replied;
    memset(&replied, 0x5A, sizeof replied);
    verify_client_rules_test_bytes(event.frame_hash, WORK_HASH_BYTES, 7u);
    event.run_id = 31u;
    event.step_index = 4u;
    event.question_code = 6u;
    verify_client_rules_control_replied(&event, &replied);
    CHECK_EQ_U64(test, memcmp(replied.frame_hash, event.frame_hash, WORK_HASH_BYTES), 0);
    CHECK_EQ_U64(test, replied.run_id, 31);
    CHECK_EQ_U64(test, replied.step_index, 4);
    CHECK_EQ_U64(test, replied.point_x, 0);
    CHECK_EQ_U64(test, replied.point_y, 0);
    CHECK_EQ_U64(test, replied.question_code, 6);
    CHECK_EQ_U64(test, replied.answer_code, 2);
    CHECK_EQ_U64(test, replied.question_kind, 1);
    CHECK_EQ_U64(test, replied.reserved[0], 0);
    CHECK_EQ_U64(test, replied.reserved[2], 0);
}

static void t_verify_client_rules_control_wanted(ctest_t *test) {
    work_verify_asked event = {0};
    work_control_check record = {0};
    framecheck_wanted wanted = {0};
    verify_client_rules_test_bytes(event.frame_hash, WORK_HASH_BYTES, 2u);
    verify_client_rules_test_bytes(record.crop_hash, WORK_HASH_BYTES, 9u);
    record.has_crop = 1u;
    record.left = 11u;
    record.top = 22u;
    record.width = 30u;
    record.height = 40u;
    record.tol_pct = 12u;
    record.delta = 7u;
    CHECK(test, verify_client_rules_control_wanted(&event, &record, 55u, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, 55);
    CHECK_EQ_U64(test, memcmp(wanted.frame_hash, event.frame_hash, 32u), 0);
    CHECK_EQ_U64(test, memcmp(wanted.ref_hash, record.crop_hash, 32u), 0);
    CHECK_EQ_U64(test, wanted.left, 11);
    CHECK_EQ_U64(test, wanted.top, 22);
    CHECK_EQ_U64(test, wanted.width, 30);
    CHECK_EQ_U64(test, wanted.height, 40);
    CHECK_EQ_U64(test, wanted.kind, 2);
    CHECK_EQ_U64(test, wanted.tol_pct, 12);
    CHECK_EQ_U64(test, wanted.delta, 7);
    CHECK_EQ_U64(test, wanted.reserved[0], 0);
    record.has_crop = 0u;
    wanted.request_num = 77u;
    CHECK(test, !verify_client_rules_control_wanted(&event, &record, 56u, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, 77);
}

static void t_verify_client_rules_control_u16(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_control_u16(0u), 0);
    CHECK_EQ_U64(test, verify_client_rules_control_u16(1234u), 1234);
    CHECK_EQ_U64(test, verify_client_rules_control_u16(65535u), 65535);
    CHECK_EQ_U64(test, verify_client_rules_control_u16(65536u), 0);
}

static void t_verify_client_rules_control_record(ctest_t *test) {
    work_control_check records[3] = {{.step_index = 1u}, {.step_index = 5u}, {.step_index = 9u}};
    CHECK(test, verify_client_rules_control_record(records, 3u, 5u) == &records[1]);
    CHECK(test, verify_client_rules_control_record(records, 3u, 2u) == NULL);
    CHECK(test, verify_client_rules_control_record(records, 0u, 1u) == NULL);
    CHECK(test, verify_client_rules_control_record(NULL, 3u, 5u) == NULL);
    CHECK(test, verify_client_rules_control_record(records, 65u, 1u) == NULL);
}

static void t_verify_client_rules_landmark_cursor_of(ctest_t *test) {
    CHECK_EQ_U64(test, verify_client_rules_landmark_cursor_of(0u), 1);
    CHECK_EQ_U64(test, verify_client_rules_landmark_cursor_of(3u), 4);
    CHECK_EQ_U64(test, verify_client_rules_landmark_cursor_of(7u), 0);
    CHECK_EQ_U64(test, verify_client_rules_landmark_cursor_of(8u), 1);
}

static void verify_client_rules_test_playbook(work_playbook_loaded *event, work_step *steps, uint16_t count) {
    memset(event, 0, sizeof *event);
    memset(steps, 0, sizeof *steps * count);
    event->step_count = count;
    event->gate_step = 0u;
}

static void t_verify_client_rules_landmark_scan_playbook(ctest_t *test) {
    work_playbook_loaded event;
    work_step steps[2];
    ev_bytes tail;
    verify_client_rules_landmark_scan scan;
    verify_client_rules_test_playbook(&event, steps, 2u);
    tail = (ev_bytes){.bytes = (const unsigned char *)steps, .len = 2u * 120u, .reserved = 0u};
    scan = verify_client_rules_landmark_scan_playbook(&event, tail);
    CHECK_EQ_U64(test, scan.valid, 1);
    CHECK_EQ_U64(test, scan.has_step, 0);
    steps[1].question_code = WORK_QID_SESSION_ALIVE;
    scan = verify_client_rules_landmark_scan_playbook(&event, tail);
    CHECK_EQ_U64(test, scan.valid, 1);
    CHECK_EQ_U64(test, scan.has_step, 1);
    CHECK_EQ_U64(test, scan.step_index, 1);
    steps[0].flags = WORK_STEP_FLAG_LANDMARK;
    scan = verify_client_rules_landmark_scan_playbook(&event, tail);
    CHECK_EQ_U64(test, scan.step_index, 0);
}

static void t_verify_client_rules_landmark_scan_playbook_refuses(ctest_t *test) {
    work_playbook_loaded event;
    work_step steps[2];
    ev_bytes tail;
    verify_client_rules_landmark_scan scan = verify_client_rules_landmark_scan_playbook(NULL, (ev_bytes){0});
    CHECK_EQ_U64(test, scan.valid, 0);
    verify_client_rules_test_playbook(&event, steps, 2u);
    tail = (ev_bytes){.bytes = (const unsigned char *)steps, .len = 2u * 120u, .reserved = 0u};
    event.gate_step = 2u;
    CHECK_EQ_U64(test, verify_client_rules_landmark_scan_playbook(&event, tail).valid, 0);
    event.gate_step = 1u;
    tail.len = 239u;
    CHECK_EQ_U64(test, verify_client_rules_landmark_scan_playbook(&event, tail).valid, 0);
    tail.len = 240u;
    tail.bytes = NULL;
    CHECK_EQ_U64(test, verify_client_rules_landmark_scan_playbook(&event, tail).valid, 0);
    event.step_count = 0u;
    tail.bytes = (const unsigned char *)steps;
    CHECK_EQ_U64(test, verify_client_rules_landmark_scan_playbook(&event, tail).valid, 0);
    event.step_count = 65u;
    CHECK_EQ_U64(test, verify_client_rules_landmark_scan_playbook(&event, tail).valid, 0);
}

static void t_verify_client_rules_landmark_wanted_ok(ctest_t *test) {
    work_guest_landmark_wanted event = {0};
    event.check_id = 1u;
    event.site_id = 2u;
    CHECK(test, !verify_client_rules_landmark_wanted_ok(NULL));
    CHECK(test, verify_client_rules_landmark_wanted_ok(&event));
    event.check_id = 0u;
    CHECK(test, !verify_client_rules_landmark_wanted_ok(&event));
    event.check_id = 1u;
    event.site_id = 0u;
    CHECK(test, !verify_client_rules_landmark_wanted_ok(&event));
    event.site_id = 2u;
    event.reserved[1] = 1u;
    CHECK(test, !verify_client_rules_landmark_wanted_ok(&event));
}

static void t_verify_client_rules_landmark_match_args(ctest_t *test) {
    work_verify_asked event = {0};
    uint16_t screen_step = 0u;
    uint16_t position = 0u;
    CHECK(test, verify_client_rules_landmark_match_args(true, &event, &screen_step, &position));
    CHECK(test, !verify_client_rules_landmark_match_args(false, &event, &screen_step, &position));
    CHECK(test, !verify_client_rules_landmark_match_args(true, NULL, &screen_step, &position));
    CHECK(test, !verify_client_rules_landmark_match_args(true, &event, NULL, &position));
    CHECK(test, !verify_client_rules_landmark_match_args(true, &event, &screen_step, NULL));
}

static void t_verify_client_rules_landmark_request_matches(ctest_t *test) {
    uint8_t request_hash[WORK_HASH_BYTES];
    uint8_t checks_hash[WORK_HASH_BYTES];
    verify_client_rules_test_bytes(request_hash, WORK_HASH_BYTES, 3u);
    verify_client_rules_test_bytes(checks_hash, WORK_HASH_BYTES, 3u);
    CHECK(test, verify_client_rules_landmark_request_matches(1u, 1u, request_hash, checks_hash));
    CHECK(test, !verify_client_rules_landmark_request_matches(0u, 1u, request_hash, checks_hash));
    CHECK(test, !verify_client_rules_landmark_request_matches(1u, 0u, request_hash, checks_hash));
    checks_hash[9] = 4u;
    CHECK(test, !verify_client_rules_landmark_request_matches(1u, 1u, request_hash, checks_hash));
}

CTEST_SUITE("verify_client_rules_checks",
    {"bytes_zero", t_verify_client_rules_bytes_zero},
    {"add_sat", t_verify_client_rules_add_sat},
    {"bump", t_verify_client_rules_bump},
    {"timeout_limit", t_verify_client_rules_timeout_limit},
    {"tick_delta", t_verify_client_rules_tick_delta},
    {"tick_expires", t_verify_client_rules_tick_expires},
    {"asked_ok", t_verify_client_rules_asked_ok},
    {"preview_ok", t_verify_client_rules_preview_ok},
    {"screen_payload_ok", t_verify_client_rules_screen_payload_ok},
    {"asked_fields_ok", t_verify_client_rules_asked_fields_ok},
    {"done_ok", t_verify_client_rules_done_ok},
    {"run_started_ok", t_verify_client_rules_run_started_ok},
    {"request_next", t_verify_client_rules_request_next},
    {"frame_bytes_match", t_verify_client_rules_frame_bytes_match},
    {"pending_screen_step", t_verify_client_rules_pending_screen_step},
    {"control_candidate_steps_ok", t_verify_client_rules_control_candidate_steps_ok},
    {"control_replied", t_verify_client_rules_control_replied},
    {"control_wanted", t_verify_client_rules_control_wanted},
    {"control_u16", t_verify_client_rules_control_u16},
    {"control_record", t_verify_client_rules_control_record},
    {"landmark_cursor_of", t_verify_client_rules_landmark_cursor_of},
    {"landmark_scan_playbook", t_verify_client_rules_landmark_scan_playbook},
    {"landmark_scan_playbook_refuses", t_verify_client_rules_landmark_scan_playbook_refuses},
    {"landmark_wanted_ok", t_verify_client_rules_landmark_wanted_ok},
    {"landmark_match_args", t_verify_client_rules_landmark_match_args},
    {"landmark_request_matches", t_verify_client_rules_landmark_request_matches})
