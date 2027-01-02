#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

static const int64_t costs_gaps_round_half = 2;

static bool line_missing_today(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    const costs_night_row *row = costs_gaps_row_of(&span->scratch->reckoned, line);
    costs_fit_ask ask = {.book = book, .venue = span->input->venue, .line = line,
                         .day = day, .month_last = span->last};
    costs_fit_result fit;
    if (costs_gaps_line_skipped(book, line, day)) return false;
    if (costs_gaps_is_crew(span, line, day)) return false;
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
    if (!costs_night_took_place(&one, &span->scratch->gathered) ||
        costs_night_day_open(&one, &span->scratch->gathered)) {
        return;
    }
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (line_missing_today(span, line, day)) nights[line - 1u] |= bit;
    }
}

bool costs_gaps_place_filled(const costs_book *book, uint32_t line, int32_t day,
                             const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_place place = {.line = line, .day = day, .part = 0u};
    uint32_t bill_fact = 0u;
    if (event != NULL) memcpy(place.event, event, MONEY_COSTS_ID_BYTES);
    return costs_entered(book, &place) != NULL || costs_billed(book, &place, &bill_fact) != NULL;
}

static uint32_t filled_on_day(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t filled = 0u;
    if (book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) {
        return costs_gaps_place_filled(book, line, day, NULL) ? 1u : 0u;
    }
    while (costs_night_next_event(span->input->venue, day, &cursor, &met)) {
        if (!met.cancelled && costs_gaps_place_filled(book, line, day, met.held.identity)) filled++;
    }
    return filled;
}

static uint32_t earlier_filled(const costs_gaps_span *span, uint32_t line, uint32_t first_offset) {
    uint32_t total = 0u;
    for (uint32_t offset = 0u; offset < first_offset; offset++) {
        total += filled_on_day(span, line, span->input->first + (int32_t)offset);
    }
    return total;
}

static uint32_t take_line_part(const costs_gaps_span *span, uint32_t line, uint32_t remaining, uint32_t *entries) {
    uint32_t part = 0u;
    uint32_t used = 0u;
    for (uint32_t offset = 0u; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        uint32_t need;
        if ((remaining & (1u << offset)) == 0u) continue;
        need = costs_gaps_line_cost(span, line, span->input->first + (int32_t)offset);
        if (part != 0u && used + need > COSTS_GAPS_SAVE_MAX) break;
        part |= 1u << offset;
        used += need;
    }
    *entries = used;
    return part;
}

static costs_fit_result line_fit_at(const costs_gaps_span *span, uint32_t line, uint32_t offset) {
    costs_fit_ask ask = {.book = span->input->book, .venue = span->input->venue, .line = line,
                         .day = span->input->first + (int32_t)offset, .month_last = span->last};
    return costs_gaps_fit(&ask);
}

__attribute__((noinline)) static uint32_t collect_line_group(const costs_gaps_span *span, uint32_t line,
                                                             uint32_t remaining, uint32_t start) {
    costs_fit_result want = line_fit_at(span, line, start);
    uint32_t group = 1u << start;
    for (uint32_t offset = start + 1u; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        costs_fit_result other;
        if ((remaining & (1u << offset)) == 0u) continue;
        other = line_fit_at(span, line, offset);
        if (costs_gaps_same_fit(&want, &other)) group |= 1u << offset;
    }
    return group;
}

typedef struct line_emit_state {
    uint32_t line;
    bool use_day;
} line_emit_state;

static void emit_line_group(const costs_gaps_span *span, line_emit_state *state, uint32_t group, costs_gaps *out) {
    while (group != 0u) {
        uint32_t entries = 0u;
        uint32_t part = take_line_part(span, state->line, group, &entries);
        costs_gap gap = {.nights = part, .entries = entries, .line = {state->line},
                         .kind = COSTS_GAP_LINE, .n_lines = 1};
        costs_fit_ask ask = {.book = span->input->book, .venue = span->input->venue, .line = state->line,
                             .day = span->input->first + (int32_t)costs_gaps_first_day(part), .month_last = span->last};
        suggest(span, state->line, &gap);
        gap.vat_known = costs_gaps_vat_known(span, &gap);
        gap.priced = costs_gaps_priced(&ask);
        costs_gaps_line_key(gap.key, state->line, costs_gaps_first_day(part), state->use_day);
        costs_gaps_insert(out, &gap);
        state->use_day = true;
        group &= ~part;
    }
}

static void emit_line_gaps(const costs_gaps_span *span, uint32_t line, uint32_t nights, costs_gaps *out) {
    uint32_t first_off = costs_gaps_first_day(nights);
    line_emit_state state = {.line = line, .use_day = earlier_filled(span, line, first_off) > 0u};
    while (nights != 0u) {
        uint32_t start = costs_gaps_first_day(nights);
        uint32_t group = collect_line_group(span, line, nights, start);
        emit_line_group(span, &state, group, out);
        nights &= ~group;
    }
}

void costs_gaps_take_lines(const costs_gaps_span *span, costs_gaps *out) {
    uint32_t nights[COSTS_LINES_CAP] = {0};
    for (int32_t day = span->input->first; day <= span->upto; day++) take_day(span, day, nights);
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (nights[line - 1u] != 0u) emit_line_gaps(span, line, nights[line - 1u], out);
    }
}
