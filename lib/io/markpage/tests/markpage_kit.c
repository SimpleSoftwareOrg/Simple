#include <stddef.h>
#include <string.h>

#include "lib/io/markpage/tests/markpage_kit.h"
#include "lib/sim/testfit/testfit.h"

static uint32_t slow_sum(const unsigned char *bytes, size_t count) {
    uint32_t sum = 0xFFFFFFFFu;
    for (size_t bit = 0; bit < count * 8; bit++) {
        uint32_t next = (sum ^ ((uint32_t)bytes[bit / 8] >> (bit % 8))) & 1u;
        sum = (sum >> 1) ^ (next != 0 ? 0x82F63B78u : 0u);
    }
    return ~sum;
}

static void number_into(unsigned char *bytes, uint32_t size, uint64_t value) {
    for (uint32_t index = 0; index < size; index++) bytes[index] = (value >> (8 * index)) & 0xFFu;
}

static uint64_t number_from(const unsigned char *bytes, uint32_t size) {
    uint64_t value = 0;
    for (uint32_t index = size; index > 0; index--) value = value * 256 + bytes[index - 1];
    return value;
}

void markpage_kit_fill(unsigned char *bytes, uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = testfit_low_u8(first + index);
}

void markpage_kit_place(unsigned char *memory, uint32_t side, const markpage_kit_note *note) {
    unsigned char *place = memory + (size_t)side * MARKPAGE_KIT_SIDE;
    number_into(place + 4, 4, note->count);
    number_into(place + 8, 8, note->number);
    if (note->count > 0) memcpy(place + MARKPAGE_KIT_HEAD, note->bytes, note->count);
    number_into(place, 4, slow_sum(place + 4, 12 + (size_t)note->count));
}

markpage_kit_note markpage_kit_judge(const unsigned char *memory) {
    markpage_kit_note best = {.bytes = NULL};
    for (uint32_t side = 0; side < 2; side++) {
        const unsigned char *place = memory + (size_t)side * MARKPAGE_KIT_SIDE;
        uint64_t count = number_from(place + 4, 4);
        uint64_t number = number_from(place + 8, 8);
        bool fits = count <= 256 && number >> 63 == 0 && number % 2 == side && number > best.number;
        if (fits && slow_sum(place + 4, 12 + count) == number_from(place, 4)) {
            best = (markpage_kit_note){.bytes = place + MARKPAGE_KIT_HEAD, .number = number, .count = count & 0xFFFu};
        }
    }
    return best;
}
