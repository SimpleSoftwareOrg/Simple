#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/work/catalog/crew_purse.h"
#include "systems/factory_crew/work/catalog/tests/crew_work_kit.h"

enum { FUZZ_HEAD = 2 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char payload[CREW_WORK_LARGEST + 1];

static void require(bool holds) {
    if (!holds) abort();
}

static void expect_fields_inside(const ev_entry *entry) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->count > 1) continue;
        uint64_t value = crew_work_get(payload, field);
        require(field->role != EV_RESERVED || value == 0);
        require(!field->bounded || (value >= (uint64_t)field->low && value <= (uint64_t)field->high));
    }
}

static void expect_rules(const ev_entry *entry, uint32_t length) {
    expect_fields_inside(entry);
    if (entry == &crew_seat_given_entry) {
        crew_seat_given seat;
        memcpy(&seat, payload, sizeof seat);
        require(seat.item > 0 && seat.goal > 0 && seat.account > 0 && seat.person > 0);
        require(seat.model_bytes > 0 && seat.model_bytes == length - sizeof seat);
    }
    if (entry == &crew_purse_set_entry) {
        crew_purse_set set;
        memcpy(&set, payload, sizeof set);
        require(crew_purse_limit(&set) == 0 || set.act > 0);
    }
}

static void try_any_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = size < sizeof payload ? (uint32_t)size : (uint32_t)sizeof payload;
    memset(payload, 0, sizeof payload);
    if (length > 0) memcpy(payload, data, length);
    if (crew_work_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
}

static void try_changed_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = crew_work_sample(entry, size % 2u == 1u, payload);
    require(crew_work_verdict(entry, payload, length) == EVCAT_VALID);
    for (size_t place = 0; place + 1u < size; place += 2u) {
        payload[data[place] % entry->fixed_bytes] = data[place + 1u];
        if (crew_work_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    const ev_entry *entry = crew_work_catalog.entries[data[0] % CREW_WORK_OWN_ENTRIES];
    if (data[1] % 2u == 0u) {
        try_any_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    } else {
        try_changed_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    }
    return 0;
}
