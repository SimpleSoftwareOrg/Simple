#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

_Static_assert(sizeof(((costs_book *)0)->days) + sizeof(((costs_book *)0)->n_days) <= 1000,
               "the day table fits in 1000 bytes");

static const uint32_t costs_day_states = 2u;

uint8_t costs_day_said(const costs_book *book, int32_t day) {
    uint32_t wanted;
    uint32_t count;
    if (book == NULL || day < MONEY_COSTS_DAYS_FIRST) return 0;
    if (day > MONEY_COSTS_DAYS_FIRST + MONEY_COSTS_DAYS_MAX_OFFSET) return 0;
    wanted = (uint32_t)(day - MONEY_COSTS_DAYS_FIRST);
    count = book->n_days < COSTS_DAYS_CAP ? book->n_days : COSTS_DAYS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if ((uint32_t)(book->days[index] / costs_day_states) == wanted) {
            return (book->days[index] & 1u) != 0u ? MONEY_COSTS_DAY_IS_NIGHT : MONEY_COSTS_DAY_IS_TILL;
        }
    }
    return 0;
}
