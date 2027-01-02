#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

static const int64_t costs_gaps_round_half = 2;

static bool line_missing_today(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    const costs_night_row *row = costs_gaps_row_of(&span->scratch->reckoned, line);
    costs_fit_ask ask = {.book = book, .venue = span->input->venue, .line = line,
                         .day = day, .month_last = span->last};
    costs_fit_result fit;
    if (costs_gaps_line_skipped(book, line, day)) return false;
    if (costs_line_has_position(book, line, day)) return false;
    if (book->line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT && span->scratch->gathered.n_live == 0u) return false;
    if (row != NULL) return costs_gaps_row_missing(row);
    fit = costs_gaps_fit(&ask);
    return fit.rate.from == COSTS_FIT_FROM_LATER || fit.usual.from == COSTS_FIT_FROM_LATER;
}

static bool usable_pick(const costs_fit_result *pick) {
    if (!pick->usual.said || pick->usual.number == 0u) return false;
    if (pick->rate.from == COSTS_FIT_FROM_NONE) return false;
    return !pick->rate.two_amount && !pick->rate.two_vat && !pick->rate.two_paid;
}

static bool price_of(const costs_fit_result *pick, int64_t *cents) {
    int64_t product = 0;
    int64_t half = MONEY_COSTS_QUARTERS / costs_gaps_round_half;
    int64_t rounded;
    if (pick->usual.number > MONEY_COSTS_NUMBER_MAX) return false;
    if (__builtin_mul_overflow((int64_t)pick->usual.number, pick->rate.amount, &product)) return false;
    rounded = (product + (product < 0 ? -half : half)) / MONEY_COSTS_QUARTERS;
    if (rounded > MONEY_COSTS_CENTS_MAX || rounded < -MONEY_COSTS_CENTS_MAX) return false;
    *cents = rounded;
    return true;
}

__attribute__((noinline)) static void suggest(const costs_gaps_span *span, uint32_t line, costs_gap *gap) {
    int32_t missing_day = span->input->first + (int32_t)costs_gaps_first_day(gap->nights);
    costs_fit_ask ask = {.book = span->input->book, .venue = span->input->venue, .line = line,
                         .day = missing_day, .month_last = span->last};
    costs_fit_result pick;
    int64_t cents = 0;
    if (span->input->book->line[line - 1u].how == MONEY_COSTS_SHARE_OF_DOOR) return;
    pick = costs_gaps_fit(&ask);
    if (!usable_pick(&pick) || !price_of(&pick, &cents)) return;
    gap->suggested = true;
    gap->each_number = pick.usual.number;
    gap->each_cents = cents;
    gap->since_day = pick.rate.since_day > pick.usual.since_day ? pick.rate.since_day : pick.usual.since_day;
}

__attribute__((noinline)) static void take_day(const costs_gaps_span *span, int32_t day, uint32_t nights[COSTS_LINES_CAP]) {
    costs_night_input one = {.book = span->input->book, .venue = span->input->venue, .sales = span->input->sales,
                             .picked = &span->scratch->picked, .day = day};
    uint32_t bit = 1u << (uint32_t)(day - span->input->first);
    costs_night_reckon(&one, &span->scratch->gathered, &span->scratch->reckoned);
    if (!costs_gaps_took_place(span->input, &span->scratch->gathered, day)) return;
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (line_missing_today(span, line, day)) nights[line - 1u] |= bit;
    }
}

void costs_gaps_take_lines(const costs_gaps_span *span, costs_gaps *out) {
    uint32_t nights[COSTS_LINES_CAP] = {0};
    for (int32_t day = span->input->first; day <= span->upto; day++) take_day(span, day, nights);
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        costs_gap gap = {.nights = nights[line - 1u], .line = {line}, .kind = COSTS_GAP_LINE, .n_lines = 1};
        if (gap.nights == 0u) continue;
        suggest(span, line, &gap);
        costs_gaps_key(gap.key, "line-", line, false);
        costs_gaps_insert(out, &gap);
    }
}
