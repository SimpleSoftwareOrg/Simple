#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/desk/work/catalog/work_catalog.h"

static bool work_control_fuzz_zero(const unsigned char *buffer, uint32_t offset, uint32_t bytes) {
    for (uint32_t index = 0u; index < bytes; index++) {
        if (buffer[offset + index] != 0u) return false;
    }
    return true;
}

static bool work_control_fuzz_crop_ok(const unsigned char *buffer, uint32_t offset,
                                      const work_control_check *record) {
    if (record->has_crop > 1u) return false;
    if (record->tol_pct > 100u) return false;
    if (record->has_crop != 0u) return true;
    if (record->tol_pct != 0u || record->delta != 0u) return false;
    return work_control_fuzz_zero(buffer, offset + 16u, 32u);
}

static bool work_control_fuzz_fallback_ok(const work_control_check *record) {
    if (record->fallback_qid != WORK_CONTROL_FALLBACK_NONE &&
        record->fallback_qid != WORK_QID_LOCATE_CONTROL) return false;
    if (record->has_crop != 0u) return true;
    return record->fallback_qid == WORK_QID_LOCATE_CONTROL;
}

static bool work_control_fuzz_rect_ok(const work_control_check *record) {
    if (record->width == 0u || record->height == 0u) return false;
    if ((uint32_t)record->left + record->width > 1280u) return false;
    return (uint32_t)record->top + record->height <= 800u;
}

static bool work_control_fuzz_label_ok(const unsigned char *buffer, uint32_t offset,
                                       const work_control_check *record) {
    if (record->fallback_qid == WORK_QID_LOCATE_CONTROL) {
        if (record->label_len < 1u || record->label_len > 64u) return false;
        for (uint32_t index = 0u; index < record->label_len; index++) {
            uint8_t byte = buffer[offset + 48u + index];
            if (byte < 0x20u || byte > 0x7Eu) return false;
        }
    } else if (record->label_len != 0u) {
        return false;
    }
    for (uint32_t index = record->label_len; index < 64u; index++) {
        if (buffer[offset + 48u + index] != 0u) return false;
    }
    return true;
}

static bool work_control_fuzz_record_ok(const unsigned char *buffer, uint32_t offset) {
    work_control_check record;
    memcpy(&record, buffer + offset, sizeof record);
    if (!work_control_fuzz_crop_ok(buffer, offset, &record)) return false;
    if (!work_control_fuzz_fallback_ok(&record)) return false;
    if (!work_control_fuzz_rect_ok(&record)) return false;
    if (!work_control_fuzz_label_ok(buffer, offset, &record)) return false;
    return work_control_fuzz_zero(buffer, offset + 7u, 1u);
}

static bool work_control_fuzz_order_ok(const unsigned char *buffer, uint32_t previous_offset,
                                       uint32_t current_offset) {
    work_control_check previous;
    work_control_check current;
    memcpy(&previous, buffer + previous_offset, sizeof previous);
    memcpy(&current, buffer + current_offset, sizeof current);
    return previous.step_index < current.step_index;
}

bool work_control_fuzz_model(const unsigned char *buffer, uint32_t length) {
    uint16_t count;
    if (length < WORK_CONTROL_CHECKS_LOADED_BYTES) return false;
    memcpy(&count, buffer + 32u, sizeof count);
    if (count < 1u || count > WORK_CONTROL_CHECKS_MAX) return false;
    if (length != WORK_CONTROL_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_CONTROL_CHECK_BYTES) return false;
    if (!work_control_fuzz_zero(buffer, 34u, 6u)) return false;
    for (uint32_t index = 0u; index < count; index++) {
        uint32_t offset = WORK_CONTROL_CHECKS_LOADED_BYTES + index * WORK_CONTROL_CHECK_BYTES;
        if (!work_control_fuzz_record_ok(buffer, offset)) return false;
        if (index > 0u && !work_control_fuzz_order_ok(buffer, offset - WORK_CONTROL_CHECK_BYTES, offset)) return false;
    }
    return true;
}
