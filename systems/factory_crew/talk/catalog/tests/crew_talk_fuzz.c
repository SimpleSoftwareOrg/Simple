#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/talk/catalog/crew_said.h"
#include "systems/factory_crew/talk/catalog/tests/crew_talk_kit.h"

enum { FUZZ_HEAD = 2, SAID_BYTES = 6, SAID_VALUES = 7 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char payload[CREW_TALK_LARGEST + 1];

static void require(bool holds) {
    if (!holds) abort();
}

static void expect_fields_inside(const ev_entry *entry) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (field->count > 1) continue;
        uint64_t value = crew_talk_get(payload, field);
        require(field->role != EV_RESERVED || value == 0);
        require(!field->bounded || (value >= (uint64_t)field->low && value <= (uint64_t)field->high));
    }
}

static void expect_question_has_default(const crew_talk_said *said) {
    require(said->choices >= 2 && said->choices <= 4);
    require(said->default_choice > 0 && said->default_choice <= said->choices);
    require(said->until_us > 0 && said->can_undo > 0);
}

static void expect_said_rules(const crew_talk_said *said) {
    if (!crew_talk_said_holds(said)) return;
    if (said->kind == CREW_TALK_QUESTION) {
        expect_question_has_default(said);
    } else {
        require(said->choices == 0 && said->default_choice == 0 && said->until_us == 0 && said->can_undo == 0);
    }
}

static void try_small_values(const uint8_t *data) {
    const crew_talk_said said = {.about = data[0] % SAID_VALUES, .until_us = data[1] % SAID_VALUES,
                                 .kind = data[2] % SAID_VALUES, .choices = data[3] % SAID_VALUES,
                                 .default_choice = data[4] % SAID_VALUES, .can_undo = data[5] % SAID_VALUES};
    expect_said_rules(&said);
}

static void expect_rules(const ev_entry *entry, uint32_t length) {
    expect_fields_inside(entry);
    if (entry != &crew_talk_said_entry) return;
    crew_talk_said said;
    memcpy(&said, payload, sizeof said);
    require(said.from_run > 0 && said.text_bytes > 0 && said.text_bytes == length - sizeof said);
    expect_said_rules(&said);
}

static void try_any_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = size < sizeof payload ? (uint32_t)size : (uint32_t)sizeof payload;
    memset(payload, 0, sizeof payload);
    if (length > 0) memcpy(payload, data, length);
    if (crew_talk_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
}

static void try_changed_bytes(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t length = crew_talk_sample(entry, size % 2u == 1u, payload);
    require(crew_talk_verdict(entry, payload, length) == EVCAT_VALID);
    for (size_t place = 0; place + 1u < size; place += 2u) {
        payload[data[place] % entry->fixed_bytes] = data[place + 1u];
        if (crew_talk_verdict(entry, payload, length) == EVCAT_VALID) expect_rules(entry, length);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    if (size >= SAID_BYTES) try_small_values(data);
    const ev_entry *entry = crew_talk_catalog.entries[data[0] % CREW_TALK_OWN_ENTRIES];
    if (data[1] % 2u == 0u) {
        try_any_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    } else {
        try_changed_bytes(entry, data + FUZZ_HEAD, size - FUZZ_HEAD);
    }
    return 0;
}
