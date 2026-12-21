#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

static void t_work_catalog_pins_kinds_and_limits(ctest_t *test) {
    CHECK_EQ_STR(test, work_catalog.name, "desk.work");
    CHECK_EQ_U64(test, work_catalog.scope, 2);
    CHECK_EQ_U64(test, work_catalog.entry_count, 84);
    CHECK_EQ_U64(test, WORK_PLAYBOOK_LOADED, 8192);
    CHECK_EQ_U64(test, WORK_RUN_WANTED, 8193);
    CHECK_EQ_U64(test, WORK_RUN_STARTED, 8194);
    CHECK_EQ_U64(test, WORK_STEP_STARTED, 8195);
    CHECK_EQ_U64(test, WORK_STEP_ENDED, 8196);
    CHECK_EQ_U64(test, WORK_VERIFY_ASKED, 8197);
    CHECK_EQ_U64(test, WORK_VERIFY_ANSWERED, 8198);
    CHECK_EQ_U64(test, WORK_GATE_OPENED, 8199);
    CHECK_EQ_U64(test, WORK_GATE_REFUSED, 8200);
    CHECK_EQ_U64(test, WORK_RUN_ENDED, 8201);
    CHECK_EQ_U64(test, WORK_REJECTED, 8202);
    CHECK_EQ_U64(test, WORK_TICK, 8203);
    CHECK_EQ_U64(test, WORK_STEPS_MAX, 64);
    CHECK_EQ_U64(test, WORK_STEP_INDEX_MAX, 63);
    CHECK_EQ_U64(test, WORK_NAME_BYTES, 32);
    CHECK_EQ_U64(test, WORK_STEP_BYTES, 120);
    CHECK_EQ_U64(test, WORK_PLAYBOOK_TAIL_MAX, 7680);
}

static void t_work_catalog_pins_stop_reasons_and_enums(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STOP_NONE, 0);
    CHECK_EQ_U64(test, WORK_STOP_LANDMARK_FAILED, 1);
    CHECK_EQ_U64(test, WORK_STOP_UNEXPECTED_SCREEN, 2);
    CHECK_EQ_U64(test, WORK_STOP_PREVIEW_DIFFERS, 3);
    CHECK_EQ_U64(test, WORK_STOP_CAP_REACHED, 4);
    CHECK_EQ_U64(test, WORK_STOP_PERSON_AT_CONSOLE, 5);
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_UNAVAILABLE, 6);
    CHECK_EQ_U64(test, WORK_STOP_SUBMIT_GATE_CLOSED, 7);
    CHECK_EQ_U64(test, WORK_STOP_MONITOR_DOWN, 8);
    CHECK_EQ_U64(test, WORK_STOP_VM_GONE, 9);
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_REFUSED, 10);
    CHECK_EQ_U64(test, WORK_STOP_MAX, 10);
    CHECK_EQ_U64(test, WORK_RESULT_NONE, 0);
    CHECK_EQ_U64(test, WORK_RESULT_DONE, 1);
    CHECK_EQ_U64(test, WORK_RESULT_STOPPED, 2);
    CHECK_EQ_U64(test, WORK_RESULT_UNKNOWN, 3);
    CHECK_EQ_U64(test, WORK_RESULT_WAITS_PERSON, 4);
    CHECK_EQ_U64(test, WORK_NEXT_NONE, 0);
    CHECK_EQ_U64(test, WORK_NEXT_READBACK, 1);
    CHECK_EQ_U64(test, WORK_NEXT_PERSON, 2);
    CHECK_EQ_U64(test, WORK_RUN_FLAG_DRY_RUN, 1);
    CHECK_EQ_U64(test, WORK_RUN_FLAG_PREPARE_ONLY, 2);
    CHECK_EQ_U64(test, WORK_REJECT_BUSY, 1);
    CHECK_EQ_U64(test, WORK_REJECT_MAX, 9);
}

