#include "systems/desk/work/catalog/work_catalog.h"

#include <string.h>

#include "lib/base/core/parse.h"

_Static_assert(sizeof(work_control_check) == WORK_CONTROL_CHECK_BYTES, "work_control_check is 112 bytes");
_Static_assert(offsetof(work_control_check, step_index) == 0, "work_control_check.step_index at 0");
_Static_assert(offsetof(work_control_check, has_crop) == 2, "work_control_check.has_crop at 2");
_Static_assert(offsetof(work_control_check, tol_pct) == 3, "work_control_check.tol_pct at 3");
_Static_assert(offsetof(work_control_check, delta) == 4, "work_control_check.delta at 4");
_Static_assert(offsetof(work_control_check, fallback_qid) == 5, "work_control_check.fallback_qid at 5");
_Static_assert(offsetof(work_control_check, label_len) == 6, "work_control_check.label_len at 6");
_Static_assert(offsetof(work_control_check, reserved) == 7, "work_control_check.reserved at 7");
_Static_assert(offsetof(work_control_check, left) == 8, "work_control_check.left at 8");
_Static_assert(offsetof(work_control_check, top) == 10, "work_control_check.top at 10");
_Static_assert(offsetof(work_control_check, width) == 12, "work_control_check.width at 12");
_Static_assert(offsetof(work_control_check, height) == 14, "work_control_check.height at 14");
_Static_assert(offsetof(work_control_check, crop_hash) == 16, "work_control_check.crop_hash at 16");
_Static_assert(offsetof(work_control_check, label) == 48, "work_control_check.label at 48");
_Static_assert(sizeof(work_control_checks_loaded) == WORK_CONTROL_CHECKS_LOADED_BYTES,
               "work_control_checks_loaded is 40 bytes");
_Static_assert(offsetof(work_control_checks_loaded, playbook_hash) == 0,
               "work_control_checks_loaded.playbook_hash at 0");
_Static_assert(offsetof(work_control_checks_loaded, record_count) == 32,
               "work_control_checks_loaded.record_count at 32");
_Static_assert(offsetof(work_control_checks_loaded, reserved) == 34,
               "work_control_checks_loaded.reserved at 34");
_Static_assert(WORK_CONTROL_CHECKS_TAIL_MAX == WORK_CONTROL_CHECKS_MAX * WORK_CONTROL_CHECK_BYTES,
               "control checks tail is 64 records");

static const ev_field work_control_checks_loaded_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_control_checks_loaded, playbook_hash), .count = 32},
    {.name = "record_count", .scalar = EV_U16, .role = EV_TAIL_COUNT,
     .offset = offsetof(work_control_checks_loaded, record_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTROL_CHECKS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_control_checks_loaded, reserved), .count = 6},
};

static const ev_field work_control_check_fields[] = {
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_control_check, step_index), .count = 1},
    {.name = "has_crop", .scalar = EV_U8, .offset = offsetof(work_control_check, has_crop), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "tol_pct", .scalar = EV_U8, .offset = offsetof(work_control_check, tol_pct), .count = 1,
     .bounded = true, .low = 0, .high = 100},
    {.name = "delta", .scalar = EV_U8, .offset = offsetof(work_control_check, delta), .count = 1},
    {.name = "fallback_qid", .scalar = EV_U8, .offset = offsetof(work_control_check, fallback_qid), .count = 1,
     .bounded = true, .low = 0, .high = WORK_QID_LOCATE_CONTROL},
    {.name = "label_len", .scalar = EV_U8, .offset = offsetof(work_control_check, label_len), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTROL_LABEL_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_control_check, reserved), .count = 1},
    {.name = "left", .scalar = EV_U16, .offset = offsetof(work_control_check, left), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTROL_FRAME_WIDTH - 1},
    {.name = "top", .scalar = EV_U16, .offset = offsetof(work_control_check, top), .count = 1,
     .bounded = true, .low = 0, .high = WORK_CONTROL_FRAME_HEIGHT - 1},
    {.name = "width", .scalar = EV_U16, .offset = offsetof(work_control_check, width), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTROL_FRAME_WIDTH},
    {.name = "height", .scalar = EV_U16, .offset = offsetof(work_control_check, height), .count = 1,
     .bounded = true, .low = 1, .high = WORK_CONTROL_FRAME_HEIGHT},
    {.name = "crop_hash", .scalar = EV_U8, .offset = offsetof(work_control_check, crop_hash), .count = 32},
    {.name = "label", .scalar = EV_U8, .offset = offsetof(work_control_check, label), .count = 64},
};

