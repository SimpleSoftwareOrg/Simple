#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_plan/run_plan.h"

static const uint8_t run_plan_typed_title_hash[WORK_HASH_BYTES] = {
    170u, 242u, 50u, 6u, 70u, 16u, 128u, 89u, 168u, 122u, 181u, 1u, 122u, 134u, 174u, 228u,
    84u, 245u, 55u, 142u, 217u, 80u, 3u, 219u, 178u, 225u, 47u, 76u, 165u, 38u, 110u, 14u
};

static const uint8_t run_plan_typed_body_hash[WORK_HASH_BYTES] = {
    106u, 156u, 136u, 104u, 227u, 46u, 11u, 203u, 229u, 78u, 241u, 63u, 11u, 16u, 232u, 252u,
    30u, 100u, 1u, 213u, 30u, 233u, 226u, 119u, 71u, 0u, 77u, 116u, 58u, 248u, 157u, 122u
};

static run_state run_plan_typed_storage;

static run_state *run_plan_typed_fixture_pointer(void) {
    run_state *state = &run_plan_typed_storage;
    memset(state, 0, sizeof *state);
    state->run_id = 5;
    state->step_count = 2;
    state->step_index = 1;
    state->active_content_hash[0] = 9;
    state->steps[0].kind = WORK_STEP_TYPE;
    memcpy(state->steps[0].text_ref, "title", 5);
    state->steps[1].kind = WORK_STEP_TYPE;
    memcpy(state->steps[1].text_ref, "body_text", 9);
    return state;
}


static void t_run_plan_typed_begin_collects_fields_up_to_step(ctest_t *test) {
    run_state *state = run_plan_typed_fixture_pointer();
    run_plan_typed_scan scan;
    work_typed_content content = {0};
    work_typed_fields header = {0};
    CHECK(test, run_plan_typed_begin(state, &scan, &content, &header));
    CHECK_EQ_U64(test, scan.count, 2);
    CHECK_EQ_U64(test, scan.indices[0], 0);
    CHECK_EQ_U64(test, scan.indices[1], 1);
    CHECK_EQ_U64(test, scan.codes[0], WORK_FIELD_TITLE);
    CHECK_EQ_U64(test, scan.codes[1], WORK_FIELD_BODY_TEXT);
    CHECK_EQ_U64(test, content.run_id, 5);
    CHECK_EQ_U64(test, content.step_index, 1);
    CHECK_EQ_U64(test, content.content_hash[0], 9);
    CHECK_EQ_U64(test, header.run_id, 5);
    CHECK_EQ_U64(test, header.step_index, 1);
    CHECK_EQ_U64(test, header.field_count, 2);
    CHECK_EQ_U64(test, header.content_hash[0], 9);
}

static void t_run_plan_typed_begin_stops_at_current_step(ctest_t *test) {
    run_state *state = run_plan_typed_fixture_pointer();
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    state->step_index = 0;
    CHECK(test, run_plan_typed_begin(state, &scan, &content, &header));
    CHECK_EQ_U64(test, scan.count, 1);
    CHECK_EQ_U64(test, scan.indices[0], 0);
}

static void t_run_plan_typed_begin_refuses_bad_inputs(ctest_t *test) {
    run_state *state = run_plan_typed_fixture_pointer();
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    state->step_index = 64;
    CHECK(test, !run_plan_typed_begin(state, &scan, &content, &header));
    state->step_index = 1;
    state->steps[0].kind = WORK_STEP_MOVE;
    state->steps[1].kind = WORK_STEP_MOVE;
    CHECK(test, !run_plan_typed_begin(state, &scan, &content, &header));
    CHECK(test, !run_plan_typed_begin(NULL, &scan, &content, &header));
}

