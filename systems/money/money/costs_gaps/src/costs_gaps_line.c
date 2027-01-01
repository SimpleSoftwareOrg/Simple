#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

static const int64_t costs_gaps_round_half = 2;

typedef struct usual_found {
    uint32_t number;
    int32_t since_day;
    uint32_t fact;
    bool said;
} usual_found;

typedef struct suggestion_pick {
    costs_rate_answer rate;
    usual_found usual;
} suggestion_pick;

static bool rate_later(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    uint32_t bit = 1u << (costs_weekday(day) % MONEY_COSTS_WEEKDAYS);
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET) continue;
        if (rate->since_day <= day || rate->since_day > span->last) continue;
        if ((rate->amount_days & bit) == 0u || !costs_rate_stands(book, rate)) continue;
        if (costs_gaps_series_match(&span->scratch->gathered, rate->series) != 0u) return true;
    }
    return false;
}

static bool usual_later(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    uint32_t bit = 1u << (costs_weekday(day) % MONEY_COSTS_WEEKDAYS);
    if (book->line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    for (uint32_t index = 0; index < book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *usual = &book->usual[index];
        if (usual->line != line || usual->state != MONEY_COSTS_USUAL_IS_SET || usual->number == 0u) continue;
        if (usual->since_day <= day || usual->since_day > span->last) continue;
        if ((usual->days & bit) == 0u || !costs_usual_stands(book, usual)) continue;
        if (costs_gaps_series_match(&span->scratch->gathered, usual->series) != 0u) return true;
    }
    return false;
}

static bool line_missing_today(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_night_row *row = costs_gaps_row_of(&span->scratch->reckoned, line);
    if (costs_gaps_line_skipped(span->input->book, line, day)) return false;
    if (costs_line_has_position(span->input->book, line, day)) return false;
    if (row != NULL) return costs_gaps_row_missing(row);
    return rate_later(span, line, day) || usual_later(span, line, day);
}

static bool usual_newer(const money_costs_usual_set *usual, const usual_found *best) {
    if (!best->said) return true;
    if (usual->since_day != best->since_day) return usual->since_day > best->since_day;
    return usual->fact > best->fact;
}

static usual_found usual_of_series(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                   const costs_when *when) {
    usual_found best = {.said = false};
    uint32_t bit = 1u << (when->weekday % MONEY_COSTS_WEEKDAYS);
    for (uint32_t index = 0; index < book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *usual = &book->usual[index];
        if (usual->line != line || usual->state != MONEY_COSTS_USUAL_IS_SET || usual->number == 0u) continue;
        if (usual->since_day > when->day || (usual->days & bit) == 0u || !costs_same_id(usual->series, series)) continue;
        if (usual_newer(usual, &best) && costs_usual_stands(book, usual)) {
            best = (usual_found){.number = usual->number, .since_day = usual->since_day, .fact = usual->fact, .said = true};
        }
    }
    return best;
}

static usual_found usual_at(const costs_book *book, uint32_t line, const costs_when *when) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    usual_found found = usual_of_series(book, line, when->series, when);
    return found.said ? found : usual_of_series(book, line, every, when);
}

static bool first_series(const costs_gaps_span *span, int32_t day, uint8_t series[MONEY_COSTS_ID_BYTES]) {
    costs_night_input one = {.book = span->input->book, .venue = span->input->venue, .sales = span->input->sales,
                             .picked = &span->scratch->picked, .day = day};
    const costs_night_scratch *gathered = &span->scratch->gathered;
    memset(series, 0, MONEY_COSTS_ID_BYTES);
    costs_night_gather(&one, &span->scratch->gathered);
    for (uint32_t index = 0; index < gathered->n_events; index++) {
        if (gathered->cancelled[index]) continue;
        memcpy(series, gathered->events[index].series, MONEY_COSTS_ID_BYTES);
        return true;
    }
    return false;
}

static bool rate_newer_stored(const money_costs_rate_set *rate, const costs_rate_answer *best) {
    if (best->kind != COSTS_RATE_AMOUNT) return true;
    if (rate->since_day != best->since_day) return rate->since_day > best->since_day;
    return rate->fact > best->fact;
}

static costs_rate_answer prior_rate(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                    const costs_when *when) {
    costs_rate_answer best = {.kind = COSTS_RATE_SILENT};
    uint32_t bit = 1u << (when->weekday % MONEY_COSTS_WEEKDAYS);
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->since_day > when->day) continue;
        if ((rate->amount_days & bit) == 0u || !costs_same_id(rate->series, series)) continue;
        if (rate_newer_stored(rate, &best) && costs_rate_stands(book, rate)) {
            best = (costs_rate_answer){.amount = rate->amounts[when->weekday % MONEY_COSTS_WEEKDAYS],
                                       .since_day = rate->since_day, .fact = rate->fact, .vat = rate->vat,
                                       .kind = COSTS_RATE_AMOUNT, .estimated = rate->estimated != 0};
        }
    }
    return best;
}

static suggestion_pick pick_on(const costs_book *book, uint32_t line, const costs_when *when, bool stored_only) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    suggestion_pick pick = {.usual = usual_at(book, line, when)};
    if (stored_only) {
        pick.rate = prior_rate(book, line, when->series, when);
        if (pick.rate.kind != COSTS_RATE_AMOUNT) pick.rate = prior_rate(book, line, every, when);
    } else {
        pick.rate = costs_rate_for(book, line, when);
    }
    return pick;
}

static bool has_pair(const suggestion_pick *pick) {
    return pick->usual.said && pick->rate.kind == COSTS_RATE_AMOUNT;
}

static suggestion_pick find_pair(const costs_gaps_span *span, uint32_t line, int32_t missing_day) {
    costs_when when = {.day = missing_day, .weekday = costs_weekday(missing_day)};
    suggestion_pick pick = {.rate = {.kind = COSTS_RATE_SILENT}};
    (void)first_series(span, missing_day, when.series);
    for (int32_t day = missing_day + 1; day <= span->last; day++) {
        when.day = day;
        when.weekday = costs_weekday(day);
        pick = pick_on(span->input->book, line, &when, false);
        if (has_pair(&pick)) return pick;
    }
    when.day = missing_day;
    when.weekday = costs_weekday(missing_day);
    return pick_on(span->input->book, line, &when, true);
}

static bool price_of(const suggestion_pick *pick, int64_t *cents) {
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
    suggestion_pick pick;
    int64_t cents = 0;
    if (span->input->book->line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return;
    pick = find_pair(span, line, missing_day);
    if (!has_pair(&pick) || !price_of(&pick, &cents)) return;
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
        if (line_missing_today(span, line, day)) nights[line - 1] |= bit;
    }
}

void costs_gaps_take_lines(const costs_gaps_span *span, costs_gaps *out) {
    uint32_t nights[COSTS_LINES_CAP] = {0};
    for (int32_t day = span->input->first; day <= span->upto; day++) take_day(span, day, nights);
    for (uint32_t line = 1; line <= span->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        costs_gap gap = {.nights = nights[line - 1], .line = {line}, .kind = COSTS_GAP_LINE, .n_lines = 1};
        if (gap.nights == 0u) continue;
        suggest(span, line, &gap);
        costs_gaps_key(gap.key, "line-", line, false);
        costs_gaps_insert(out, &gap);
    }
}
