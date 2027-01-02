#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_fill/src/costs_fill_part.h"

static const int64_t costs_fill_round_half = 2;

static bool all_rates_zero_vat(const costs_book *book, uint32_t line) {
    bool found = false;
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->amount_days == 0u) continue;
        if (!costs_rate_stands(book, rate)) continue;
        if (rate->vat != 0u) return false;
        found = true;
    }
    return found;
}

static bool refuse_rate_conflict(costs_fill_call *call, uint32_t index, const costs_fit_rate *rate) {
    uint32_t line = call->state->rows[index].line;
    if (rate->two_amount) {
        costs_fill_refuse_row(call, index, line, "has two rates on this night; give amount.");
        return true;
    }
    if (rate->two_vat) {
        costs_fill_refuse_row(call, index, line, "has two rates with different VAT on this night; use set_cost.");
        return true;
    }
    if (rate->two_paid) {
        costs_fill_refuse_row(call, index, line, "has two rates with different payment ways on this night; use set_cost.");
        return true;
    }
    return false;
}

static costs_fit_ask ask_for_row(const costs_fill_call *call, const costs_fill_row *row, bool use_gap_day) {
    return (costs_fit_ask){.book = call->work.input->book,
                           .venue = call->work.input->venue,
                           .only_event = !use_gap_day && row->has_event ? row->said.event : NULL,
                           .line = row->line,
                           .day = use_gap_day ? row->gap_day : row->day,
                           .month_last = call->last};
}

static bool multiply_quarters(uint32_t number, int64_t unit_amount, int64_t *cents) {
    int64_t product = 0;
    int64_t half = MONEY_COSTS_QUARTERS / costs_fill_round_half;
    int64_t rounded;
    if (__builtin_mul_overflow((int64_t)number, unit_amount, &product)) return false;
    rounded = (product + (product < 0 ? -half : half)) / MONEY_COSTS_QUARTERS;
    if (rounded > MONEY_COSTS_CENTS_MAX || rounded < -MONEY_COSTS_CENTS_MAX) return false;
    *cents = rounded;
    return true;
}

static bool apply_fit_rate(costs_fill_call *call, uint32_t index, costs_enter_call *sub, const costs_fit_rate *rate) {
    costs_fill_row *row = &call->state->rows[index];
    if (refuse_rate_conflict(call, index, rate)) return false;
    if (rate->from == COSTS_FIT_FROM_NONE) {
        costs_fill_refuse_row(call, index, row->line, "has no rate; give amount.");
        return false;
    }
    row->rate_nearest = rate->from != COSTS_FIT_FROM_STANDING;
    row->nearest_day = rate->since_day;
    sub->said.vat = rate->vat;
    sub->said.paid = rate->paid;
    return true;
}

static bool resolve_by_number(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    costs_fill_row *row = &call->state->rows[index];
    costs_fit_ask ask = ask_for_row(call, row, row->from_gap_usual);
    costs_fit_result fit;
    int64_t amount = 0;
    if (row->how == MONEY_COSTS_PER_MONTH || row->how == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_fill_refuse_row(call, index, row->line, "is not counted by number; give amount.");
        return false;
    }
    fit = costs_gaps_fit(&ask);
    if (!apply_fit_rate(call, index, sub, &fit.rate)) return false;
    if (row->from_gap_usual) return true;
    if (!multiply_quarters(sub->said.number, fit.rate.amount, &amount)) {
        costs_fill_refuse_row(call, index, row->line, "number times rate is above the limit.");
        return false;
    }
    sub->said.amount_cents = amount;
    return true;
}

static bool resolve_by_amount(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    const costs_book *book = call->work.input->book;
    costs_fill_row *row = &call->state->rows[index];
    costs_fit_ask ask = ask_for_row(call, row, false);
    costs_fit_result fit;
    if (sub->old != NULL) {
        sub->said.vat = sub->old->said.vat;
        sub->said.paid = sub->old->said.paid;
        return true;
    }
    fit = costs_gaps_fit(&ask);
    if (fit.rate.from == COSTS_FIT_FROM_STANDING) {
        if (refuse_rate_conflict(call, index, &fit.rate)) return false;
        sub->said.vat = fit.rate.vat;
        sub->said.paid = fit.rate.paid;
        return true;
    }
    if (all_rates_zero_vat(book, row->line)) return true;
    costs_fill_refuse_row(call, index, row->line, "vat is not known for this line; use set_cost to give vat.");
    return false;
}

bool costs_fill_resolve_figures(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    return call->state->rows[index].has_number ? resolve_by_number(call, index, sub) : resolve_by_amount(call, index, sub);
}
