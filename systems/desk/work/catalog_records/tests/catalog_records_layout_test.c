#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog_records/catalog_records.h"

static void t_catalog_records_pins_run_layout_one(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_step), 120);
    CHECK_EQ_U64(test, offsetof(work_step, pos_x), 0);
    CHECK_EQ_U64(test, offsetof(work_step, pos_y), 4);
    CHECK_EQ_U64(test, offsetof(work_step, cap_ticks), 8);
    CHECK_EQ_U64(test, offsetof(work_step, max_repeats), 12);
    CHECK_EQ_U64(test, offsetof(work_step, key_code), 16);
    CHECK_EQ_U64(test, offsetof(work_step, kind), 18);
    CHECK_EQ_U64(test, offsetof(work_step, flags), 19);
    CHECK_EQ_U64(test, offsetof(work_step, question_code), 20);
    CHECK_EQ_U64(test, offsetof(work_step, reserved), 21);
    CHECK_EQ_U64(test, offsetof(work_step, target), 24);
    CHECK_EQ_U64(test, offsetof(work_step, text_ref), 56);
    CHECK_EQ_U64(test, offsetof(work_step, landmark), 88);
    CHECK_EQ_U64(test, sizeof(work_playbook_loaded), 48);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, wait_budget_ticks), 32);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, step_cap), 36);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, step_count), 40);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, gate_step), 42);
    CHECK_EQ_U64(test, offsetof(work_playbook_loaded, reserved), 44);
    CHECK_EQ_U64(test, sizeof(work_run_wanted), 104);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, playbook_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, content_hash), 64);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, site_id), 96);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, flags), 98);
    CHECK_EQ_U64(test, offsetof(work_run_wanted, reserved), 99);
}

static void t_catalog_records_pins_run_layout_two(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_run_started), 112);
    CHECK_EQ_U64(test, offsetof(work_run_started, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_run_started, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_run_started, playbook_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_run_started, content_hash), 64);
    CHECK_EQ_U64(test, offsetof(work_run_started, run_id), 96);
    CHECK_EQ_U64(test, offsetof(work_run_started, step_count), 100);
    CHECK_EQ_U64(test, offsetof(work_run_started, site_id), 102);
    CHECK_EQ_U64(test, offsetof(work_run_started, flags), 104);
    CHECK_EQ_U64(test, offsetof(work_run_started, reserved), 105);
    CHECK_EQ_U64(test, sizeof(work_step_started), 16);
    CHECK_EQ_U64(test, offsetof(work_step_started, run_id), 0);
    CHECK_EQ_U64(test, offsetof(work_step_started, step_index), 4);
    CHECK_EQ_U64(test, offsetof(work_step_started, step_kind), 6);
    CHECK_EQ_U64(test, offsetof(work_step_started, phase), 7);
    CHECK_EQ_U64(test, offsetof(work_step_started, attempt), 8);
    CHECK_EQ_U64(test, offsetof(work_step_started, reserved), 12);
    CHECK_EQ_U64(test, sizeof(work_step_ended), 16);
    CHECK_EQ_U64(test, offsetof(work_step_ended, run_id), 0);
    CHECK_EQ_U64(test, offsetof(work_step_ended, step_index), 4);
    CHECK_EQ_U64(test, offsetof(work_step_ended, result), 6);
    CHECK_EQ_U64(test, offsetof(work_step_ended, stop_reason), 7);
    CHECK_EQ_U64(test, offsetof(work_step_ended, reserved), 8);
    CHECK_EQ_U64(test, sizeof(work_tick), 8);
    CHECK_EQ_U64(test, offsetof(work_tick, count), 0);
    CHECK_EQ_U64(test, offsetof(work_tick, reserved), 4);
}

