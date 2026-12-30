#include "systems/desk/work/catalog/work_catalog.h"

#include <string.h>

#include "lib/mod/framecheck/catalog/framecheck_catalog.h"

_Static_assert(sizeof(work_screen_check) == WORK_SCREEN_CHECK_BYTES, "work_screen_check is 48 bytes");
_Static_assert(offsetof(work_screen_check, step_index) == 0, "work_screen_check.step_index at 0");
_Static_assert(offsetof(work_screen_check, kind) == 2, "work_screen_check.kind at 2");
_Static_assert(offsetof(work_screen_check, tol_pct) == 3, "work_screen_check.tol_pct at 3");
_Static_assert(offsetof(work_screen_check, delta) == 4, "work_screen_check.delta at 4");
_Static_assert(offsetof(work_screen_check, reserved) == 5, "work_screen_check.reserved at 5");
_Static_assert(offsetof(work_screen_check, left) == 8, "work_screen_check.left at 8");
_Static_assert(offsetof(work_screen_check, top) == 10, "work_screen_check.top at 10");
_Static_assert(offsetof(work_screen_check, width) == 12, "work_screen_check.width at 12");
_Static_assert(offsetof(work_screen_check, height) == 14, "work_screen_check.height at 14");
_Static_assert(offsetof(work_screen_check, ref_hash) == 16, "work_screen_check.ref_hash at 16");
_Static_assert(sizeof(work_screen_checks_loaded) == WORK_SCREEN_CHECKS_LOADED_BYTES,
               "work_screen_checks_loaded is 40 bytes");
_Static_assert(offsetof(work_screen_checks_loaded, playbook_hash) == 0,
               "work_screen_checks_loaded.playbook_hash at 0");
_Static_assert(offsetof(work_screen_checks_loaded, record_count) == 32,
               "work_screen_checks_loaded.record_count at 32");
_Static_assert(offsetof(work_screen_checks_loaded, reserved) == 34,
               "work_screen_checks_loaded.reserved at 34");
_Static_assert(WORK_SCREEN_KIND_HASH == FRAMECHECK_KIND_HASH, "screen hash kind matches framecheck");
_Static_assert(WORK_SCREEN_KIND_CROP == FRAMECHECK_KIND_CROP, "screen crop kind matches framecheck");
_Static_assert(WORK_SCREEN_CHECKS_TAIL_MAX == WORK_SCREEN_CHECKS_MAX * WORK_SCREEN_CHECK_BYTES,
               "screen checks tail is 128 records");

static const ev_field work_screen_checks_loaded_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_screen_checks_loaded, playbook_hash), .count = 32},
    {.name = "record_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_screen_checks_loaded, record_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_SCREEN_CHECKS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_screen_checks_loaded, reserved), .count = 6},
};

static const ev_field work_screen_check_fields[] = {
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_screen_check, step_index), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(work_screen_check, kind), .count = 1,
     .bounded = true, .low = WORK_SCREEN_KIND_HASH, .high = WORK_SCREEN_KIND_CROP},
    {.name = "tol_pct", .scalar = EV_U8, .offset = offsetof(work_screen_check, tol_pct), .count = 1,
     .bounded = true, .low = 0, .high = 100},
    {.name = "delta", .scalar = EV_U8, .offset = offsetof(work_screen_check, delta), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_screen_check, reserved), .count = 3},
    {.name = "left", .scalar = EV_U16, .offset = offsetof(work_screen_check, left), .count = 1,
     .bounded = true, .low = 0, .high = WORK_SCREEN_FRAME_WIDTH - 1},
    {.name = "top", .scalar = EV_U16, .offset = offsetof(work_screen_check, top), .count = 1,
     .bounded = true, .low = 0, .high = WORK_SCREEN_FRAME_HEIGHT - 1},
    {.name = "width", .scalar = EV_U16, .offset = offsetof(work_screen_check, width), .count = 1,
     .bounded = true, .low = 1, .high = WORK_SCREEN_FRAME_WIDTH},
    {.name = "height", .scalar = EV_U16, .offset = offsetof(work_screen_check, height), .count = 1,
     .bounded = true, .low = 1, .high = WORK_SCREEN_FRAME_HEIGHT},
    {.name = "ref_hash", .scalar = EV_U8, .offset = offsetof(work_screen_check, ref_hash), .count = 32},
};

const ev_entry work_screen_checks_loaded_entry = {
    .name = "work.screen_checks_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_screen_checks_loaded), .fields = work_screen_checks_loaded_fields,
    .field_count = sizeof work_screen_checks_loaded_fields / sizeof work_screen_checks_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_SCREEN_CHECKS_TAIL_MAX,
    .tail_record_bytes = sizeof(work_screen_check), .tail_fields = work_screen_check_fields,
    .tail_field_count = sizeof work_screen_check_fields / sizeof work_screen_check_fields[0],
};

static bool work_screen_reserved_zero(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

static bool work_screen_order_ok(const work_screen_check *previous, const work_screen_check *current) {
    if (previous->step_index < current->step_index) return true;
    if (previous->step_index > current->step_index) return false;
    return previous->kind < current->kind;
}

static bool work_screen_rect_ok(const work_screen_check *record) {
    if (record->width == 0u || record->height == 0u) return false;
    if (record->left >= WORK_SCREEN_FRAME_WIDTH || record->top >= WORK_SCREEN_FRAME_HEIGHT) return false;
    if ((uint32_t)record->left + record->width > WORK_SCREEN_FRAME_WIDTH) return false;
    return (uint32_t)record->top + record->height <= WORK_SCREEN_FRAME_HEIGHT;
}

static bool work_screen_record_ok(const work_screen_check *record) {
    if (record->kind != WORK_SCREEN_KIND_HASH && record->kind != WORK_SCREEN_KIND_CROP) return false;
    if (record->tol_pct > WORK_SCREEN_TOL_PCT_MAX) return false;
    if (!work_screen_reserved_zero(record->reserved, sizeof record->reserved)) return false;
    if (!work_screen_rect_ok(record)) return false;
    if (record->kind == WORK_SCREEN_KIND_HASH && (record->tol_pct != 0u || record->delta != 0u)) return false;
    return true;
}

static bool work_screen_header_ok(const work_screen_checks_loaded *header, uint32_t length, uint32_t *count) {
    if (header->record_count < 1u || header->record_count > WORK_SCREEN_CHECKS_MAX) return false;
    if (!work_screen_reserved_zero(header->reserved, sizeof header->reserved)) return false;
    if (length != WORK_SCREEN_CHECKS_LOADED_BYTES +
                      (uint32_t)header->record_count * WORK_SCREEN_CHECK_BYTES) return false;
    *count = header->record_count;
    return true;
}

bool work_screen_checks_valid(const unsigned char *payload, uint32_t length) {
    work_screen_checks_loaded header;
    work_screen_check previous;
    work_screen_check current;
    uint32_t count = 0u;
    if (payload == NULL || length < WORK_SCREEN_CHECKS_LOADED_BYTES) return false;
    memcpy(&header, payload, sizeof header);
    if (!work_screen_header_ok(&header, length, &count)) return false;
    for (uint32_t index = 0u; index < count; index++) {
        memcpy(&current, payload + WORK_SCREEN_CHECKS_LOADED_BYTES + index * WORK_SCREEN_CHECK_BYTES, sizeof current);
        if (!work_screen_record_ok(&current)) return false;
        if (index > 0u && !work_screen_order_ok(&previous, &current)) return false;
        previous = current;
    }
    return true;
}