static void t_work_catalog_pins_step_and_verify_enums(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STEP_MOVE, 1);
    CHECK_EQ_U64(test, WORK_STEP_CLICK, 2);
    CHECK_EQ_U64(test, WORK_STEP_TYPE, 3);
    CHECK_EQ_U64(test, WORK_STEP_UPLOAD, 4);
    CHECK_EQ_U64(test, WORK_STEP_KEY, 5);
    CHECK_EQ_U64(test, WORK_STEP_WAIT, 6);
    CHECK_EQ_U64(test, WORK_PHASE_ACT, 1);
    CHECK_EQ_U64(test, WORK_PHASE_CAPTURE, 2);
    CHECK_EQ_U64(test, WORK_PHASE_CHECK, 3);
    CHECK_EQ_U64(test, WORK_QID_SESSION_ALIVE, 1);
    CHECK_EQ_U64(test, WORK_QID_NO_BLOCKER, 2);
    CHECK_EQ_U64(test, WORK_QID_SCREEN_MATCHES, 3);
    CHECK_EQ_U64(test, WORK_QID_LOCATE_CONTROL, 4);
    CHECK_EQ_U64(test, WORK_QID_PREVIEW_MATCHES, 5);
    CHECK_EQ_U64(test, WORK_QID_SUBMIT_READY, 6);
    CHECK_EQ_U64(test, WORK_QID_READBACK_OUTCOME, 7);
    CHECK_EQ_U64(test, WORK_QID_CHOOSE_NEXT_STEP, 8);
    CHECK_EQ_U64(test, WORK_VERIFY_YES, 1);
    CHECK_EQ_U64(test, WORK_VERIFY_NO, 2);
    CHECK_EQ_U64(test, WORK_VERIFY_POINT, 3);
    CHECK_EQ_U64(test, WORK_VERIFY_PRESENT, 4);
    CHECK_EQ_U64(test, WORK_VERIFY_ABSENT, 5);
    CHECK_EQ_U64(test, WORK_VERIFY_AMBIGUOUS, 6);
    CHECK_EQ_U64(test, WORK_VERIFY_UNAVAILABLE, 7);
    CHECK_EQ_U64(test, WORK_VERIFY_BAD_REPLY, 8);
    CHECK_EQ_U64(test, WORK_VERIFY_REFUSED, 9);
    CHECK_EQ_U64(test, WORK_VERIFY_MAX, 9);
}

static void t_work_catalog_pins_sizes_and_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_step), 120);
    CHECK_EQ_U64(test, offsetof(work_step, target), 24);
    CHECK_EQ_U64(test, offsetof(work_step, text_ref), 56);
    CHECK_EQ_U64(test, offsetof(work_step, landmark), 88);
    CHECK_EQ_U64(test, sizeof(work_playbook_loaded), 48);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, step_count), 40);
    CHECK_EQ_U64(test, sizeof(work_run_wanted), 104);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, playbook_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, content_hash), 64);
    CHECK_EQ_U64(test, sizeof(work_run_started), 112);
    CHECK_EQ_U64(test, offsetof(work_run_started, run_id), 96);
    CHECK_EQ_U64(test, sizeof(work_step_started), 16);
    CHECK_EQ_U64(test, sizeof(work_step_ended), 16);
    CHECK_EQ_U64(test, sizeof(work_verify_asked), 48);
    CHECK_EQ_U64(test, sizeof(work_verify_answered), 48);
    CHECK_EQ_U64(test, sizeof(work_gate_opened), 40);
    CHECK_EQ_U64(test, sizeof(work_gate_refused), 40);
    CHECK_EQ_U64(test, sizeof(work_run_ended), 48);
    CHECK_EQ_U64(test, offsetof(work_run_ended, result), 38);
    CHECK_EQ_U64(test, offsetof(work_run_ended, stop_reason), 39);
    CHECK_EQ_U64(test, offsetof(work_run_ended, next_action), 40);
    CHECK_EQ_U64(test, sizeof(work_rejected), 16);
    CHECK_EQ_U64(test, sizeof(work_tick), 8);
}

static void t_work_playbook_tail_bounds(ctest_t *test) {
    static unsigned char payload[48 + 65 * 120];
    work_playbook_loaded header = {.step_count = 64};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &header, sizeof header);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_loaded_entry, payload, 48 + 64 * 120), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&work_playbook_loaded_entry, payload, 48 + 64 * 120), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_loaded_entry, payload, 48 + 63 * 120), EVCAT_TAIL_MISMATCH);
    header.step_count = 65;
    memcpy(payload, &header, sizeof header);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_loaded_entry, payload, 48 + 65 * 120), EVCAT_LONG);
    header.step_count = 0;
    memcpy(payload, &header, sizeof header);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_loaded_entry, payload, 48), EVCAT_VALID);
}

