#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_audit/tests/cases_audit_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, PEOPLE = 4, OUTCOMES = 4, REPEAT = 24, STEPS = 8, HOURS = 40 };

static cases_audit_book state;

static void step(const uint8_t *data) {
    cases_viewed event = {.person = data[0] % PEOPLE, .case_id = data[1], .profile = data[2], .action = data[3],
                          .outcome = (uint8_t)(1u + data[4] % OUTCOMES), .caller = 1};
    int64_t time_us = (int64_t)(data[5] % HOURS) * 3600000000;
    for (uint32_t index = 0; index < REPEAT; index++) {
        if (!audit_kit_seen(&state, time_us + index, &event)) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&state, 0, sizeof state);
    for (size_t place = 0; place + STEP_BYTES <= size && place < (size_t)STEP_BYTES * STEPS; place += STEP_BYTES) step(data + place);
    if (!audit_kit_sound(&state)) abort();
    return 0;
}