static void t_run_plan_typed_write_hashes_unbound_fields(ctest_t *test) {
    run_state *state = run_plan_typed_fixture_pointer();
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    unsigned char tail[WORK_TYPED_FIELD_BYTES * 2u];
    work_typed_field record;
    CHECK(test, run_plan_typed_begin(state, &scan, &content, &header));
    CHECK(test, run_plan_typed_write(state, &scan, tail, sizeof tail));
    memcpy(&record, tail, sizeof record);
    CHECK_EQ_U64(test, record.field_len, 5);
    CHECK_EQ_U64(test, record.field_code, 1);
    CHECK_EQ_MEM(test, record.field_hash, WORK_HASH_BYTES, run_plan_typed_title_hash, WORK_HASH_BYTES);
    memcpy(&record, tail + WORK_TYPED_FIELD_BYTES, sizeof record);
    CHECK_EQ_U64(test, record.field_len, 9);
    CHECK_EQ_U64(test, record.field_code, 3);
    CHECK_EQ_MEM(test, record.field_hash, WORK_HASH_BYTES, run_plan_typed_body_hash, WORK_HASH_BYTES);
}

static run_state *run_plan_typed_bound_fixture(void) {
    run_state *state = run_plan_typed_fixture_pointer();
    state->bound_valid = 1;
    state->bound_job_id[0] = 2;
    state->active_job_id[0] = 2;
    state->bound_has_text_blob = 1;
    state->bound_field_count = 1;
    state->bound_fields[0].field_code = WORK_FIELD_TITLE;
    state->bound_fields[0].length = 7;
    state->bound_fields[0].field_hash[0] = 11;
    state->steps[1].kind = WORK_STEP_UPLOAD;
    memset(state->steps[1].text_ref, 0, sizeof state->steps[1].text_ref);
    memcpy(state->steps[1].text_ref, "image_1", 7);
    state->bound_image_count = 1;
    state->bound_image_hashes[0] = 12;
    return state;
}

static void t_run_plan_typed_write_uses_bound_fields(ctest_t *test) {
    run_state *state = run_plan_typed_bound_fixture();
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    unsigned char tail[WORK_TYPED_FIELD_BYTES * 2u];
    work_typed_field record;
    CHECK(test, run_plan_typed_begin(state, &scan, &content, &header));
    CHECK(test, run_plan_typed_write(state, &scan, tail, sizeof tail));
    memcpy(&record, tail, sizeof record);
    CHECK_EQ_U64(test, record.field_len, 5);
    CHECK_EQ_U64(test, record.field_code, 1);
    CHECK_EQ_U64(test, record.field_hash[0], 11);
    memcpy(&record, tail + WORK_TYPED_FIELD_BYTES, sizeof record);
    CHECK_EQ_U64(test, record.field_len, 0);
    CHECK_EQ_U64(test, record.field_code, 10);
    CHECK_EQ_U64(test, record.field_hash[0], 12);
}

static void t_run_plan_typed_write_refuses_short_tail(ctest_t *test) {
    run_state *state = run_plan_typed_fixture_pointer();
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    unsigned char tail[WORK_TYPED_FIELD_BYTES * 2u];
    CHECK(test, run_plan_typed_begin(state, &scan, &content, &header));
    CHECK(test, !run_plan_typed_write(state, &scan, tail, WORK_TYPED_FIELD_BYTES * 2u - 1u));
    CHECK(test, !run_plan_typed_write(NULL, &scan, tail, sizeof tail));
    CHECK(test, !run_plan_typed_write(state, &scan, NULL, sizeof tail));
}

CTEST_SUITE("run_plan_typed",
            {"typed_begin_collects_fields_up_to_step", t_run_plan_typed_begin_collects_fields_up_to_step},
            {"typed_begin_stops_at_current_step", t_run_plan_typed_begin_stops_at_current_step},
            {"typed_begin_refuses_bad_inputs", t_run_plan_typed_begin_refuses_bad_inputs},
            {"typed_write_hashes_unbound_fields", t_run_plan_typed_write_hashes_unbound_fields},
            {"typed_write_uses_bound_fields_and_uploads", t_run_plan_typed_write_uses_bound_fields},
            {"typed_write_refuses_short_tail", t_run_plan_typed_write_refuses_short_tail})