static void t_work_output_ranges_checked(ctest_t *test) {
    work_run_ended ended = {.last_step = 63, .result = 4, .stop_reason = 9, .next_action = 2};
    work_step_started started = {.step_index = 63, .step_kind = 6, .phase = 3};
    work_rejected rejected = {.reason = 9};
    unsigned char raw_ended[48];
    unsigned char raw_started[16];
    unsigned char raw_rejected[16];
    memcpy(raw_ended, &ended, sizeof ended);
    memcpy(raw_started, &started, sizeof started);
    memcpy(raw_rejected, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&work_run_ended_entry, raw_ended, 48), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&work_step_started_entry, raw_started, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&work_rejected_entry, raw_rejected, 16), EVCAT_VALID);
    ended.stop_reason = 11;
    started.step_kind = 7;
    rejected.reason = 10;
    memcpy(raw_ended, &ended, sizeof ended);
    memcpy(raw_started, &started, sizeof started);
    memcpy(raw_rejected, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&work_run_ended_entry, raw_ended, 48), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&work_step_started_entry, raw_started, 16), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&work_rejected_entry, raw_rejected, 16), EVCAT_OUT_OF_RANGE);
}

static void t_work_reserved_bytes_must_be_zero(ctest_t *test) {
    unsigned char raw_tick[8];
    memset(raw_tick, 0, sizeof raw_tick);
    CHECK_EQ_I64(test, evcat_layout(&work_tick_entry, raw_tick, 8), EVCAT_VALID);
    raw_tick[7] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_tick_entry, raw_tick, 8), EVCAT_NOT_ZERO);
}

static void t_work_verify_entries_pin_kinds_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_TYPED_CONTENT, 8204);
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS, 8205);
    CHECK_EQ_U64(test, WORK_PREVIEW_ASKED, 8206);
    CHECK_EQ_U64(test, WORK_PREVIEW_ENDED, 8207);
    CHECK_EQ_U64(test, WORK_GATE_RESULT, 8208);
    CHECK_EQ_U64(test, WORK_READBACK_LOADED, 8209);
    CHECK_EQ_U64(test, WORK_READBACK_STARTED, 8210);
    CHECK_EQ_U64(test, WORK_READBACK_ADDRESS, 8211);
    CHECK_EQ_U64(test, WORK_READBACK_ENDED, 8212);
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_READBACK_STEPS_MAX, 16);
    CHECK_EQ_U64(test, WORK_READBACK_URL_MAX, 512);
    CHECK_EQ_U64(test, WORK_READBACK_TRIES_DEFAULT, 3);
    CHECK_EQ_U64(test, WORK_READBACK_SPACING_DEFAULT, 60);
}

static void t_work_verify_entries_pin_sizes_and_fields(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_typed_content), 40);
    CHECK_EQ_U64(test, sizeof(work_field_ref), 40);
    CHECK_EQ_U64(test, sizeof(work_preview_fields), 48);
    CHECK_EQ_U64(test, sizeof(work_preview_asked), 80);
    CHECK_EQ_U64(test, sizeof(work_preview_ended), 48);
    CHECK_EQ_U64(test, sizeof(work_gate_result), 80);
    CHECK_EQ_U64(test, sizeof(work_readback_loaded), 48);
    CHECK_EQ_U64(test, sizeof(work_readback_started), 48);
    CHECK_EQ_U64(test, sizeof(work_readback_address), 16);
    CHECK_EQ_U64(test, sizeof(work_readback_ended), 80);
    CHECK_EQ_U64(test, WORK_FIELD_TITLE, 1);
    CHECK_EQ_U64(test, WORK_FIELD_BODY_TEXT, 3);
    CHECK_EQ_U64(test, WORK_FIELD_EVENT_DATE, 4);
    CHECK_EQ_U64(test, WORK_FIELD_EVENT_TIME, 5);
    CHECK_EQ_U64(test, WORK_FIELD_IMAGE_COUNT, 10);
}

