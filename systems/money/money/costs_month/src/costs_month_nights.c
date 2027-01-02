#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_month/src/costs_month_part.h"

static bool is_real(const costs_night_row *row) {
    return (row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) == 0 || row->cents != 0;
}

static bool has_real_cost(const costs_night *night) {
    for (uint32_t index = 0; index < night->n_rows; index++) {
        if (!night->row[index].below && is_real(&night->row[index])) return true;
    }
    return false;
}

static void keep_below_only(costs_month *out, const costs_night *reckoned) {
    for (uint32_t index = 0; index < reckoned->n_rows; index++) {
        const costs_night_row *row = &reckoned->row[index];
        if (!row->below || !is_real(row)) continue;
        if (row->why == COSTS_NIGHT_WHY_OVERFLOW) out->gaps |= COSTS_MONTH_GAP_OVERFLOW;
        costs_month_add_below(out, row);
    }
}

static bool sold(const costs_month_input *input, int32_t day) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(input->sales, day);
    return sales != NULL && sales->source != MONEY_SOURCE_NONE;
}

static void fill_night(costs_month_night *night, const costs_night *reckoned) {
    night->gross_cents = reckoned->income.gross_cents;
    night->net_cents = reckoned->income.state == COSTS_NIGHT_SALES_KNOWN ? reckoned->income.net_cents : 0;
    night->cost_cents = reckoned->cost_cents;
    night->left_cents = reckoned->left_known ? reckoned->left_cents : 0;
    night->left_known = reckoned->left_known;
    night->missing = reckoned->n_unknown + reckoned->n_loose + reckoned->n_loose_unlisted;
    night->reasons = reckoned->reasons;
    night->income_state = reckoned->income.state;
    night->estimated = reckoned->n_estimated != 0;
}

static void note_tips(const costs_month_input *input, costs_month *out, const costs_month_night *night) {
    const money_sales_shared_night *sales = money_sales_shared_night_of(input->sales, night->day);
    const bool came = sold(input, night->day);
    if (!night->took_place) return;
    if (came && sales->source != MONEY_SOURCE_TOTALS) out->n_tips_known++;
    if (!came || sales->source == MONEY_SOURCE_TOTALS) out->n_tips_unknown++;
}

static void note_final(const costs_month_input *input, costs_month *out, costs_month_night *night) {
    night->final = !sold(input, night->day) || money_sales_shared_night_final(input->sales, night->day);
    if (night->final) return;
    out->gaps |= COSTS_MONTH_GAP_NOT_FINAL;
    out->n_not_final++;
}

static void note_sales(const costs_month_input *input, costs_month *out, costs_month_night *night) {
    note_tips(input, out, night);
    note_final(input, out, night);
}

static uint16_t gaps_of(const costs_month_night *night) {
    uint16_t gaps = 0;
    if (night->income_state == COSTS_NIGHT_SALES_NO_VAT) gaps |= COSTS_MONTH_GAP_NO_VAT;
    if (night->income_state == COSTS_NIGHT_SALES_ABSENT && night->took_place) gaps |= COSTS_MONTH_GAP_NO_SALES;
    if (night->missing != 0) gaps |= COSTS_MONTH_GAP_NIGHT_COST;
    if ((night->reasons & COSTS_NIGHT_LEFT_LIMIT) != 0) gaps |= COSTS_MONTH_GAP_LIMIT;
    if ((night->reasons & COSTS_NIGHT_LEFT_OVERFLOW) != 0) gaps |= COSTS_MONTH_GAP_OVERFLOW;
    return gaps;
}

static uint16_t note_rows(costs_month *out, const costs_night *reckoned) {
    uint16_t gaps = reckoned->cost_known ? 0 : COSTS_MONTH_GAP_OVERFLOW;
    out->n_unknown_rows += reckoned->n_unknown;
    for (uint32_t index = 0; index < reckoned->n_rows; index++) {
        const costs_night_row *row = &reckoned->row[index];
        if (row->why == COSTS_NIGHT_WHY_OVERFLOW) gaps |= COSTS_MONTH_GAP_OVERFLOW;
        if (row->below) costs_month_add_below(out, row);
    }
    return gaps;
}

static void keep_night(costs_month *out, const costs_night *reckoned) {
    const costs_month_night *night = &out->night[out->n_nights];
    uint16_t gaps = gaps_of(night);
    out->n_nights++;
    gaps |= note_rows(out, reckoned);
    out->gaps |= gaps;
    if (gaps != 0) out->n_incomplete++;
    if (night->took_place && night->income_state != COSTS_NIGHT_SALES_ABSENT) out->n_with_income++;
    if (night->estimated) out->estimated = true;
    costs_month_add(out, &out->gross_cents, reckoned->income.gross_cents);
    costs_month_add(out, &out->net_cents, night->net_cents);
    costs_month_add(out, &out->tip_cents, reckoned->income.tip_cents);
    costs_month_add(out, &out->night_cents, night->cost_cents);
}

static bool still_to_come(const costs_month_input *input, const costs_month_scratch *scratch, int32_t day) {
    return day == input->tonight && !sold(input, day) && scratch->gathered.n_live != 0;
}

static void mark_day(costs_month_night *night, const costs_month_input *input, const costs_month_scratch *scratch, int32_t day) {
    night->day = day;
    night->only_till = !night->took_place && scratch->gathered.n_events == 0 &&
                       costs_day_said(input->book, day) == MONEY_COSTS_DAY_IS_TILL;
}

__attribute__((noinline)) static void take_day(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out, int32_t day) {
    costs_night_input one = {.book = input->book, .venue = input->venue, .sales = input->sales, .picked = &scratch->picked, .day = day};
    costs_month_night *night = &out->night[out->n_nights];
    costs_night_reckon(&one, &scratch->gathered, &scratch->reckoned);
    if (still_to_come(input, scratch, day)) {
        out->n_to_come++;
        costs_month_take_ahead(input, scratch, out, day);
        return;
    }
    const bool held = costs_night_took_place(&one, &scratch->gathered);
    if (!held && !sold(input, day) && !has_real_cost(&scratch->reckoned)) {
        keep_below_only(out, &scratch->reckoned);
        return;
    }
    night->took_place = held;
    mark_day(night, input, scratch, day);
    fill_night(night, &scratch->reckoned);
    note_sales(input, out, night);
    keep_night(out, &scratch->reckoned);
}

void costs_month_take_nights(const costs_month_input *input, costs_month_scratch *scratch, costs_month *out) {
    int32_t last = costs_month_last(input->first);
    uint32_t to_come = costs_month_live_days_after(input, last);
    for (int32_t day = last; day >= input->first; day--) {
        if (day <= input->tonight) {
            take_day(input, scratch, out, day);
            continue;
        }
        if ((to_come >> ((day - input->first) % COSTS_MONTH_NIGHTS_CAP) & 1) != 0) out->n_to_come++;
        costs_month_take_ahead(input, scratch, out, day);
    }
}
