#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/view/opening/opening.h"

enum { STEP_BYTES = 4, PEOPLE = 3, THINGS = 3, NUMBERS = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void opening_require(bool holds) {
    if (!holds) abort();
}

static bool opening_number_held(const opening_slot *slots, uint64_t number) {
    for (size_t index = 0; index < OPENING_SLOTS; index++) {
        if (slots[index].state != OPENING_NONE && slots[index].number == number) return true;
    }
    return false;
}

static uint32_t opening_busy(const opening_slot *slots, int64_t now_s) {
    uint32_t busy = 0;
    for (size_t index = 0; index < OPENING_SLOTS; index++) busy += slots[index].state != OPENING_NONE && now_s < slots[index].until_s;
    return busy;
}

static void opening_step(opening_slot *slots, const uint8_t *step, int64_t now_s) {
    static const char *const things[THINGS] = {"a", "a/2", "b"};
    opening_key key = {(uint32_t)(step[1] % PEOPLE), (uint16_t)(step[1] / PEOPLE % 2), core_str_from_cstr(things[step[2] % THINGS])};
    uint64_t number = 1U + step[3] % NUMBERS;
    if (step[0] % 3 == 0) {
        uint64_t given = opening_ask(slots, &key, number, now_s);
        opening_require(given == number || (given == 0 && (opening_number_held(slots, number) || opening_busy(slots, now_s) == OPENING_SLOTS)));
    } else if (step[0] % 3 == 1) {
        opening_answered(slots, number, step[2] % 2 == 0, now_s);
    } else {
        uint8_t state = opening_take(slots, &key, now_s);
        if (state == OPENING_STORED || state == OPENING_REFUSED) opening_require(opening_take(slots, &key, now_s) == OPENING_NONE);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static opening_slot slots[OPENING_SLOTS];
    int64_t now_s = 1000;
    for (size_t index = 0; index < OPENING_SLOTS; index++) slots[index] = (opening_slot){0};
    for (size_t offset = 0; offset + STEP_BYTES <= size; offset += STEP_BYTES) {
        now_s += data[offset] / 16 - (data[offset] % 16 == 0 ? 20 : 0);
        opening_step(slots, data + offset, now_s);
    }
    return 0;
}