static void t_work_evidence_entries_pin_kinds_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STEP_CLASSES_SET, 8213);
    CHECK_EQ_U64(test, WORK_RETENTION_SET, 8214);
    CHECK_EQ_U64(test, WORK_FRAME_REMOVED, 8215);
    CHECK_EQ_U64(test, WORK_VERIFY_USAGE, 8216);
    CHECK_EQ_U64(test, WORK_ENTRIES, 84);
    CHECK_EQ_U64(test, WORK_RETENTION_KEEP, 1);
    CHECK_EQ_U64(test, WORK_RETENTION_SHORT, 2);
    CHECK_EQ_U64(test, WORK_SHORT_SPAN_DEFAULT_S, 86400);
    CHECK_EQ_U64(test, WORK_SHORT_SPAN_MIN_S, 3600);
    CHECK_EQ_U64(test, WORK_SHORT_SPAN_MAX_S, 2592000);
    CHECK_EQ_U64(test, WORK_KEEP_SPAN_DEFAULT_S, 7776000);
    CHECK_EQ_U64(test, WORK_KEEP_SPAN_MIN_S, 604800);
    CHECK_EQ_U64(test, WORK_KEEP_SPAN_MAX_S, 63072000);
}

static void t_work_evidence_entries_pin_sizes_and_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_step_class), 1);
    CHECK_EQ_U64(test, sizeof(work_step_classes_set), 40);
    CHECK_EQ_U64(test, offsetof(work_step_classes_set, step_count), 32);
    CHECK_EQ_U64(test, sizeof(work_retention_set), 16);
    CHECK_EQ_U64(test, offsetof(work_retention_set, keep_span_s), 4);
    CHECK_EQ_U64(test, sizeof(work_frame_removed), 56);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, removed_time_us), 32);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, run_id), 40);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, step_index), 44);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, retention_class), 46);
    CHECK_EQ_U64(test, sizeof(work_verify_usage), 48);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, tokens_in), 36);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, tokens_out), 40);
}

static void t_work_site_rest_entries_pin_kinds_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_SITE_REST_SET, 8217);
    CHECK_EQ_U64(test, WORK_SITE_HOURS_SET, 8218);
    CHECK_EQ_U64(test, WORK_SITE_CLEARED, 8219);
    CHECK_EQ_U64(test, WORK_SITE_CLEAR_REFUSED, 8220);
    CHECK_EQ_U64(test, WORK_PERSON_NEEDED, 8221);
    CHECK_EQ_U64(test, WORK_SITE_START_REFUSED, 8222);
    CHECK_EQ_U64(test, WORK_WARN_REST_DEFAULT_S, 86400);
    CHECK_EQ_U64(test, WORK_WARN_REST_MIN_S, 3600);
    CHECK_EQ_U64(test, WORK_WARN_REST_MAX_S, 2592000);
    CHECK_EQ_U64(test, WORK_OTHER_REST_DEFAULT_S, 0);
    CHECK_EQ_U64(test, WORK_OTHER_REST_MAX_S, 2592000);
    CHECK_EQ_U64(test, WORK_RUN_GAP_DEFAULT_S, 1800);
    CHECK_EQ_U64(test, WORK_RUN_GAP_MAX_S, 86400);
    CHECK_EQ_U64(test, WORK_UTC_MIN_MAX, 1439);
    CHECK_EQ_U64(test, WORK_START_ALLOWED, 0);
    CHECK_EQ_U64(test, WORK_START_WAITS_PERSON, 1);
    CHECK_EQ_U64(test, WORK_START_RESTING, 2);
    CHECK_EQ_U64(test, WORK_START_OUTSIDE_HOURS, 3);
    CHECK_EQ_U64(test, WORK_START_TOO_SOON, 4);
    CHECK_EQ_U64(test, WORK_START_OTHER_ACTIVE, 5);
    CHECK_EQ_U64(test, WORK_START_DISABLED, 6);
    CHECK_EQ_U64(test, WORK_START_REFUSE_MAX, 6);
    CHECK_EQ_U64(test, WORK_WARN_REST_WINDOW_S, 604800);
    CHECK_EQ_U64(test, WORK_REST_CAP_MINUTES, 43200);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_UNKNOWN_SITE, 1);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_NOTHING_OPEN, 2);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_BAD_PERSON, 3);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_BAD_REASON, 4);
}

