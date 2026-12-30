#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_WHOLE = 10000 };

static const int64_t COSTS_NIGHT_SALES_MAX = 100000000000000;
static const int64_t COSTS_NIGHT_ROUND_HALF = 2;

static bool too_much(int64_t cents) {
    return cents > COSTS_NIGHT_SALES_MAX || cents < -COSTS_NIGHT_SALES_MAX;
}

static int64_t without_vat(int64_t gross, uint16_t vat) {
    int64_t whole = (int64_t)COSTS_NIGHT_WHOLE + vat;
    int64_t scaled = gross * COSTS_NIGHT_WHOLE;
    return (scaled + (scaled < 0 ? -whole : whole) / COSTS_NIGHT_ROUND_HALF) / whole;
}

void costs_night_take_till(costs_night_till *till, int64_t gross, uint16_t vat, bool said) {
    till->gross_cents = gross;
    till->vat = said ? vat : 0;
    till->net_known = said || gross == 0;
    till->net_cents = said ? without_vat(gross, vat) : 0;
}

static void take_tills(const money_sales_shared_night *sales, const costs_income *vat, costs_night_income *income) {
    costs_night_take_till(&income->till[COSTS_NIGHT_BAR], sales->bar_cents, vat->bar_vat, (vat->said & MONEY_COSTS_INCOME_BAR) != 0);
    costs_night_take_till(&income->till[COSTS_NIGHT_DOOR], sales->door_cents, vat->door_vat, (vat->said & MONEY_COSTS_INCOME_DOOR) != 0);
    costs_night_take_till(&income->till[COSTS_NIGHT_OTHER], sales->other_reg_cents, vat->other_vat,
              (vat->said & MONEY_COSTS_INCOME_OTHER) != 0);
}

void costs_night_take_income(const costs_night_input *input, costs_night *out) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(input->sales, input->day);
    costs_night_income *income = &out->income;
    costs_income vat = costs_income_vat(input->book, input->day);
    if (sales == NULL || sales->source == MONEY_SOURCE_NONE) return;
    if (too_much(sales->bar_cents) || too_much(sales->door_cents) || too_much(sales->other_reg_cents) ||
        too_much(sales->tip_cents)) {
        out->reasons |= COSTS_NIGHT_LEFT_OVERFLOW;
        return;
    }
    take_tills(sales, &vat, income);
    income->tip_cents = sales->tip_cents;
    income->state = COSTS_NIGHT_SALES_KNOWN;
    for (uint32_t till = 0; till < COSTS_NIGHT_TILLS; till++) {
        income->gross_cents += income->till[till].gross_cents;
        income->net_cents += income->till[till].net_cents;
        if (!income->till[till].net_known) income->state = COSTS_NIGHT_SALES_NO_VAT;
    }
    if (income->state != COSTS_NIGHT_SALES_KNOWN) income->net_cents = 0;
}
