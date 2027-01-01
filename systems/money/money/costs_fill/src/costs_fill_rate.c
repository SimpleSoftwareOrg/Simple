#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_fill/src/costs_fill_part.h"

static uint8_t paid_of_fact(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        if (book->rate[index].said.fact == fact) return book->rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

typedef struct nearest_pick {
    costs_fill_rate rate;
    int64_t dist;
    bool after;
    bool found;
} nearest_pick;

static int32_t block_after(const costs_book *book, const money_costs_rate_set *rate, int32_t target) {
    int32_t limit = target + 1;
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *other = &book->rate[index].said;
        if (other->line != rate->line || !costs_rate_stands(book, other)) continue;
        if (other->since_day < rate->since_day || other->since_day > target) continue;
        if (other->state == MONEY_COSTS_RATE_IS_ENDED || (other->none_days & rate->amount_days) != 0u) {
            if (other->since_day < limit) limit = other->since_day;
        }
    }
    return limit;
}

static bool day_matches_rate(const money_costs_rate_set *rate, int32_t day, int32_t target, int32_t *best_day,
                             int64_t *dist) {
    uint32_t bit = 1u << (costs_weekday(day) % MONEY_COSTS_WEEKDAYS);
    if ((rate->amount_days & bit) == 0u) return false;
    *best_day = day;
    *dist = day >= target ? (int64_t)day - target : (int64_t)target - day;
    return true;
}

static bool closest_day_of(const money_costs_rate_set *rate, int32_t target, int32_t limit, int32_t *best_day,
                           int64_t *dist) {
    int32_t anchor = rate->since_day > target ? rate->since_day : (limit <= target ? limit - 1 : target);
    if (anchor < rate->since_day) return false;
    for (int32_t delta = 0; delta < COSTS_FILL_WEEK; delta++) {
        if ((anchor + delta < limit || rate->since_day > target) &&
            day_matches_rate(rate, anchor + delta, target, best_day, dist)) {
            return true;
        }
        if (delta > 0 && anchor - delta >= rate->since_day &&
            day_matches_rate(rate, anchor - delta, target, best_day, dist)) {
            return true;
        }
    }
    return false;
}

static bool pick_better(const nearest_pick *pick, int64_t dist, bool after, const money_costs_rate_set *rate) {
    if (!pick->found) return true;
    if (dist != pick->dist) return dist < pick->dist;
    if (after != pick->after) return after;
    if (rate->since_day != pick->rate.since_day) return rate->since_day > pick->rate.since_day;
    return rate->fact > pick->rate.fact;
}

static void consider_rate(const costs_book *book, const money_costs_rate_set *rate, int32_t day, nearest_pick *pick) {
    int32_t matched = 0;
    int64_t dist = 0;
    int32_t limit = rate->since_day <= day ? block_after(book, rate, day) : day + 1;
    uint8_t wd;
    if (!closest_day_of(rate, day, limit, &matched, &dist)) return;
    if (!pick_better(pick, dist, matched >= day, rate)) return;
    wd = costs_weekday(matched) % MONEY_COSTS_WEEKDAYS;
    pick->rate = (costs_fill_rate){.amount = rate->amounts[wd], .since_day = rate->since_day, .fact = rate->fact,
                                   .vat = rate->vat, .paid = rate->paid, .kind = COSTS_RATE_AMOUNT,
                                   .estimated = rate->estimated != 0};
    pick->dist = dist;
    pick->after = matched >= day;
    pick->found = true;
}

static bool series_fits(const money_costs_rate_set *rate, const uint8_t series[MONEY_COSTS_ID_BYTES], bool any) {
    return any || costs_no_id(rate->series) || costs_same_id(rate->series, series);
}

static bool nearest_pass(const costs_book *book, const costs_fill_row *row, const uint8_t series[MONEY_COSTS_ID_BYTES],
                         nearest_pick *pick) {
    for (uint32_t pass = 0; pass < 2u; pass++) {
        for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
            const money_costs_rate_set *rate = &book->rate[index].said;
            if (rate->line != row->line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->amount_days == 0u) continue;
            if (!series_fits(rate, series, pass == 1u) || !costs_rate_stands(book, rate)) continue;
            consider_rate(book, rate, row->day, pick);
        }
        if (pick->found) return true;
    }
    return false;
}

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