static void t_work_site_rest_entries_pin_sizes_and_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_site_rest_set), 24);
    CHECK_EQ_U64(test, offsetof(work_site_rest_set, other_rest_s), 4);
    CHECK_EQ_U64(test, offsetof(work_site_rest_set, run_gap_s), 8);
    CHECK_EQ_U64(test, sizeof(work_site_hours_set), 16);
    CHECK_EQ_U64(test, offsetof(work_site_hours_set, end_min_utc), 2);
    CHECK_EQ_U64(test, offsetof(work_site_hours_set, enabled), 4);
    CHECK_EQ_U64(test, sizeof(work_site_cleared), 48);
    CHECK_EQ_U64(test, offsetof(work_site_cleared, cleared_time_us), 32);
    CHECK_EQ_U64(test, offsetof(work_site_cleared, person_id), 40);
    CHECK_EQ_U64(test, offsetof(work_site_cleared, stop_reason), 44);
    CHECK_EQ_U64(test, sizeof(work_site_clear_refused), 48);
    CHECK_EQ_U64(test, offsetof(work_site_clear_refused, person_id), 32);
    CHECK_EQ_U64(test, offsetof(work_site_clear_refused, reason), 36);
    CHECK_EQ_U64(test, sizeof(work_person_needed), 48);
    CHECK_EQ_U64(test, offsetof(work_person_needed, rest_until_us), 32);
    CHECK_EQ_U64(test, offsetof(work_person_needed, run_id), 40);
    CHECK_EQ_U64(test, offsetof(work_person_needed, stop_reason), 44);
    CHECK_EQ_U64(test, sizeof(work_site_start_refused), 56);
    CHECK_EQ_U64(test, offsetof(work_site_start_refused, until_us), 32);
    CHECK_EQ_U64(test, offsetof(work_site_start_refused, run_id), 40);
    CHECK_EQ_U64(test, offsetof(work_site_start_refused, reason), 44);
    CHECK_EQ_U64(test, offsetof(work_site_start_refused, stop_reason), 45);
}

static void t_work_bridge_entries_pin_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_GUEST_CLICK_WANTED, 8223);
    CHECK_EQ_U64(test, WORK_GUEST_TYPE_WANTED, 8224);
    CHECK_EQ_U64(test, WORK_GUEST_KEY_WANTED, 8225);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_WANTED, 8226);
    CHECK_EQ_U64(test, WORK_GUEST_INPUT_REFUSED, 8227);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_FRAME, 8228);
    CHECK_EQ_U64(test, WORK_GUEST_SCREEN_REFUSED, 8229);
    CHECK_EQ_U64(test, WORK_GUEST_CONSOLE_LOCKED, 8230);
    CHECK_EQ_U64(test, sizeof(work_guest_click_wanted), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_type_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_key_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_wanted), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_input_refused), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_frame), 64);
    CHECK_EQ_U64(test, sizeof(work_guest_screen_refused), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_console_locked), 8);
    CHECK_EQ_I64(test, work_catalog.entries[31]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[38]->border, EV_EXTERNAL);
}

static void t_work_seams_entries_pin_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_SITE_START_ALLOWED, 8231);
    CHECK_EQ_U64(test, WORK_TYPED_FIELDS, 8232);
    CHECK_EQ_U64(test, WORK_RUN_STOP_DETAIL, 8233);
    CHECK_EQ_U64(test, WORK_VERIFY_REPLIED, 8234);
    CHECK_EQ_U64(test, WORK_QKIND_STEP, 1);
    CHECK_EQ_U64(test, WORK_QKIND_PREVIEW, 2);
    CHECK_EQ_U64(test, WORK_QKIND_READBACK, 3);
    CHECK_EQ_U64(test, WORK_TYPED_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, sizeof(work_site_start_allowed), 104);
    CHECK_EQ_U64(test, sizeof(work_typed_field), 40);
    CHECK_EQ_U64(test, sizeof(work_typed_fields), 48);
    CHECK_EQ_U64(test, sizeof(work_run_stop_detail), 16);
    CHECK_EQ_U64(test, sizeof(work_verify_replied), 48);
    CHECK_EQ_U64(test, offsetof(work_verify_replied, question_kind), 44);
    CHECK_EQ_U64(test, offsetof(work_run_stop_detail, detail), 6);
    CHECK_EQ_I64(test, work_catalog.entries[39]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[40]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[41]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[42]->border, EV_EXTERNAL);
}

