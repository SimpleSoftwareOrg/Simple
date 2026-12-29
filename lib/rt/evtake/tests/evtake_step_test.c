#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

enum { RANDOM_STEPS = 10000, BIGGEST_CASCADE = 10 };

static evtake_kit kit;
static evtake_snapshot before;
static evtake_snapshot after_run;
static _Alignas(8) unsigned char sample[EVTAKE_KIT_AREA_BYTES];

static uint64_t next_random(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static void pick_ask(uint64_t *rng) {
    evtake_desk_ask ask = {.key = next_random(rng) % 100u,
                           .amount = (int32_t)(next_random(rng) % 200u) - 100,
                           .mode = (uint16_t)(next_random(rng) % (EVTAKE_ASK_MODE_MAX + 1u)),
                           .note_bytes = (uint16_t)(next_random(rng) % (EVTAKE_NOTE_MAX + 1u))};
    unsigned char tail[EVTAKE_NOTE_MAX];
    for (uint32_t index = 0; index < ask.note_bytes; index++) tail[index] = (unsigned char)('a' + index % 26u);
    evtake_kit_ask(&kit, &ask, tail);
}

static void pick_routed(uint64_t *rng, uint64_t pick) {
    evtake_count_add add;
    evtake_mark_note note;
    if (pick == 2u) {
        add = (evtake_count_add){.key = next_random(rng) % 1000u,
                                 .amount = (int32_t)(next_random(rng) % 100u) - 50,
                                 .mode = (uint16_t)(next_random(rng) % (EVTAKE_ADD_MAX_MODE + 1u)),
                                 .serial = (uint16_t)(next_random(rng) % 64u)};
        evtake_kit_add(&kit, &add, 1u + (next_random(rng) % 500u));
        return;
    }
    note = (evtake_mark_note){.starts = (next_random(rng) & 1u) == 0 ? EVTAKE_NOTE_KEY : next_random(rng) % 10u,
                              .system = EVTAKE_TALLY + 1u,
                              .reserved = 0,
                              .spare = 0};
    evtake_kit_mark(&kit, &note, 1u + (next_random(rng) % 500u));
}

static void pick_batch(uint64_t *rng) {
    evtake_desk_batch batch = {.key = next_random(rng) % 100u,
                               .lines = (uint32_t)(next_random(rng) % (EVTAKE_BATCH_LINES + 1u)),
                               .replies = (uint32_t)(next_random(rng) % (EVTAKE_LINE_REPLIES + 1u))};
    evtake_kit_batch(&kit, &batch);
}

static void pick_input(uint64_t *rng, uint64_t seq) {
    uint64_t pick = next_random(rng) % 8u;
    int64_t time_us = (next_random(rng) & 7u) == 0 ? INT64_MIN : (int64_t)(1700000000 + (next_random(rng) % 9999u));
    if (pick < 2u) pick_ask(rng);
    else if (pick < 4u) pick_routed(rng, pick);
    else if (pick < 6u) pick_batch(rng);
    else if (pick == 6u) evtake_kit_refusal(&kit, 1u + (next_random(rng) % 500u));
    else evtake_kit_started(&kit, (uint16_t)(next_random(rng) % 2u), 1u + (next_random(rng) % 99u));
    kit.input.head.seq = seq;
    kit.input.head.time_us = time_us;
}

static bool one_random_step(uint64_t *rng, uint64_t *seq) {
    uint32_t step_len;
    evtake_kit_reset_area(&kit);
    pick_input(rng, *seq);
    evtake_kit_save(&kit, &before);
    if (evtake_kit_run(&kit) != EVSTEP_DONE) return false;
    step_len = kit.step_result.bytes;
    memcpy(sample, kit.area.bytes, step_len);
    evtake_kit_save(&kit, &after_run);
    evtake_kit_restore(&kit, &before);
    if (evtake_kit_take(&kit, sample, step_len, &kit.report) != EVTAKE_OK) return false;
    if (!evtake_kit_same(&kit, &after_run) || !evtake_kit_guards_hold(&kit)) return false;
    if (kit.report.records != kit.step_result.records || kit.report.bytes != step_len) return false;
    *seq = kit.report.next_seq;
    return true;
}

static void t_a_taken_step_equals_a_run_step(ctest_t *test) {
    uint64_t rng = 0x5EED1574CAFEBABEu;
    uint64_t seq = 1;
    uint32_t most_records = 0;
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    for (uint32_t step = 0; step < RANDOM_STEPS; step++) {
        CHECK(test, one_random_step(&rng, &seq));
        if (kit.report.records > most_records) most_records = kit.report.records;
    }
    CHECK(test, most_records == BIGGEST_CASCADE);
}

static bool accepted_records_valid(const unsigned char *bytes, uint32_t len) {
    uint32_t offset = 0;
    uint32_t index = 0;
    while (offset < len) {
        rawfile_record record;
        const evplan_kind *row;
        if (!rawfile_parse(bytes + offset, len - offset, offset, &record)) return false;
        row = evplan_kind_of(&kit.plan, EVTAKE_FRONT, record.head.kind);
        if (row == NULL) return false;
        if (index > 0 && evcat_layout(row->entry, record.payload, record.head.len) != EVCAT_VALID) return false;
        if (index > 0 && evcat_values(row->entry, record.payload, record.head.len) != EVCAT_VALID) return false;
        offset += record.size;
        index++;
    }
    return true;
}

static bool check_flipped_byte(uint32_t len, uint32_t byte_index, uint32_t owner_offset, bool reseal) {
    evtake_rc result;
    memcpy(kit.incoming, sample, len);
    kit.incoming[byte_index] ^= 0x55;
    if (reseal) (void)rawfile_seal(kit.incoming + owner_offset, len - owner_offset);
    evtake_kit_restore(&kit, &before);
    result = evtake_kit_take(&kit, kit.incoming, len, &kit.report);
    if (result != EVTAKE_OK) return evtake_kit_same(&kit, &before) && evtake_kit_guards_hold(&kit);
    if (!reseal) return false;
    return accepted_records_valid(kit.area.bytes, len);
}

static uint32_t record_start_of(uint32_t len, uint32_t byte_index) {
    uint32_t offset = 0;
    while (offset < len) {
        rawfile_record record;
        if (!rawfile_parse(sample + offset, len - offset, offset, &record)) return 0;
        if (byte_index < offset + record.size) return offset;
        offset += record.size;
    }
    return 0;
}

static void t_one_wrong_byte_changes_nothing(ctest_t *test) {
    uint32_t len = evtake_kit_make_sample(&kit, sample, sizeof sample);
    evtake_kit_save(&kit, &before);
    CHECK(test, len > 0);
    for (uint32_t byte_index = 0; byte_index < len; byte_index++) {
        uint32_t owner = record_start_of(len, byte_index);
        CHECK(test, check_flipped_byte(len, byte_index, owner, false));
        CHECK(test, check_flipped_byte(len, byte_index, owner, true));
    }
}

CTEST_SUITE("evtake_step",
            {"a_taken_step_equals_a_run_step", t_a_taken_step_equals_a_run_step},
            {"one_wrong_byte_changes_nothing", t_one_wrong_byte_changes_nothing})
