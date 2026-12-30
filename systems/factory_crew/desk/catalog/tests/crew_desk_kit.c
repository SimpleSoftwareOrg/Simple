#include "systems/factory_crew/desk/catalog/tests/crew_desk_kit.h"

#include <string.h>

static uint32_t width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    return scalar == EV_U32 ? 4 : 8;
}

void crew_desk_put(unsigned char *part, const ev_field *field, uint64_t value) {
    memcpy(part + field->offset, &value, width(field->scalar));
}

uint64_t crew_desk_get(const unsigned char *part, const ev_field *field) {
    uint64_t value = 0;
    memcpy(&value, part + field->offset, width(field->scalar));
    return value;
}

static void fill(const ev_field *fields, uint16_t count, bool most, unsigned char *part) {
    for (uint16_t index = 0; index < count; index++) {
        const ev_field *field = &fields[index];
        memset(part + field->offset, most && field->role != EV_RESERVED ? UINT8_MAX : 0, (size_t)width(field->scalar) * field->count);
        if (field->bounded) crew_desk_put(part, field, (uint64_t)(most ? field->high : field->low));
    }
}

static uint64_t record_count(const ev_entry *entry, const unsigned char *payload) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_COUNT) return crew_desk_get(payload, &entry->fields[index]);
    }
    return 0;
}

uint32_t crew_desk_sample(const ev_entry *entry, bool most, unsigned char *payload) {
    uint32_t length = entry->fixed_bytes;
    fill(entry->fields, entry->field_count, most, payload);
    uint64_t records = record_count(entry, payload);
    for (uint64_t record = 0; record < records; record++) {
        fill(entry->tail_fields, entry->tail_field_count, most, payload + length);
        length += entry->tail_record_bytes;
    }
    return length;
}

evcat_validity crew_desk_verdict(const ev_entry *entry, const unsigned char *payload, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}
