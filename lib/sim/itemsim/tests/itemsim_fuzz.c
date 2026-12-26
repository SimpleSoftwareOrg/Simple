#include "lib/sim/itemsim/itemsim.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FACT_BYTES = 8, FACTS_MOST = 40, DAY_PARTS = 24 };

static itemsim_runner fuzz_runner;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool has_bit(uint8_t byte, uint32_t bit) {
    return ((byte >> bit) & 1u) != 0;
}

static void fill_numbers(itemsim_fact *fact, const uint8_t *bytes) {
    fact->item = bytes[1] % 5u;
    fact->parent = (bytes[1] >> 4) % 4u;
    fact->cause = bytes[2] % 8u;
    fact->step = bytes[2] % 6u;
    fact->ask = bytes[2] % 6u;
    fact->other = (bytes[2] >> 4) % 5u;
    fact->points_back = (bytes[2] >> 6) % 3u;
    fact->paper = (bytes[3] >> 5) % 3u;
    fact->role = bytes[3] % 4u;
    fact->place = (bytes[3] >> 2) % 3u;
    fact->value = (bytes[3] >> 4) % 4u;
    fact->extra = (bytes[3] >> 6) % 4u;
    fact->grant = bytes[3] % 3u;
}

static void fill_words(itemsim_fact *fact, const uint8_t *bytes) {
    fact->stage = bytes[4] % (STAGETABLE_STAGES + 1u);
    fact->table_kind = bytes[5] % (STAGETABLE_KINDS + 1u);
    fact->origin = (bytes[5] >> 4) % 5u;
    fact->close_how = bytes[5] % 8u;
    fact->step_costs = (bytes[5] >> 3) % 3u;
    fact->ask_kind = bytes[4] % 14u;
    fact->ask_answer = bytes[5] % 7u;
    fact->stage_answer = (bytes[5] >> 5) % 2u;
    fact->order_level = (bytes[5] >> 2) % 5u;
    fact->report_kind = bytes[4] % 5u;
    fact->person = (bytes[6] >> 4) % 5u;
    fact->flag_first = has_bit(bytes[6], 0);
    fact->flag_second = has_bit(bytes[6], 1);
    fact->flag_third = has_bit(bytes[6], 2);
    fact->flag_fourth = has_bit(bytes[6], 3);
}

static void fill_fuzz_fact(itemsim_fact *fact, const uint8_t *bytes) {
    memset(fact, 0, sizeof *fact);
    fact->kind = bytes[0] % (ITEMSIM_FACT_KINDS + 1u);
    fact->minute = fuzz_runner.state.minute + bytes[7] % (2u * DAY_PARTS) * (ITEMSIM_DAY_MINUTES / DAY_PARTS);
    fill_numbers(fact, bytes);
    fill_words(fact, bytes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t steps = size / FACT_BYTES < FACTS_MOST ? size / FACT_BYTES : FACTS_MOST;
    uint32_t count = 0;
    itemsim_state_init(&fuzz_runner.state);
    for (size_t index = 0; index < steps; index++) {
        itemsim_fact fact;
        fill_fuzz_fact(&fact, &data[index * FACT_BYTES]);
        if (itemsim_fold(&fuzz_runner.state, &fact, &fuzz_runner) != ITEMSIM_OK) continue;
        fuzz_runner.log[count] = fact;
        count = count + 1u;
        if (itemsim_check_invariants(&fuzz_runner.state) != ITEMSIM_OK) abort();
    }
    itemsim_state_init(&fuzz_runner.replay);
    for (uint32_t index = 0; index < count; index++) {
        if (itemsim_fold(&fuzz_runner.replay, &fuzz_runner.log[index], &fuzz_runner) != ITEMSIM_OK) abort();
        if (itemsim_check_invariants(&fuzz_runner.replay) != ITEMSIM_OK) abort();
    }
    if (memcmp(&fuzz_runner.state, &fuzz_runner.replay, sizeof fuzz_runner.state) != 0) abort();
    return 0;
}
