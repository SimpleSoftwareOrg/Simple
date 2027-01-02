#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_fill/src/costs_fill_part.h"

static const int64_t costs_fill_round_half = 2;

enum { COSTS_FILL_VAT_WORDS_BYTES = 96 };

static bool refuse_different_vat(costs_fill_call *call, uint32_t index, uint16_t known_vat) {
    char words[COSTS_FILL_VAT_WORDS_BYTES];
    core_buf_t out;
    core_buf_start(&out, words, sizeof words - 1u);
    costs_words_text(&out, "vat is already known as ");
    costs_words_percent(&out, known_vat);
    costs_words_text(&out, "; leave vat out or match it.");
    words[core_buf_len(&out)] = '\0';
    costs_fill_refuse_row(call, index, call->state->rows[index].line, words);
    return false;
}

static bool row_has_vat(const costs_fill_call *call, uint32_t index) {
    return call->state->rows[index].has_vat || call->has_vat;
}

static uint16_t row_vat_of(const costs_fill_call *call, uint32_t index) {
    const costs_fill_row *row = &call->state->rows[index];
    return row->has_vat ? row->vat : call->vat;
}

static bool defer_vat_mismatch(costs_fill_call *call, uint32_t index, uint16_t known_vat, bool row_vat) {
    if (!row_vat) {
        if (!call->vat_mismatch) {
            call->vat_mismatch = true;
            call->vat_mismatch_row = index;
            call->vat_mismatch_known = known_vat;
        }
        return true;
    }
    if (!call->gap_is_line && !call->state->rows[index].vat_shared_ok) return false;
    if (!call->row_vat_mismatch) {
        call->row_vat_mismatch = true;
        call->row_vat_mismatch_row = index;
        call->row_vat_mismatch_known = known_vat;
    }
    return true;
}

static bool check_given_vat(costs_fill_call *call, uint32_t index, uint16_t known_vat, bool force_check) {
    const costs_fill_row *row = &call->state->rows[index];
    if (!row_has_vat(call, index) || row_vat_of(call, index) == known_vat) return true;
    if (!force_check && call->is_gap && !call->gap_vat_known) {
        if (defer_vat_mismatch(call, index, known_vat, row->has_vat)) return true;
    }
    return refuse_different_vat(call, index, known_vat);
}

bool costs_fill_check_unused_vat(costs_fill_call *call) {
    if (call->row_vat_mismatch && !call->row_vat_used) {
        return refuse_different_vat(call, call->row_vat_mismatch_row, call->row_vat_mismatch_known);
    }
    if (!call->has_vat || call->vat_used) return true;
    if (call->vat_mismatch) return refuse_different_vat(call, call->vat_mismatch_row, call->vat_mismatch_known);
    if (call->is_gap && call->has_any_row_vat) {
        costs_ask_refuse(&call->work, "give the VAT once, at the top or in the rows. Nothing changed.");
        return false;
    }
    return true;
}

static bool refuse_rate_conflict(costs_fill_call *call, uint32_t index, const costs_fit_rate *rate, bool has_old) {
    uint32_t line = call->state->rows[index].line;
    if (rate->two_amount) {
        costs_fill_refuse_row(call, index, line, "has two rates on this night; give amount.");
        return true;
    }
    if (!has_old && rate->two_vat) {
        costs_fill_refuse_row(call, index, line, "has two rates with different VAT on this night; give amount and vat.");
        return true;
    }
    if (!has_old && rate->two_paid) {
        costs_fill_refuse_row(call, index, line, "has two rates with different payment ways on this night; give amount.");
        return true;
    }
    return false;
}