const ev_entry work_control_checks_loaded_entry = {
    .name = "work.control_checks_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_control_checks_loaded), .fields = work_control_checks_loaded_fields,
    .field_count = sizeof work_control_checks_loaded_fields / sizeof work_control_checks_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_CONTROL_CHECKS_TAIL_MAX,
    .tail_record_bytes = sizeof(work_control_check), .tail_fields = work_control_check_fields,
    .tail_field_count = sizeof work_control_check_fields / sizeof work_control_check_fields[0],
};

static bool work_control_zero_bytes(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

static bool work_control_crop_ok(const work_control_check *record) {
    if (record->has_crop > 1u || record->tol_pct > WORK_CONTROL_TOL_PCT_MAX) return false;
    if (record->has_crop != 0u) return true;
    if (record->tol_pct != 0u || record->delta != 0u) return false;
    return work_control_zero_bytes(record->crop_hash, sizeof record->crop_hash);
}

static bool work_control_fallback_ok(const work_control_check *record) {
    if (record->fallback_qid != WORK_CONTROL_FALLBACK_NONE &&
        record->fallback_qid != WORK_QID_LOCATE_CONTROL) return false;
    if (record->has_crop != 0u) return true;
    return record->fallback_qid == WORK_QID_LOCATE_CONTROL;
}

static bool work_control_rect_ok(const work_control_check *record) {
    if (record->width == 0u || record->height == 0u) return false;
    if (record->left >= WORK_CONTROL_FRAME_WIDTH || record->top >= WORK_CONTROL_FRAME_HEIGHT) return false;
    if ((uint32_t)record->left + record->width > WORK_CONTROL_FRAME_WIDTH) return false;
    return (uint32_t)record->top + record->height <= WORK_CONTROL_FRAME_HEIGHT;
}

static bool work_control_label_ok(const work_control_check *record) {
    if (record->fallback_qid == WORK_QID_LOCATE_CONTROL) {
        if (record->label_len < 1u || record->label_len > WORK_CONTROL_LABEL_BYTES) return false;
        for (uint32_t index = 0u; index < record->label_len; index++) {
            if (record->label[index] != ' ' && !core_ascii_visible(record->label[index])) return false;
        }
    } else if (record->label_len != 0u) {
        return false;
    }
    for (uint32_t index = record->label_len; index < WORK_CONTROL_LABEL_BYTES; index++) {
        if (record->label[index] != 0u) return false;
    }
    return true;
}

static bool work_control_record_ok(const work_control_check *record) {
    if (!work_control_crop_ok(record)) return false;
    if (!work_control_fallback_ok(record)) return false;
    if (!work_control_rect_ok(record)) return false;
    if (!work_control_label_ok(record)) return false;
    return work_control_zero_bytes(&record->reserved, 1u);
}

static bool work_control_order_ok(const work_control_check *previous, const work_control_check *current) {
    return previous->step_index < current->step_index;
}

static bool work_control_header_ok(const work_control_checks_loaded *header, uint32_t length, uint32_t *count) {
    if (header->record_count < 1u || header->record_count > WORK_CONTROL_CHECKS_MAX) return false;
    if (!work_control_zero_bytes(header->reserved, sizeof header->reserved)) return false;
    if (length != WORK_CONTROL_CHECKS_LOADED_BYTES +
                      (uint32_t)header->record_count * WORK_CONTROL_CHECK_BYTES) return false;
    *count = header->record_count;
    return true;
}

bool work_control_checks_valid(const unsigned char *payload, uint32_t length) {
    work_control_checks_loaded header;
    work_control_check previous;
    work_control_check current;
    uint32_t count = 0u;
    if (payload == NULL || length < WORK_CONTROL_CHECKS_LOADED_BYTES) return false;
    memcpy(&header, payload, sizeof header);
    if (!work_control_header_ok(&header, length, &count)) return false;
    for (uint32_t index = 0u; index < count; index++) {
        memcpy(&current, payload + WORK_CONTROL_CHECKS_LOADED_BYTES + index * WORK_CONTROL_CHECK_BYTES, sizeof current);
        if (!work_control_record_ok(&current)) return false;
        if (index > 0u && !work_control_order_ok(&previous, &current)) return false;
        previous = current;
    }
    return true;
}
