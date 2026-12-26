#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/tests/wide.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { ROW_BYTES = 6, MOST_ROWS = 4, FUZZ_PAGES = 24, GIVE_EVERY = 16 };

static bool pair_open;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t offset_of(const uint8_t *row) {
    static const uint32_t into[4] = {0, WIDE_PAGE - 1, 77, 2048};
    uint32_t page = row[1] % FUZZ_PAGES;
    if (row[1] >= 250) return WIDE_BYTES - 1u - row[2];
    return page * WIDE_PAGE + (into[row[2] % 4u] + row[3]) % WIDE_PAGE;
}

static wide_order order_of(const uint8_t *row) {
    return (wide_order){.act = row[0] % (WIDE_HIGH + 1u), .place = (row[0] >> 3) % WIDE_STATES,
                        .offset = offset_of(row), .value = row[4] % 3u};
}

static bool same(const evstep_result *left, const evstep_result *right) {
    return left->reason == right->reason && left->instance == right->instance && left->kind == right->kind &&
           left->records == right->records && left->at_seq == right->at_seq && left->next_seq == right->next_seq;
}

static void step_both(const wide_order *order) {
    unsigned char *place = &evtest_wide_states[order->place].bytes[order->offset];
    unsigned char kept = *place;
    evstep_result helped;
    evstep_result plain;
    evstep_rc with = evtest_wide_pair_step(order, true, &helped);
    unsigned char written = *place;
    *place = kept;
    require(evtest_wide_pair_step(order, false, &plain) == with);
    require(same(&helped, &plain) && *place == written);
}

static void between_steps(const uint8_t *row) {
    unsigned char *state = evtest_wide_states[(row[0] >> 3) % WIDE_STATES].bytes;
    if (row[5] % GIVE_EVERY == 0) memset(state + (uint32_t)(row[1] % FUZZ_PAGES) * WIDE_PAGE, 0, 3 * WIDE_PAGE);
    if (row[5] % GIVE_EVERY == 1) state[(uint32_t)row[1] * WIDE_PAGE + row[2]] = row[3];
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t rows = size / ROW_BYTES;
    if (!pair_open) pair_open = evtest_wide_pair_open();
    require(pair_open);
    for (size_t index = 0; index < rows && index < MOST_ROWS; index++) {
        const uint8_t *row = data + index * ROW_BYTES;
        wide_order order = order_of(row);
        between_steps(row);
        step_both(&order);
    }
    return 0;
}
