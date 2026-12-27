#include "systems/outside/shared/outside_patience/tests/patiencefx.h"

enum { SHORT_MS = 5000, TIMED_OUT = 3, BEFORE_THE_LONG_TRY = 2 };

static const uint32_t digit_base = 4;

static uint32_t place_of(uint16_t operation) {
    uint32_t place = 1;
    for (uint16_t index = 0; index < operation; index++) place *= digit_base;
    return place;
}

uint32_t patiencefx_limit(uint32_t late, uint16_t operation, uint32_t long_ms) {
    return late / place_of(operation) % digit_base < BEFORE_THE_LONG_TRY ? (uint32_t)SHORT_MS : long_ms;
}

uint32_t patiencefx_next(uint32_t late, uint16_t operation, uint8_t outcome) {
    uint32_t place = place_of(operation);
    uint32_t digit = late / place % digit_base;
    if (outcome == TIMED_OUT && digit < BEFORE_THE_LONG_TRY) return late + place;
    return late - digit * place;
}