static costs_fit_ask ask_for_row(const costs_fill_call *call, const costs_fill_row *row) {
    return (costs_fit_ask){.book = call->work.input->book,
                           .venue = call->work.input->venue,
                           .only_event = row->has_event ? row->said.event : NULL,
                           .line = row->line,
                           .day = row->day,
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
    if (refuse_rate_conflict(call, index, rate, sub->old != NULL)) return false;
    if (rate->from == COSTS_FIT_FROM_NONE) {
        costs_fill_refuse_row(call, index, row->line, "has no rate; give amount.");
        return false;
    }
    row->rate_nearest = rate->from != COSTS_FIT_FROM_STANDING;
    row->nearest_day = rate->since_day;
    sub->said.vat = sub->old != NULL ? sub->old->said.vat : rate->vat;
    sub->said.paid = sub->old != NULL ? sub->old->said.paid : rate->paid;
    return true;
}

static bool matches_gap_usual(costs_fill_call *call, uint32_t index, const costs_fit_result *fit, int64_t amount) {
    const costs_fill_row *row = &call->state->rows[index];
    int32_t since = fit->rate.since_day > fit->usual.since_day ? fit->rate.since_day : fit->usual.since_day;
    if (fit->usual.said && fit->usual.number == row->said.number && amount == row->said.amount_cents &&
        since == row->gap_since_day) {
        return true;
    }
    costs_fill_refuse_row(call, index, row->line, "the usual suggestion does not fit this night; use fill_costs.");
    return false;
}

static bool resolve_by_number(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    costs_fill_row *row = &call->state->rows[index];
    costs_fit_ask ask = ask_for_row(call, row);
    costs_fit_result fit;
    int64_t amount = 0;
    if (row->how == MONEY_COSTS_PER_MONTH || row->how == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_fill_refuse_row(call, index, row->line, "is not counted by number; give amount.");
        return false;
    }
    fit = costs_gaps_fit(&ask);
    if (!apply_fit_rate(call, index, sub, &fit.rate)) return false;
    if (!check_given_vat(call, index, sub->said.vat, row->from_gap_usual)) return false;
    if (!multiply_quarters(sub->said.number, fit.rate.amount, &amount)) {
        costs_fill_refuse_row(call, index, row->line, "number times rate is above the limit.");
        return false;
    }
    if (row->from_gap_usual) return matches_gap_usual(call, index, &fit, amount);
    sub->said.amount_cents = amount;
    return true;
}

static bool refuse_unknown_vat(costs_fill_call *call, uint32_t index, const costs_fit_ask *ask) {
    uint32_t line = call->state->rows[index].line;
    costs_fit_result fit = costs_gaps_fit(ask);
    if (fit.rate.from == COSTS_FIT_FROM_STANDING && fit.rate.two_vat) {
        costs_fill_refuse_row(call, index, line, "has two rates with different VAT on this night; give vat, 0 for none.");
        return false;
    }
    costs_fill_refuse_row(call, index, line, "vat is not known for this line; give vat, 0 for none.");
    return false;
}

static bool take_known_vat(const costs_fit_ask *ask, costs_enter_call *sub, uint16_t *known_vat) {
    uint8_t known_paid = MONEY_COSTS_PAID_UNSAID;
    bool known = true;
    if (sub->old != NULL) {
        *known_vat = sub->old->said.vat;
        known_paid = sub->old->said.paid;
    } else {
        known = costs_gaps_vat_of(ask, known_vat, &known_paid);
    }
    sub->said.paid = known_paid;
    return known;
}

static bool resolve_by_amount(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    costs_fill_row *row = &call->state->rows[index];
    costs_fit_ask ask = ask_for_row(call, row);
    uint16_t known_vat = 0u;
    if (take_known_vat(&ask, sub, &known_vat)) {
        if (!check_given_vat(call, index, known_vat, false)) return false;
        sub->said.vat = known_vat;
        return true;
    }
    if (row_has_vat(call, index)) {
        sub->said.vat = row_vat_of(call, index);
        if (call->state->rows[index].has_vat) call->row_vat_used = true;
        else call->vat_used = true;
        return true;
    }
    return refuse_unknown_vat(call, index, &ask);
}

bool costs_fill_resolve_figures(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    return call->state->rows[index].has_number ? resolve_by_number(call, index, sub) : resolve_by_amount(call, index, sub);
}
