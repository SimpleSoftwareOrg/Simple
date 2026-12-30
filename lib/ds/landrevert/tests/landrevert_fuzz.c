#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landrevert/landrevert.h"

enum { COUNTS = 6, PLACES = 4, STEPS = 5, BOOLS = 4, FILLED = 5, FIRST_STEP = 6, NOW = 8, BYTES = NOW + sizeof(uint32_t) };
enum { REASONS = 10, NEEDED = 3, DAY = 86400, LATER_BIT = 128 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool bit_of(uint8_t byte, uint32_t bit) {
    return (byte >> bit & 1u) != 0;
}

static uint32_t near_border(uint32_t now_s, uint8_t byte) {
    static const uint32_t steps[STEPS] = {0, 1, DAY - 1, DAY, DAY + 1};
    uint32_t step = steps[byte % STEPS];
    return (byte & LATER_BIT) != 0 ? now_s + step : now_s - step;
}

static landrevert_facts facts_of(const uint8_t bytes[BYTES]) {
    landrevert_facts facts = {.with_it = {bytes[0] % COUNTS, bytes[1] % COUNTS},
                              .without_it = {bytes[2] % COUNTS, bytes[3] % COUNTS},
                              .taken_back = bytes[FILLED] % PLACES,
                              .always_steady = bit_of(bytes[BOOLS], 0),
                              .fits = bit_of(bytes[BOOLS], 1),
                              .nothing_built_on_it = bit_of(bytes[BOOLS], 2),
                              .keeps_layouts = bit_of(bytes[BOOLS], 3),
                              .is_no_taking_back = bit_of(bytes[BOOLS], 4),
                              .never_came_back = bit_of(bytes[BOOLS], 5),
                              .leaves_protected_files = bit_of(bytes[BOOLS], 6)};
    memcpy(&facts.now_s, bytes + NOW, sizeof facts.now_s);
    for (uint32_t index = 0; index < LANDREVERT_A_DAY; index++) {
        facts.taken_back_s[index] = near_border(facts.now_s, bytes[FIRST_STEP + index]);
    }
    return facts;
}

static bool counts_today(const landrevert_facts *facts, uint32_t index) {
    return (uint64_t)facts->taken_back_s[index] + DAY > facts->now_s;
}

static bool is_full(const landrevert_facts *facts) {
    if (facts->taken_back < 2) return false;
    return facts->taken_back > 2 || (counts_today(facts, 0) && counts_today(facts, 1));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t bytes[BYTES] = {0};
    landrevert_facts facts;
    landrevert_answer answer;
    uint32_t failed = 0;
    if (size > 0) memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    facts = facts_of(bytes);
    answer = landrevert_may(&facts);
    const bool fails[REASONS] = {facts.with_it.reds < NEEDED || facts.with_it.greens > 0,
                                 facts.without_it.greens < NEEDED || facts.without_it.reds > 0,
                                 !facts.always_steady,
                                 !facts.fits,
                                 !facts.nothing_built_on_it,
                                 !facts.keeps_layouts,
                                 !facts.is_no_taking_back,
                                 is_full(&facts),
                                 !facts.never_came_back,
                                 !facts.leaves_protected_files};
    for (uint32_t index = 0; index < REASONS; index++) {
        require(((answer.reasons >> index & 1u) != 0) == fails[index]);
        if (fails[index]) failed++;
    }
    require(answer.reasons >> REASONS == 0);
    require(answer.who == (failed == 0 ? LANDREVERT_MACHINE : LANDREVERT_READER));
    return 0;
}
