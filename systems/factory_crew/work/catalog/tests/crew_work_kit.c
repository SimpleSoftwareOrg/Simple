#include "systems/factory_crew/work/catalog/tests/crew_work_kit.h"

#include <string.h>

uint32_t crew_work_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

void crew_work_put(unsigned char *payload, const ev_field *field, uint64_t value) {
    memcpy(payload + field->offset, &value, crew_work_width(field->scalar));
}

uint64_t crew_work_get(const unsigned char *payload, const ev_field *field) {
    uint64_t value = 0;
    memcpy(&value, payload + field->offset, crew_work_width(field->scalar));
    return value;
}

bool crew_work_is_choice(const ev_field *field) {
    return field->scalar == EV_U8 && field->count == 1 && field->role != EV_RESERVED;
}

static uint16_t tail_bytes(const unsigned char *payload, const ev_field *field) {
    uint16_t bytes;
    memcpy(&bytes, payload + field->offset, sizeof bytes);
    return bytes;
}

uint32_t crew_work_sample(const ev_entry *entry, bool most, unsigned char *payload) {
    uint32_t length = entry->fixed_bytes;
    memset(payload, most ? UINT8_MAX : 0, length);
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->role == EV_RESERVED) memset(payload + field->offset, 0, field->count);
        if (field->bounded) crew_work_put(payload, field, (uint64_t)(most ? field->high : field->low));
        if (field->role == EV_TAIL_PART) length += tail_bytes(payload, field);
    }
    memset(payload + entry->fixed_bytes, 'x', length - entry->fixed_bytes);
    return length;
}

evcat_validity crew_work_verdict(const ev_entry *entry, const unsigned char *payload, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}
