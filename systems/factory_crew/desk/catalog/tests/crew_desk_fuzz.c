#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/desk/catalog/tests/crew_desk_kit.h"

enum { FUZZ_HEAD = 2, PLACE_BYTES = 3 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char payload[CREW_DESK_LARGEST + 1];

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t expect_fields_inside(const ev_field *fields, uint16_t count, const unsigned char *part) {
    uint64_t records = 0;
    for (uint16_t index = 0; index < count; index++) {
        const ev_field *field = &fields[index];
        if (field->count > 1) continue;
        uint64_t value = crew_desk_get(part, field);
        require(field->role != EV_RESERVED || value == 0);
        require(!field->bounded || (value >= (uint64_t)field->low && value <= (uint64_t)field->high));
        if (field->role == EV_TAIL_COUNT) records = value;
    }
    return records;
}

static void expect_rules(const ev_entry *entry, uint32_t length) {
    uint64_t records = expect_fields_inside(entry->fields, entry->field_count, payload);
    require(length == entry->fixed_bytes + records * entry->tail_record_bytes);
    for (uint32_t start = entry->fixed_bytes; start < length; start += entry->tail_record_bytes) {
        expect_fields_inside(entry->tail_fields, entry->tail_field_count, payload + start);
    }
}

static void try_any_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = size < sizeof payload ? (uint32_t)size : (uint32_t)sizeof payload;
    memset(payload, 0, sizeof payload);
    if (length > 0) memcpy(payload, data, length);
    if (crew_desk_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
}

static void try_changed_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = crew_desk_sample(entry, size % 2u == 1u, payload);
    require(crew_desk_verdict(entry, payload, length) == EVCAT_VALID);
    for (size_t index = 0; index + PLACE_BYTES <= size; index += PLACE_BYTES) {
        uint32_t place = data[index] + data[index + 1] * 256u;
        payload[place % length] = data[index + 2];
        if (crew_desk_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    const ev_entry *entry = crew_desk_catalog.entries[data[0] % CREW_DESK_OWN_ENTRIES];
    if (data[1] % 2u == 0u) {
        try_any_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    } else {
        try_changed_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    }
    return 0;
}
