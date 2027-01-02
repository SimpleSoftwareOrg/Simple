#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

static bool rate_ordered_at_or_after(const money_costs_rate_set *end, const money_costs_rate_set *rate) {
    if (end->since_day != rate->since_day) return end->since_day > rate->since_day;
    return end->fact > rate->fact;
}

static bool rate_ends_earlier(const money_costs_rate_set *end, const money_costs_rate_set *rate) {
    bool same_series = costs_same_id(end->series, rate->series);
    if (end->line != rate->line || (!same_series && !costs_no_id(end->series))) return false;
    if (end->state == MONEY_COSTS_RATE_IS_ENDED) return true;
    if (!same_series) return false;
    return end->state == MONEY_COSTS_RATE_IS_SET && end->amount_days == 0u &&
           end->none_days == MONEY_COSTS_WEEKDAYS_ALL;
}

static bool rate_not_ended(const costs_book *book, const money_costs_rate_set *rate) {
    uint32_t count = costs_gaps_stored_rates(book);
    if (!costs_rate_stands(book, rate)) return false;
    for (uint32_t index = 0; index < count; index++) {
        const money_costs_rate_set *end = &book->rate[index].said;
        if (!rate_ends_earlier(end, rate)) continue;
        if (rate_ordered_at_or_after(end, rate) && costs_rate_stands(book, end)) return false;
    }
    return true;
}

static bool valid_line_book(const costs_book *book, uint32_t line) {
    return book != NULL && line != 0u && line <= book->n_lines && line <= COSTS_LINES_CAP;
}

static bool active_amount_rate(const costs_book *book, uint32_t line, const money_costs_rate_set *rate) {
    if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->amount_days == 0u) return false;
    return rate_not_ended(book, rate);
}

static bool all_rates_agree_vat(const costs_book *book, uint32_t line, uint16_t *vat) {
    bool found = false;
    uint16_t agreed = 0u;
    uint32_t count;
    if (!valid_line_book(book, line)) return false;
    count = costs_gaps_stored_rates(book);
    for (uint32_t index = 0; index < count; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (!active_amount_rate(book, line, rate)) continue;
        if (found && rate->vat != agreed) return false;
        agreed = rate->vat;
        found = true;
    }
    if (found && vat != NULL) *vat = agreed;
    return found;
}

bool costs_gaps_all_rates_zero_vat(const costs_book *book, uint32_t line) {
    uint16_t vat = 0u;
    return all_rates_agree_vat(book, line, &vat) && vat == 0u;
}

static const costs_entry *existing_entry_at(const costs_fit_ask *ask) {
    costs_place place = {.line = ask->line, .day = ask->day, .part = 0u};
    if (ask->book->line[ask->line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT) {
        if (ask->only_event == NULL || costs_no_id(ask->only_event)) return NULL;
        memcpy(place.event, ask->only_event, MONEY_COSTS_ID_BYTES);
    }
    return costs_entered(ask->book, &place);
}

static bool names_a_line(const costs_fit_ask *ask) {
    if (ask == NULL || ask->book == NULL || ask->line == 0u) return false;
    return ask->line <= ask->book->n_lines && ask->line <= COSTS_LINES_CAP;
}

static void tell_vat_and_paid(const costs_entry *entry, uint16_t *vat, uint8_t *paid) {
    if (vat != NULL) *vat = entry->said.vat;
    if (paid != NULL) *paid = entry->said.paid;
}

static bool tell_fit_vat(const costs_fit_rate *rate, uint16_t *vat, uint8_t *paid) {
    if (paid != NULL && !rate->two_paid) *paid = rate->paid;
    if (rate->two_vat) return false;
    if (vat != NULL) *vat = rate->vat;
    return true;
}

bool costs_gaps_vat_of(const costs_fit_ask *ask, uint16_t *vat, uint8_t *paid) {
    const costs_entry *old;
    costs_fit_result fit;
    if (vat != NULL) *vat = 0u;
    if (paid != NULL) *paid = MONEY_COSTS_PAID_UNSAID;
    if (!names_a_line(ask)) return false;
    old = existing_entry_at(ask);
    if (old != NULL) {
        tell_vat_and_paid(old, vat, paid);
        return true;
    }
    fit = costs_gaps_fit(ask);
    if (fit.rate.from == COSTS_FIT_FROM_STANDING || fit.rate.from == COSTS_FIT_FROM_LATER) {
        return tell_fit_vat(&fit.rate, vat, paid);
    }
    return all_rates_agree_vat(ask->book, ask->line, vat);
}

__attribute__((noinline)) static bool day_line_vat_known(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    costs_fit_ask ask = {.book = book, .venue = span->input->venue, .line = line, .day = day, .month_last = span->last};
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    bool checked = false;
    if (book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return costs_gaps_vat_of(&ask, NULL, NULL);
    while (costs_night_next_event(span->input->venue, day, &cursor, &met)) {
        if (met.cancelled || costs_gaps_place_filled(book, line, day, met.held.identity)) continue;
        ask.only_event = met.held.identity;
        checked = true;
        if (!costs_gaps_vat_of(&ask, NULL, NULL)) return false;
    }
    return checked ? true : costs_gaps_vat_of(&ask, NULL, NULL);
}

static bool same_rate_flags(const costs_fit_rate *left, const costs_fit_rate *right) {
    return left->two_amount == right->two_amount && left->two_vat == right->two_vat &&
           left->two_paid == right->two_paid;
}

static bool rate_has_conflict(const costs_fit_rate *rate) {
    return rate->two_amount || rate->two_vat || rate->two_paid;
}

static bool same_rate_values(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (!left->two_amount && left->amount != right->amount) return false;
    if (!left->two_vat && left->vat != right->vat) return false;
    if (!left->two_paid && left->paid != right->paid) return false;
    return rate_has_conflict(left) || left->since_day == right->since_day;
}

static bool same_rate_fit(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (left->from != right->from) return false;
    if (left->from == COSTS_FIT_FROM_NONE) return true;
    return same_rate_flags(left, right) && same_rate_values(left, right);
}

bool costs_gaps_same_usual(const costs_fit_usual *left, const costs_fit_usual *right) {
    if (left->said != right->said) return false;
    if (!left->said) return true;
    return left->from == right->from && left->number == right->number && left->since_day == right->since_day;
}

bool costs_gaps_same_fit(const costs_fit_result *left, const costs_fit_result *right) {
    return same_rate_fit(&left->rate, &right->rate) && costs_gaps_same_usual(&left->usual, &right->usual);
}

bool costs_gaps_vat_known(const costs_gaps_span *span, const costs_gap *gap) {
    if (gap->n_lines == 0u) return false;
    if (gap->kind == COSTS_GAP_BILL) {
        costs_fit_ask ask = {.book = span->input->book, .venue = span->input->venue,
                             .line = gap->line[0], .day = span->input->first, .month_last = span->last};
        return costs_gaps_vat_of(&ask, NULL, NULL);
    }
    for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) == 0u) continue;
        for (uint32_t slot = 0u; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
            if (!day_line_vat_known(span, gap->line[slot], span->input->first + (int32_t)off)) return false;
        }
    }
    return true;
}
