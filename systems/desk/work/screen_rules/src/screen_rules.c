#include <stddef.h>
#include <string.h>

#include "systems/desk/work/screen_rules/screen_rules.h"

static bool screen_rules_bytes_zero(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

static bool screen_rules_rect_ok(const work_screen_check *record) {
    uint32_t right;
    uint32_t bottom;
    if (record->width == 0u || record->height == 0u) return false;
    if (record->left >= WORK_SCREEN_FRAME_WIDTH || record->top >= WORK_SCREEN_FRAME_HEIGHT) return false;
    right = (uint32_t)record->left + record->width;
    bottom = (uint32_t)record->top + record->height;
    if (right > WORK_SCREEN_FRAME_WIDTH) return false;
    return bottom <= WORK_SCREEN_FRAME_HEIGHT;
}

static bool screen_rules_record_ok(const work_screen_check *record) {
    if (record->kind != WORK_SCREEN_KIND_HASH && record->kind != WORK_SCREEN_KIND_CROP) return false;
    if (record->tol_pct > WORK_SCREEN_TOL_PCT_MAX) return false;
    if (!screen_rules_bytes_zero(record->reserved, sizeof record->reserved)) return false;
    if (!screen_rules_rect_ok(record)) return false;
    if (record->kind == WORK_SCREEN_KIND_HASH && record->tol_pct != 0u) return false;
    if (record->kind == WORK_SCREEN_KIND_HASH && record->delta != 0u) return false;
    return true;
}

static bool screen_rules_order_ok(const work_screen_check *previous, const work_screen_check *current) {
    if (previous->step_index != current->step_index) return previous->step_index < current->step_index;
    return previous->kind < current->kind;
}

static bool screen_rules_fixed_ok(const work_screen_checks_loaded *fixed, uint16_t count) {
    if (fixed == NULL) return false;
    if (count == 0u) return false;
    if (count > WORK_SCREEN_CHECKS_MAX) return false;
    if (fixed->record_count != count) return false;
    return screen_rules_bytes_zero(fixed->reserved, sizeof fixed->reserved);
}

static bool screen_rules_records_ok(const work_screen_check *records, uint16_t count, uint16_t step_count) {
    if (records == NULL) return false;
    for (uint16_t index = 0u; index < count; index++) {
        if (records[index].step_index >= step_count) return false;
        if (!screen_rules_record_ok(&records[index])) return false;
        if (index > 0u && !screen_rules_order_ok(&records[index - 1u], &records[index])) return false;
    }
    return true;
}

static bool screen_rules_lookup_ok(const work_screen_check *records, uint16_t count,
                                   const uint16_t *position) {
    if (records == NULL || position == NULL) return false;
    return count > 0u && count <= WORK_SCREEN_CHECKS_MAX;
}

bool screen_rules_valid(const work_screen_checks_loaded *fixed, const work_screen_check *records,
                        uint16_t count, uint16_t step_count) {
    if (!screen_rules_fixed_ok(fixed, count)) return false;
    return screen_rules_records_ok(records, count, step_count);
}

bool screen_rules_first(const work_screen_check *records, uint16_t count, uint16_t step_index,
                        uint16_t *position) {
    uint16_t index;
    if (!screen_rules_lookup_ok(records, count, position)) return false;
    for (index = 0u; index < count; index++) {
        if (records[index].step_index != step_index) continue;
        if (records[index].kind != WORK_SCREEN_KIND_HASH) continue;
        *position = index;
        return true;
    }
    for (index = 0u; index < count; index++) {
        if (records[index].step_index != step_index) continue;
        if (records[index].kind != WORK_SCREEN_KIND_CROP) continue;
        *position = index;
        return true;
    }
    return false;
}

bool screen_rules_next(const work_screen_check *records, uint16_t count, uint16_t position,
                       uint16_t *next_position) {
    if (!screen_rules_lookup_ok(records, count, next_position)) return false;
    if (position >= count) return false;
    if (records[position].kind != WORK_SCREEN_KIND_HASH) return false;
    for (uint16_t index = position + 1u; index < count; index++) {
        if (records[index].step_index != records[position].step_index) continue;
        if (records[index].kind != WORK_SCREEN_KIND_CROP) continue;
        *next_position = index;
        return true;
    }
    return false;
}

bool screen_rules_wanted(const work_screen_check *record, const uint8_t frame_hash[FRAMECHECK_HASH_BYTES],
                         uint64_t request_num, framecheck_wanted *wanted) {
    if (record == NULL || frame_hash == NULL || wanted == NULL) return false;
    if (!screen_rules_record_ok(record)) return false;
    memset(wanted, 0, sizeof *wanted);
    wanted->request_num = request_num;
    memcpy(wanted->frame_hash, frame_hash, FRAMECHECK_HASH_BYTES);
    memcpy(wanted->ref_hash, record->ref_hash, FRAMECHECK_HASH_BYTES);
    wanted->left = record->left;
    wanted->top = record->top;
    wanted->width = record->width;
    wanted->height = record->height;
    wanted->kind = record->kind;
    wanted->tol_pct = record->tol_pct;
    wanted->delta = record->delta;
    return true;
}

uint8_t screen_rules_after(uint8_t outcome, bool has_next_local, uint8_t question_code) {
    if (outcome == FRAMECHECK_MATCH) return SCREEN_RULES_PASS;
    if (has_next_local) return SCREEN_RULES_NEXT_LOCAL;
    if (question_code != WORK_QID_NONE) return SCREEN_RULES_ASK_MODEL;
    return SCREEN_RULES_ANSWER_NO;
}