static void first_series(costs_enter_call *sub, uint8_t series[MONEY_COSTS_ID_BYTES]) {
    costs_night_cursor cursor = {.step = 0};
    memset(series, 0, MONEY_COSTS_ID_BYTES);
    while (costs_enter_next_event(sub, sub->night, &cursor)) {
        const costs_night_event *met = &sub->room->met;
        bool meant = costs_no_id(sub->said.event) ? !met->cancelled : costs_same_id(met->held.identity, sub->said.event);
        if (!meant) continue;
        memcpy(series, met->held.series, MONEY_COSTS_ID_BYTES);
        return;
    }
}

static bool nearest_rate_for(costs_fill_call *call, uint32_t index, costs_enter_call *sub, costs_fill_rate *used) {
    costs_fill_row *row = &call->state->rows[index];
    uint8_t series[MONEY_COSTS_ID_BYTES];
    nearest_pick pick = {0};
    first_series(sub, series);
    if (!nearest_pass(call->work.input->book, row, series, &pick)) {
        costs_fill_refuse_row(call, index, row->line, "has no rate; give amount.");
        return false;
    }
    *used = pick.rate;
    row->rate_nearest = true;
    row->nearest_day = pick.rate.since_day;
    return true;
}

static bool pick_rate_for_number(costs_fill_call *call, uint32_t index, costs_enter_call *sub, costs_fill_rate *used) {
    costs_enter_rate_search today = costs_enter_rate_of_night(sub);
    if (today.two) {
        costs_fill_refuse_row(call, index, call->state->rows[index].line, "has two rates on this night; give amount.");
        return false;
    }
    if (today.rate.kind != COSTS_RATE_AMOUNT) return nearest_rate_for(call, index, sub, used);
    *used = (costs_fill_rate){.amount = today.rate.amount, .since_day = today.rate.since_day, .fact = today.rate.fact,
                              .vat = today.rate.vat, .paid = paid_of_fact(call->work.input->book, today.rate.fact),
                              .kind = today.rate.kind};
    return true;
}

static bool resolve_by_number(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    costs_fill_row *row = &call->state->rows[index];
    costs_fill_rate used = {0};
    int64_t amount;
    if (row->how == MONEY_COSTS_PER_MONTH || row->how == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_fill_refuse_row(call, index, row->line, "is not counted by number; give amount.");
        return false;
    }
    if (!pick_rate_for_number(call, index, sub, &used)) return false;
    amount = costs_enter_quarters_at(sub->said.number, used.amount);
    if (amount > MONEY_COSTS_CENTS_MAX || amount < -MONEY_COSTS_CENTS_MAX) {
        costs_fill_refuse_row(call, index, row->line, "number times rate is above the limit.");
        return false;
    }
    sub->said.amount_cents = amount;
    sub->said.vat = used.vat;
    sub->said.paid = used.paid;
    return true;
}

static bool resolve_by_amount(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    const costs_book *book = call->work.input->book;
    costs_enter_rate_search today;
    if (sub->old != NULL) {
        sub->said.vat = sub->old->said.vat;
        sub->said.paid = sub->old->said.paid;
        return true;
    }
    today = costs_enter_rate_of_night(sub);
    if (!today.two && !today.two_vat && today.rate.kind == COSTS_RATE_AMOUNT) {
        sub->said.vat = today.rate.vat;
        sub->said.paid = paid_of_fact(book, today.rate.fact);
        return true;
    }
    if (!today.two && !today.two_vat && all_rates_zero_vat(book, call->state->rows[index].line)) return true;
    costs_fill_refuse_row(call, index, call->state->rows[index].line,
                          "vat is not known for this line; use set_cost to give vat.");
    return false;
}

bool costs_fill_resolve_figures(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    return call->state->rows[index].has_number ? resolve_by_number(call, index, sub) : resolve_by_amount(call, index, sub);
}
