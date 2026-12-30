#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/run_rules/run_rules.h"
#include "systems/desk/work/run_plan/run_plan.h"

static void run_plan_collect_typed(const run_state *state, run_plan_typed_scan *scan) {
    uint16_t limit = state->step_count <= WORK_STEPS_MAX ? state->step_count : WORK_STEPS_MAX;
    for (uint16_t index = 0u; index <= state->step_index && index < limit; index++) {
        const work_step *step = &state->steps[index];
        uint8_t code;
        if (step->kind != WORK_STEP_TYPE && step->kind != WORK_STEP_UPLOAD) continue;
        code = run_field_code_for_ref(step->text_ref);
        if (code == WORK_FIELD_NONE) continue;
        scan->codes[WORK_TYPED_FIELDS_MAX] = code;
        run_record_step_code(scan->indices, scan->codes, &scan->count, index);
    }
}

static void run_plan_fill_typed_headers(const run_state *state, uint16_t count,
                                        work_typed_content *content, work_typed_fields *header) {
    memset(content, 0, sizeof *content);
    memset(header, 0, sizeof *header);
    memcpy(content->content_hash, state->active_content_hash, WORK_HASH_BYTES);
    content->run_id = state->run_id;
    content->step_index = state->step_index;
    memcpy(header->content_hash, state->active_content_hash, WORK_HASH_BYTES);
    header->run_id = state->run_id;
    header->step_index = state->step_index;
    header->field_count = count;
}

bool run_plan_typed_begin(const run_state *state, run_plan_typed_scan *scan,
                          work_typed_content *content, work_typed_fields *header) {
    if (state == NULL || scan == NULL || content == NULL || header == NULL) return false;
    if (state->step_index > WORK_STEP_INDEX_MAX) return false;
    memset(scan, 0, sizeof *scan);
    run_plan_collect_typed(state, scan);
    if (scan->count == 0u) return false;
    run_plan_fill_typed_headers(state, scan->count, content, header);
    return true;
}

static void run_plan_fill_bound_field(const run_state *state, uint8_t code, work_typed_field *record) {
    const work_content_field *field;
    uint32_t raw_len;
    field = run_find_bound_field(state->bound_fields, state->bound_field_count, code);
    if (field == NULL) return;
    raw_len = field->length >= WORK_CONTENT_QUOTES_BYTES ? field->length - WORK_CONTENT_QUOTES_BYTES : 0u;
    memcpy(record->field_hash, field->field_hash, WORK_HASH_BYTES);
    record->field_len = run_u16_of(raw_len > WORK_SEAMS_FIELD_LEN_MAX ? WORK_SEAMS_FIELD_LEN_MAX : raw_len);
    record->field_code = code;
}

static void run_plan_fill_bound_typed(const run_state *state, const work_step *step,
                                      work_typed_field *record) {
    uint8_t code = run_field_code_for_ref(step->text_ref);
    if (step->kind != WORK_STEP_UPLOAD) {
        run_plan_fill_bound_field(state, code, record);
        return;
    }
    {
        uint8_t slot_idx = run_media_slot_idx(step->text_ref);
        if (slot_idx < state->bound_image_count && slot_idx < WORK_CONTENT_IMAGES_MAX) {
            memcpy(record->field_hash, state->bound_image_hashes + (size_t)slot_idx * WORK_HASH_BYTES,
                   WORK_HASH_BYTES);
            record->field_code = WORK_FIELD_IMAGE_COUNT;
        }
    }
}

static void run_plan_write_record(const run_state *state, const run_plan_typed_scan *scan,
                                  uint16_t slot, unsigned char *dest) {
    work_typed_field record = {0};
    uint16_t step_index = scan->indices[slot];
    if (step_index < state->step_count && step_index < WORK_STEPS_MAX) {
        const work_step *step = &state->steps[step_index];
        uint16_t length = run_cstr_len(step->text_ref, WORK_NAME_BYTES);
        if (run_job_is_bound(state->bound_valid, state->bound_job_id, state->active_job_id)) {
            run_plan_fill_bound_typed(state, step, &record);
        } else if (sha256_of(step->text_ref, length, record.field_hash)) {
            record.field_len = length;
            record.field_code = run_field_code_for_ref(step->text_ref);
        }
    }
    memcpy(dest, &record, sizeof record);
}

bool run_plan_typed_write(const run_state *state, const run_plan_typed_scan *scan,
                          unsigned char *tail, uint32_t tail_bytes) {
    uint32_t needed;
    if (state == NULL || scan == NULL || tail == NULL) return false;
    needed = (uint32_t)scan->count * WORK_TYPED_FIELD_BYTES;
    if (needed > tail_bytes) return false;
    for (uint16_t slot = 0u; slot < scan->count; slot++) {
        run_plan_write_record(state, scan, slot, tail + (uint32_t)slot * WORK_TYPED_FIELD_BYTES);
    }
    return true;
}