static void t_work_club_entries_pin_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, work_catalog.library_count, 4);
    CHECK_EQ_U64(test, WORK_CLOCK_TICK, 8235);
    CHECK_EQ_U64(test, WORK_CLOCK_WAKE, 8236);
    CHECK_EQ_U64(test, WORK_IO_BLOB_STORED, 8237);
    CHECK_EQ_U64(test, WORK_OUTCALL_WANT, 8238);
    CHECK_EQ_U64(test, WORK_OUTCALL_GO, 8239);
    CHECK_EQ_U64(test, WORK_OUTCALL_RESULT, 8240);
    CHECK_EQ_U64(test, WORK_OUTCALL_DONE, 8241);
    CHECK_EQ_U64(test, WORK_OUTCALL_REQUEST, 8242);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED, 8243);
    CHECK_EQ_U64(test, WORK_READBACK_WAIT_SET, 8244);
    CHECK_EQ_U64(test, WORK_RUN_STOP_WANTED, 8245);
    CHECK_EQ_U64(test, WORK_CLUB_CONFIG_SET, 8246);
    CHECK_EQ_U64(test, WORK_CLUB_JOB_CLAIMED, 8247);
    CHECK_EQ_U64(test, WORK_CLUB_REPORT_QUEUED, 8248);
    CHECK_EQ_U64(test, WORK_CLUB_REPORT_DONE, 8249);
    CHECK_EQ_U64(test, WORK_CLUB_CLAIM_DONE, 8250);
    CHECK_EQ_U64(test, sizeof(work_readback_wait_set), 8);
    CHECK_EQ_U64(test, sizeof(work_run_stop_wanted), 48);
    CHECK_EQ_U64(test, sizeof(work_club_config_set), 24);
    CHECK_EQ_U64(test, sizeof(work_club_image_ref), 40);
    CHECK_EQ_U64(test, sizeof(work_club_job_claimed), 152);
    CHECK_EQ_U64(test, sizeof(work_club_report_queued), 56);
    CHECK_EQ_U64(test, sizeof(work_club_report_done), 48);
    CHECK_EQ_U64(test, sizeof(work_club_claim_done), 16);
}

static void t_work_club_entries_pin_limits_and_borders(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_READBACK_WAIT_DEFAULT_TICKS, 600);
    CHECK_EQ_U64(test, WORK_READBACK_WAIT_MIN_TICKS, 1);
    CHECK_EQ_U64(test, WORK_READBACK_WAIT_MAX_TICKS, 86400);
    CHECK_EQ_U64(test, WORK_CLUB_BACKOFF_BASE_DEFAULT_S, 5);
    CHECK_EQ_U64(test, WORK_CLUB_BACKOFF_MAX_DEFAULT_S, 300);
    CHECK_EQ_U64(test, WORK_CLUB_IMAGES_MAX, 4);
    CHECK_EQ_U64(test, WORK_CLUB_EVIDENCE_MAX, 8);
    CHECK_EQ_U64(test, WORK_CLUB_TEXT_MAX, 8192);
    CHECK_EQ_U64(test, WORK_CLUB_URL_MAX, 512);
    CHECK_EQ_I64(test, work_catalog.entries[52]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[53]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[54]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[55]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[56]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[57]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[58]->border, EV_EXTERNAL);
}

static void t_work_move_wanted_entry_and_layout(ctest_t *test) {
    unsigned char raw_move[16];
    work_guest_move_wanted move = {.pos_x = 320, .pos_y = 240, .site_id = 4};
    CHECK_EQ_U64(test, WORK_GUEST_MOVE_WANTED, 8251);
    CHECK_EQ_U64(test, sizeof(work_guest_move_wanted), 16);
    CHECK_EQ_U64(test, offsetof(work_guest_move_wanted, pos_y), 4);
    CHECK_EQ_U64(test, offsetof(work_guest_move_wanted, site_id), 8);
    CHECK_EQ_U64(test, offsetof(work_guest_move_wanted, reserved), 10);
    CHECK_EQ_I64(test, work_catalog.entries[59]->border, EV_EXTERNAL);
    memcpy(raw_move, &move, sizeof move);
    CHECK_EQ_I64(test, evcat_layout(&work_guest_move_wanted_entry, raw_move, 16), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&work_guest_move_wanted_entry, raw_move, 16), EVCAT_VALID);
    raw_move[15] = 1;
    CHECK_EQ_I64(test, evcat_layout(&work_guest_move_wanted_entry, raw_move, 16), EVCAT_NOT_ZERO);
}