static void t_catalog_records_pins_verify_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_verify_asked), 48);
    CHECK_EQ_U64(test, offsetof(work_verify_asked, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_verify_asked, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_verify_asked, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_verify_asked, question_code), 38);
    CHECK_EQ_U64(test, offsetof(work_verify_asked, reserved), 39);
    CHECK_EQ_U64(test, sizeof(work_verify_answered), 48);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, point_x), 38);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, point_y), 40);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, question_code), 42);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, answer_code), 43);
    CHECK_EQ_U64(test, offsetof(work_verify_answered, reserved), 44);
    CHECK_EQ_U64(test, sizeof(work_gate_opened), 40);
    CHECK_EQ_U64(test, offsetof(work_gate_opened, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_gate_opened, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_gate_opened, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_gate_opened, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_gate_opened, reserved), 38);
    CHECK_EQ_U64(test, sizeof(work_gate_refused), 40);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, reason), 38);
    CHECK_EQ_U64(test, offsetof(work_gate_refused, reserved), 39);
}

static void t_catalog_records_pins_run_end_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_run_ended), 48);
    CHECK_EQ_U64(test, offsetof(work_run_ended, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_run_ended, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_run_ended, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_run_ended, last_step), 36);
    CHECK_EQ_U64(test, offsetof(work_run_ended, result), 38);
    CHECK_EQ_U64(test, offsetof(work_run_ended, stop_reason), 39);
    CHECK_EQ_U64(test, offsetof(work_run_ended, next_action), 40);
    CHECK_EQ_U64(test, offsetof(work_run_ended, reserved), 41);
    CHECK_EQ_U64(test, sizeof(work_rejected), 16);
    CHECK_EQ_U64(test, offsetof(work_rejected, run_id), 0);
    CHECK_EQ_U64(test, offsetof(work_rejected, reason), 4);
    CHECK_EQ_U64(test, offsetof(work_rejected, detail), 6);
    CHECK_EQ_U64(test, offsetof(work_rejected, reserved), 8);
    CHECK_EQ_U64(test, sizeof(work_typed_content), 40);
    CHECK_EQ_U64(test, offsetof(work_typed_content, content_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_typed_content, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_typed_content, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_typed_content, reserved), 38);
    CHECK_EQ_U64(test, sizeof(work_field_ref), 40);
    CHECK_EQ_U64(test, offsetof(work_field_ref, field_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_field_ref, field_code), 32);
    CHECK_EQ_U64(test, offsetof(work_field_ref, reserved), 33);
    CHECK_EQ_U64(test, sizeof(work_step_class), 1);
    CHECK_EQ_U64(test, offsetof(work_step_class, retention_class), 0);
}

static void t_catalog_records_pins_preview_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_preview_fields), 48);
    CHECK_EQ_U64(test, offsetof(work_preview_fields, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_preview_fields, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_preview_fields, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_preview_fields, field_count), 38);
    CHECK_EQ_U64(test, offsetof(work_preview_fields, reserved), 40);
    CHECK_EQ_U64(test, sizeof(work_preview_asked), 80);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, field_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, run_id), 64);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, step_index), 68);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, question_code), 70);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, field_code), 71);
    CHECK_EQ_U64(test, offsetof(work_preview_asked, reserved), 72);
    CHECK_EQ_U64(test, sizeof(work_preview_ended), 48);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, step_index), 36);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, passed), 38);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, stop_reason), 39);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, field_code), 40);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, fields_checked), 41);
    CHECK_EQ_U64(test, offsetof(work_preview_ended, reserved), 42);
    CHECK_EQ_U64(test, sizeof(work_retention_set), 16);
    CHECK_EQ_U64(test, offsetof(work_retention_set, short_span_s), 0);
    CHECK_EQ_U64(test, offsetof(work_retention_set, keep_span_s), 4);
    CHECK_EQ_U64(test, offsetof(work_retention_set, reserved), 8);
}

