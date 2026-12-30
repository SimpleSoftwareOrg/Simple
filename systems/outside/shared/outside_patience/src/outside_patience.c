#include "systems/outside/shared/outside_patience/outside_patience.h"

enum { BITS = 2 };

static const uint32_t TRIES_MASK = 3u;

_Static_assert(OUTSIDE_PATIENCE_OPERATIONS * BITS == 32, "each operation has two bits of the count");
_Static_assert(OUTSIDE_PATIENCE_LONG_TRY - 1 <= 3, "the count of late tries fits two bits");

static uint32_t tries_of(uint32_t late, uint16_t operation) {
    return (late >> ((uint32_t)operation * BITS)) & TRIES_MASK;
}

uint32_t outside_patience_ms(uint32_t late, uint16_t operation, uint32_t long_ms) {
    if (operation >= OUTSIDE_PATIENCE_OPERATIONS || long_ms <= OUTSIDE_PATIENCE_SHORT_MS) return long_ms;
    return tries_of(late, operation) + 1u >= OUTSIDE_PATIENCE_LONG_TRY ? long_ms : (uint32_t)OUTSIDE_PATIENCE_SHORT_MS;
}

uint32_t outside_patience_after(uint32_t late, uint16_t operation, bool is_late) {
    uint32_t others;
    uint32_t tries;
    if (operation >= OUTSIDE_PATIENCE_OPERATIONS) return late;
    others = late & ~(TRIES_MASK << ((uint32_t)operation * BITS));
    tries = tries_of(late, operation) + 1u;
    if (!is_late || tries >= OUTSIDE_PATIENCE_LONG_TRY) return others;
    return others | (tries << ((uint32_t)operation * BITS));
}