static void t_work_life_and_timeout_entries_and_limits(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_GUEST_INPUT_DONE, 8252);
    CHECK_EQ_U64(test, WORK_GUEST_MONITOR_DOWN, 8253);
    CHECK_EQ_U64(test, WORK_GUEST_VM_EVENT, 8254);
    CHECK_EQ_U64(test, WORK_VERIFY_TIMEOUT_SET, 8255);
    CHECK_EQ_U64(test, WORK_VERIFY_TIMEOUT_DEFAULT_TICKS, 5);
    CHECK_EQ_U64(test, WORK_VERIFY_TIMEOUT_MIN_TICKS, 1);
    CHECK_EQ_U64(test, WORK_VERIFY_TIMEOUT_MAX_TICKS, 60);
    CHECK_EQ_U64(test, sizeof(work_guest_input_done), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_monitor_down), 16);
    CHECK_EQ_U64(test, sizeof(work_guest_vm_event), 16);
    CHECK_EQ_U64(test, sizeof(work_verify_timeout_set), 8);
    CHECK_EQ_I64(test, work_catalog.entries[60]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[61]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[62]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[63]->border, EV_EXTERNAL);
}

static void t_work_content_entries_pin_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_CLUB_JOB_CONTENT, 8256);
    CHECK_EQ_U64(test, WORK_CLUB_FAIL_DETAIL, 8257);
    CHECK_EQ_U64(test, WORK_CONTENT_FAILED, 8258);
    CHECK_EQ_U64(test, WORK_CONTENT_BOUND, 8259);
    CHECK_EQ_U64(test, WORK_MEDIA_STAGE_WANTED, 8260);
    CHECK_EQ_U64(test, WORK_MEDIA_STAGED, 8261);
    CHECK_EQ_U64(test, WORK_MEDIA_DIR_SET, 8262);
    CHECK_EQ_U64(test, WORK_GUEST_BLOB_TYPE_WANTED, 8263);
    CHECK_EQ_U64(test, sizeof(work_club_job_content), 152);
    CHECK_EQ_U64(test, sizeof(work_club_fail_detail), 40);
    CHECK_EQ_U64(test, sizeof(work_content_failed), 48);
    CHECK_EQ_U64(test, sizeof(work_content_field), 56);
    CHECK_EQ_U64(test, sizeof(work_content_bound), 240);
    CHECK_EQ_U64(test, sizeof(work_media_stage_wanted), 48);
    CHECK_EQ_U64(test, sizeof(work_media_staged), 48);
    CHECK_EQ_U64(test, sizeof(work_media_dir_set), 8);
    CHECK_EQ_U64(test, sizeof(work_guest_blob_type_wanted), 48);
    CHECK_EQ_I64(test, work_catalog.entries[64]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[65]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[66]->border, EV_INTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[67]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[68]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[69]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[70]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[71]->border, EV_EXTERNAL);
}

static void t_work_site_control_entries_pin_kinds_and_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_SITE_ENABLED_SET, 8265);
    CHECK_EQ_U64(test, WORK_SITE_RESTED, 8266);
    CHECK_EQ_U64(test, WORK_SITE_ENABLED_SET_BYTES, 48);
    CHECK_EQ_U64(test, WORK_SITE_RESTED_BYTES, 56);
    CHECK_EQ_U64(test, sizeof(work_site_enabled_set), 48);
    CHECK_EQ_U64(test, offsetof(work_site_enabled_set, changed_time_us), 32);
    CHECK_EQ_U64(test, offsetof(work_site_enabled_set, person_id), 40);
    CHECK_EQ_U64(test, offsetof(work_site_enabled_set, enabled), 44);
    CHECK_EQ_U64(test, offsetof(work_site_enabled_set, reserved), 45);
    CHECK_EQ_U64(test, sizeof(work_site_rested), 56);
    CHECK_EQ_U64(test, offsetof(work_site_rested, rest_until_us), 32);
    CHECK_EQ_U64(test, offsetof(work_site_rested, requested_time_us), 40);
    CHECK_EQ_U64(test, offsetof(work_site_rested, person_id), 48);
    CHECK_EQ_U64(test, offsetof(work_site_rested, reserved), 52);
    CHECK_EQ_I64(test, work_catalog.entries[73]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[74]->border, EV_EXTERNAL);
}

