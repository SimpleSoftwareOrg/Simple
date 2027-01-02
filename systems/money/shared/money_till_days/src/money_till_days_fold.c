#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/shared/money_till_days/src/money_till_days_glue.h"

_Static_assert(MONEY_NIGHT_MAX - MONEY_TILL_DAYS_FIRST <= MONEY_TILL_DAYS_MAX_OFFSET,
               "every catalog day from MONEY_TILL_DAYS_FIRST fits in 15 bits");
_Static_assert(MONEY_TILL_DAYS_MAX_OFFSET * MONEY_TILL_DAYS_STATES + 1u <= UINT16_MAX,
               "every packed day fits in 16 bits");

static void refuse(money_till_days_table *table) {
    if (table->n_refused != UINT32_MAX) table->n_refused++;
}

static bool numbered(const money_till_days_table *table, uint32_t fact) {
    return fact > table->last_fact && fact <= MONEY_COSTS_FACT_MAX;
}

static bool day_fact_holds(const money_costs_day_set *said) {
    bool state = said->state == MONEY_COSTS_DAY_IS_TILL || said->state == MONEY_COSTS_DAY_IS_NIGHT;
    uint32_t reserved = 0;
    for (size_t index = 0; index < sizeof said->reserved; index++) reserved |= said->reserved[index];
    return state && reserved == 0 && said->day >= MONEY_TILL_DAYS_FIRST && said->day <= MONEY_NIGHT_MAX;
}

static uint32_t clamped_count(const money_till_days_table *table) {
    return table->n_days < MONEY_TILL_DAYS_CAP ? table->n_days : MONEY_TILL_DAYS_CAP;
}

static bool find_day(const money_till_days_table *table, uint32_t offset, uint32_t count, uint32_t *place) {
    uint32_t low = 0;
    uint32_t high = count;
    while (low < high) {
        uint32_t middle = low + ((high - low) >> 1u);
        uint32_t held = (uint32_t)table->days[middle] / MONEY_TILL_DAYS_STATES;
        if (held < offset) low = middle + 1u;
        else if (held > offset) high = middle;
        else {
            *place = middle;
            return true;
        }
    }
    *place = low;
    return false;
}

static void insert_day(money_till_days_table *table, uint32_t index, uint32_t count, uint16_t packed) {
    if (index < count) {
        memmove(&table->days[index + 1u], &table->days[index], (count - index) * sizeof table->days[0]);
    }
    table->days[index] = packed;
    table->n_days = count + 1u;
}

static bool keep_day(money_till_days_table *table, const money_costs_day_set *said) {
    uint32_t offset = (uint32_t)(said->day - MONEY_TILL_DAYS_FIRST);
    uint32_t count = clamped_count(table);
    uint32_t packed = offset * MONEY_TILL_DAYS_STATES + (said->state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u);
    uint32_t index = 0;
    if (find_day(table, offset, count, &index)) {
        table->days[index] = core_low_u16(packed);
        return true;
    }
    if (count >= MONEY_TILL_DAYS_CAP) return false;
    insert_day(table, index, count, core_low_u16(packed));
    return true;
}

void money_till_days_table_on_day_set(money_till_days_table *table, const ev_head *head,
                                      const money_costs_day_set *said) {
    (void)head;
    if (!numbered(table, said->fact) || !day_fact_holds(said) || !keep_day(table, said)) {
        refuse(table);
        return;
    }
    table->last_fact = said->fact;
}

bool money_till_day_is_till(const money_till_days_table *state, int32_t day) {
    uint32_t offset;
    uint32_t index = 0;
    if (state == NULL || day < MONEY_TILL_DAYS_FIRST) return false;
    if (day > MONEY_TILL_DAYS_FIRST + MONEY_TILL_DAYS_MAX_OFFSET) return false;
    offset = (uint32_t)(day - MONEY_TILL_DAYS_FIRST);
    if (!find_day(state, offset, clamped_count(state), &index)) return false;
    return (state->days[index] & 1u) == 0u;
}