static void t_catalog_records_pins_gate_and_readback_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_gate_result), 80);
    CHECK_EQ_U64(test, offsetof(work_gate_result, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_gate_result, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_gate_result, frame_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_gate_result, run_id), 64);
    CHECK_EQ_U64(test, offsetof(work_gate_result, step_index), 68);
    CHECK_EQ_U64(test, offsetof(work_gate_result, result), 70);
    CHECK_EQ_U64(test, offsetof(work_gate_result, refuse_reason), 71);
    CHECK_EQ_U64(test, offsetof(work_gate_result, next_action), 72);
    CHECK_EQ_U64(test, offsetof(work_gate_result, reserved), 73);
    CHECK_EQ_U64(test, sizeof(work_readback_loaded), 48);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, max_tries), 32);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, spacing_ticks), 34);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, step_count), 36);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, address_step), 38);
    CHECK_EQ_U64(test, offsetof(work_readback_loaded, reserved), 40);
    CHECK_EQ_U64(test, sizeof(work_readback_started), 48);
    CHECK_EQ_U64(test, offsetof(work_readback_started, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_readback_started, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_readback_started, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_readback_started, try_index), 36);
    CHECK_EQ_U64(test, offsetof(work_readback_started, max_tries), 38);
    CHECK_EQ_U64(test, offsetof(work_readback_started, trigger), 40);
    CHECK_EQ_U64(test, offsetof(work_readback_started, reserved), 41);
}

static void t_catalog_records_pins_readback_end_and_evidence_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_readback_address), 16);
    CHECK_EQ_U64(test, offsetof(work_readback_address, run_id), 0);
    CHECK_EQ_U64(test, offsetof(work_readback_address, step_index), 4);
    CHECK_EQ_U64(test, offsetof(work_readback_address, url_bytes), 6);
    CHECK_EQ_U64(test, offsetof(work_readback_address, reserved), 8);
    CHECK_EQ_U64(test, sizeof(work_readback_ended), 80);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, job_id), 0);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, pub_id), 16);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, frame_hash), 32);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, run_id), 64);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, tries_done), 68);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, url_bytes), 70);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, result), 72);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, next_action), 73);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, stop_reason), 74);
    CHECK_EQ_U64(test, offsetof(work_readback_ended, reserved), 75);
    CHECK_EQ_U64(test, sizeof(work_step_classes_set), 40);
    CHECK_EQ_U64(test, offsetof(work_step_classes_set, playbook_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_step_classes_set, step_count), 32);
    CHECK_EQ_U64(test, offsetof(work_step_classes_set, reserved), 34);
    CHECK_EQ_U64(test, sizeof(work_frame_removed), 56);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, removed_time_us), 32);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, run_id), 40);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, step_index), 44);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, retention_class), 46);
    CHECK_EQ_U64(test, offsetof(work_frame_removed, reserved), 47);
}

static void t_catalog_records_pins_usage_and_field_codes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(work_verify_usage), 48);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, frame_hash), 0);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, run_id), 32);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, tokens_in), 36);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, tokens_out), 40);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, step_index), 44);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, question_code), 46);
    CHECK_EQ_U64(test, offsetof(work_verify_usage, answer_code), 47);
    CHECK_EQ_U64(test, WORK_FIELD_TITLE, 1);
    CHECK_EQ_U64(test, WORK_FIELD_BODY_TEXT, 3);
    CHECK_EQ_U64(test, WORK_FIELD_EVENT_DATE, 4);
    CHECK_EQ_U64(test, WORK_FIELD_EVENT_TIME, 5);
    CHECK_EQ_U64(test, WORK_FIELD_IMAGE_COUNT, 10);
}

CTEST_SUITE("catalog_records",
            {"catalog_records_pins_run_layout_one", t_catalog_records_pins_run_layout_one},
            {"catalog_records_pins_run_layout_two", t_catalog_records_pins_run_layout_two},
            {"catalog_records_pins_verify_layout", t_catalog_records_pins_verify_layout},
            {"catalog_records_pins_run_end_layout", t_catalog_records_pins_run_end_layout},
            {"catalog_records_pins_preview_layout", t_catalog_records_pins_preview_layout},
            {"catalog_records_pins_gate_and_readback_layout", t_catalog_records_pins_gate_and_readback_layout},
            {"catalog_records_pins_readback_end_and_evidence_layout",
             t_catalog_records_pins_readback_end_and_evidence_layout},
            {"catalog_records_pins_usage_and_field_codes", t_catalog_records_pins_usage_and_field_codes})