static void t_work_keys_entries_pin_kinds_and_sizes(ctest_t *test) {
    static unsigned char raw_mods[40 + 65];
    work_playbook_mods_set hdr = {.step_count = 64};
    memset(raw_mods, 0, sizeof raw_mods);
    memcpy(raw_mods, &hdr, sizeof hdr);
    CHECK_EQ_U64(test, WORK_PLAYBOOK_MODS_SET, 8264);
    CHECK_EQ_U64(test, sizeof(work_step_mod), 1);
    CHECK_EQ_U64(test, sizeof(work_playbook_mods_set), 40);
    CHECK_EQ_U64(test, offsetof(work_playbook_mods_set, step_count), 32);
    CHECK_EQ_U64(test, offsetof(work_playbook_mods_set, reserved), 34);
    CHECK_EQ_U64(test, WORK_STEP_MODS_TAIL_MAX, 64);
    CHECK_EQ_U64(test, WORK_STEP_MOD_MASK, 15);
    CHECK_EQ_I64(test, work_catalog.entries[72]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_mods_set_entry, raw_mods, 40 + 64), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&work_playbook_mods_set_entry, raw_mods, 40 + 64), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&work_playbook_mods_set_entry, raw_mods, 40 + 63), EVCAT_TAIL_MISMATCH);
    hdr.step_count = 0;
    memcpy(raw_mods, &hdr, sizeof hdr);
    CHECK_EQ_I64(test, evcat_values(&work_playbook_mods_set_entry, raw_mods, 40), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("work_catalog",
            {"work_catalog_pins_kinds_and_limits", t_work_catalog_pins_kinds_and_limits},
            {"work_catalog_pins_stop_reasons_and_enums", t_work_catalog_pins_stop_reasons_and_enums},
            {"work_catalog_pins_step_and_verify_enums", t_work_catalog_pins_step_and_verify_enums},
            {"work_catalog_pins_sizes_and_offsets", t_work_catalog_pins_sizes_and_offsets},
            {"work_playbook_tail_bounds", t_work_playbook_tail_bounds},
            {"work_output_ranges_checked", t_work_output_ranges_checked},
            {"work_reserved_bytes_must_be_zero", t_work_reserved_bytes_must_be_zero},
            {"work_verify_entries_pin_kinds_and_limits", t_work_verify_entries_pin_kinds_and_limits},
            {"work_verify_entries_pin_sizes_and_fields", t_work_verify_entries_pin_sizes_and_fields},
            {"work_evidence_entries_pin_kinds_and_limits", t_work_evidence_entries_pin_kinds_and_limits},
            {"work_evidence_entries_pin_sizes_and_offsets", t_work_evidence_entries_pin_sizes_and_offsets},
            {"work_site_rest_entries_pin_kinds_and_limits", t_work_site_rest_entries_pin_kinds_and_limits},
            {"work_site_rest_entries_pin_sizes_and_offsets", t_work_site_rest_entries_pin_sizes_and_offsets},
            {"work_bridge_entries_pin_kinds_and_sizes", t_work_bridge_entries_pin_kinds_and_sizes},
            {"work_seams_entries_pin_kinds_and_sizes", t_work_seams_entries_pin_kinds_and_sizes},
            {"work_club_entries_pin_kinds_and_sizes", t_work_club_entries_pin_kinds_and_sizes},
            {"work_club_entries_pin_limits_and_borders", t_work_club_entries_pin_limits_and_borders},
            {"work_move_wanted_entry_and_layout", t_work_move_wanted_entry_and_layout},
            {"work_life_and_timeout_entries_and_limits", t_work_life_and_timeout_entries_and_limits},
            {"work_content_entries_pin_kinds_and_sizes", t_work_content_entries_pin_kinds_and_sizes},
            {"work_keys_entries_pin_kinds_and_sizes", t_work_keys_entries_pin_kinds_and_sizes},
            {"work_site_control_entries_pin_kinds_and_sizes", t_work_site_control_entries_pin_kinds_and_sizes})
