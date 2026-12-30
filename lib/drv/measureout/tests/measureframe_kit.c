#include "lib/drv/measureout/tests/measureframe_kit.h"

#include <string.h>

enum { FIGURE_BYTES = sizeof(measure_figure) };

static unsigned char kit_body[MEASUREFRAME_BODY_MOST];

static uint32_t width_of(ev_scalar scalar) {
    switch (scalar) {
    case EV_U16: return 2;
    case EV_U32: return 4;
    case EV_U64:
    case EV_I64: return 8;
    default: return 1;
    }
}

static uint32_t fill(const ev_field *field, bool most) {
    uint32_t width = width_of(field->scalar);
    uint64_t value = most ? UINT64_MAX : 0u;
    if (field->bounded) value = (uint64_t)(most ? field->high : field->low);
    if (field->role == EV_RESERVED) value = 0;
    for (uint32_t index = 0; index < field->count; index++) memcpy(kit_body + field->offset + index * width, &value, width);
    if (field->role == EV_TAIL_PART) return kit_body[field->offset];
    return field->role == EV_TAIL_COUNT ? kit_body[field->offset] * (uint32_t)FIGURE_BYTES : 0u;
}

measureframe_record measureframe_kit_record(uint16_t place, bool most) {
    const ev_entry *entry = measure_library.entries[place];
    measureframe_record record = {.entry = entry, .bytes = kit_body, .time_us = INT64_C(1767268800000000), .len = entry->fixed_bytes};
    uint32_t tail = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) tail += fill(&entry->fields[index], most);
    memset(kit_body + entry->fixed_bytes, entry->tail == EV_TAIL_TEXT ? 'a' : 0, tail);
    record.len += tail;
    return record;
}
