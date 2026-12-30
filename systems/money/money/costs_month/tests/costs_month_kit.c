#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_month/tests/costs_month_kit.h"

costs_month_goods kit_goods;

static costs_month_scratch kit_scratch;
static costs_month kit_answer;

void kit_month_reset(void) {
    costs_night_kit_reset();
    memset(&kit_goods, 0, sizeof kit_goods);
    kit_goods.known = true;
}

uint32_t kit_month_line(uint8_t result, int64_t cents) {
    uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_MONTH, result);
    if (cents != 0 && kit_rate(line, cents, 0) == 0) return 0;
    return line;
}

void kit_night_income(int32_t day, uint8_t event, int64_t bar) {
    if (event != 0) kit_event(event, day, 1);
    kit_sales(day, bar, 0, 0);
}

const costs_month *kit_month(int32_t first, int32_t tonight) {
    costs_month_input input = {&kit_book, &kit_venue, &kit_sales_state, kit_goods, first, tonight};
    costs_month_reckon(&input, &kit_scratch, &kit_answer);
    return &kit_answer;
}

const costs_month_night *kit_night_row(const costs_month *month, int32_t day) {
    static const costs_month_night none;
    for (uint32_t index = 0; index < month->n_nights; index++)
        if (month->night[index].day == day) return &month->night[index];
    return &none;
}

const costs_night_row *kit_month_row(const costs_month *month, uint32_t line) {
    static const costs_night_row none;
    for (uint32_t index = 0; index < month->n_rows; index++)
        if (month->row[index].line == line) return &month->row[index];
    return &none;
}
