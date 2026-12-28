#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_rules/costs_rules.h"

enum {
    COSTS_WEEK_DAYS = 7,
    COSTS_FIRST_WEEKDAY_SHIFT = 3,
    COSTS_DAYS_TO_MARCH_ZERO = 719468,
    COSTS_ERA_DAYS = 146097
};

bool costs_same_id(const uint8_t left[MONEY_COSTS_ID_BYTES], const uint8_t right[MONEY_COSTS_ID_BYTES]) {
    return memcmp(left, right, MONEY_COSTS_ID_BYTES) == 0;
}

bool costs_no_id(const uint8_t identity[MONEY_COSTS_ID_BYTES]) {
    static const uint8_t none[MONEY_COSTS_ID_BYTES];
    return costs_same_id(identity, none);
}

uint8_t costs_weekday(int32_t day) {
    static const uint8_t weekdays[COSTS_WEEK_DAYS] = {0, 1, 2, 3, 4, 5, 6};
    int64_t shifted = ((int64_t)day + COSTS_FIRST_WEEKDAY_SHIFT) % COSTS_WEEK_DAYS;
    if (shifted < 0) shifted += COSTS_WEEK_DAYS;
    return weekdays[shifted];
}

bool costs_month_start(int32_t day) {
    int64_t shifted = (int64_t)day + COSTS_DAYS_TO_MARCH_ZERO;
    int64_t era = (shifted >= 0 ? shifted : shifted - (COSTS_ERA_DAYS - 1)) / COSTS_ERA_DAYS;
    int64_t of_era = shifted - era * COSTS_ERA_DAYS;
    int64_t year = (of_era - of_era / 1460 + of_era / 36524 - of_era / (COSTS_ERA_DAYS - 1)) / 365;
    int64_t of_year = of_era - (365 * year + year / 4 - year / 100);
    int64_t month = (5 * of_year + 2) / 153;
    return of_year - (153 * month + 2) / 5 == 0;
}

typedef struct rates {
    const costs_book *book;
    const money_costs_rate_set *extra;
} rates;

static uint32_t stored_rates(const costs_book *book) {
    return book->n_rates < COSTS_RATES_CAP ? book->n_rates : COSTS_RATES_CAP;
}

static uint32_t counted_rates(const rates *held) {
    return stored_rates(held->book) + (held->extra != NULL ? 1u : 0u);
}

static const money_costs_rate_set *rate_at(const rates *held, uint32_t index) {
    return index < stored_rates(held->book) ? &held->book->rate[index].said : held->extra;
}

static bool rate_alive(const rates *held, const money_costs_rate_set *rate) {
    if (rate->state == MONEY_COSTS_RATE_IS_WITHDRAWN) return false;
    for (uint32_t index = 0; index < counted_rates(held); index++) {
        const money_costs_rate_set *other = rate_at(held, index);
        if (other->line == rate->line && other->replaces == rate->fact && other->fact > rate->fact) return false;
    }
    return true;
}

static uint8_t rate_says(const money_costs_rate_set *rate, uint8_t weekday) {
    uint32_t bit = (uint32_t)1 << (weekday % COSTS_WEEK_DAYS);
    if (rate->state == MONEY_COSTS_RATE_IS_ENDED) return COSTS_RATE_END;
    if ((rate->amount_days & bit) != 0) return COSTS_RATE_AMOUNT;
    if ((rate->none_days & bit) != 0) return COSTS_RATE_NONE;
    return COSTS_RATE_SILENT;
}

static bool rate_newer(const costs_rate_answer *found, const costs_rate_answer *than) {
    if (than->kind == COSTS_RATE_SILENT) return true;
    if (found->since_day != than->since_day) return found->since_day > than->since_day;
    return found->fact > than->fact;
}

static bool ends(const money_costs_rate_set *rate, uint32_t line, int32_t day) {
    if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_ENDED) return false;
    return rate->since_day <= day && costs_no_id(rate->series);
}

static bool ordered_before(const money_costs_rate_set *rate, const money_costs_rate_set *than) {
    if (than == NULL) return false;
    if (rate->since_day != than->since_day) return rate->since_day < than->since_day;
    return rate->fact < than->fact;
}

static const money_costs_rate_set *end_for(const rates *held, uint32_t line, int32_t day) {
    const money_costs_rate_set *last = NULL;
    for (uint32_t index = 0; index < counted_rates(held); index++) {
        const money_costs_rate_set *rate = rate_at(held, index);
        if (!ends(rate, line, day) || ordered_before(rate, last)) continue;
        if (rate_alive(held, rate)) last = rate;
    }
    return last;
}

static void take_figures(costs_rate_answer *found, const money_costs_rate_set *rate, uint8_t weekday) {
    if (found->kind != COSTS_RATE_AMOUNT) return;
    found->amount = rate->amounts[weekday % COSTS_WEEK_DAYS];
    found->vat = rate->vat;
    found->estimated = rate->estimated != 0;
}

static costs_rate_answer newest_of(const rates *held, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                   const costs_when *when) {
    costs_rate_answer best = {.kind = COSTS_RATE_SILENT};
    const money_costs_rate_set *cut = end_for(held, line, when->day);
    for (uint32_t index = 0; index < counted_rates(held); index++) {
        const money_costs_rate_set *rate = rate_at(held, index);
        costs_rate_answer found = {.since_day = rate->since_day, .fact = rate->fact, .kind = rate_says(rate, when->weekday)};
        if (rate->line != line || rate->since_day > when->day || !costs_same_id(rate->series, series)) continue;
        if (ordered_before(rate, cut)) continue;
        if (found.kind == COSTS_RATE_SILENT || !rate_newer(&found, &best) || !rate_alive(held, rate)) continue;
        take_figures(&found, rate, when->weekday);
        best = found;
    }
    return best;
}

costs_rate_answer costs_rate_with(const costs_book *book, const money_costs_rate_set *extra, uint32_t line,
                                  const costs_when *when) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    rates held = {.book = book, .extra = extra};
    costs_rate_answer all = newest_of(&held, line, every, when);
    costs_rate_answer own;
    if (costs_no_id(when->series)) return all;
    own = newest_of(&held, line, when->series, when);
    if (own.kind == COSTS_RATE_SILENT) return all;
    if (all.kind == COSTS_RATE_END && rate_newer(&all, &own)) return all;
    return own;
}

costs_rate_answer costs_rate_for(const costs_book *book, uint32_t line, const costs_when *when) {
    return costs_rate_with(book, NULL, line, when);
}

costs_rate_answer costs_rate_own(const costs_book *book, uint32_t line, const costs_when *when) {
    rates held = {.book = book};
    return newest_of(&held, line, when->series, when);
}

bool costs_rate_stands(const costs_book *book, const money_costs_rate_set *rate) {
    rates held = {.book = book};
    return rate_alive(&held, rate);
}

static bool rate_of_series(const money_costs_rate_set *rate, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    return rate->line == line && (costs_no_id(rate->series) || costs_same_id(rate->series, series));
}

static bool speaks_on(const money_costs_rate_set *rate, const costs_when *when) {
    uint8_t says = rate_says(rate, when->weekday);
    return rate->since_day <= when->day && (says == COSTS_RATE_AMOUNT || says == COSTS_RATE_NONE);
}

bool costs_rate_reaches(const costs_book *book, uint32_t line, const costs_when *when) {
    rates held = {.book = book};
    const money_costs_rate_set *cut = end_for(&held, line, when->day);
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->state != MONEY_COSTS_RATE_IS_SET || ordered_before(rate, cut) || !speaks_on(rate, when)) continue;
        if (rate_of_series(rate, line, when->series) && rate_alive(&held, rate)) return true;
    }
    return false;
}

static bool started_again(const costs_book *book, uint32_t line, int32_t day) {
    rates held = {.book = book};
    const money_costs_rate_set *cut = end_for(&held, line, day);
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->since_day > day) continue;
        if ((rate->amount_days | rate->none_days) == 0 || ordered_before(rate, cut)) continue;
        if (rate_alive(&held, rate)) return true;
    }
    return false;
}

bool costs_line_ended(const costs_book *book, uint32_t line, int32_t day) {
    costs_when when = {.day = day, .weekday = costs_weekday(day)};
    rates held = {.book = book};
    if (end_for(&held, line, day) == NULL) return false;
    return costs_rate_for(book, line, &when).kind == COSTS_RATE_END && !started_again(book, line, day);
}

int32_t costs_rate_later_than(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES], int32_t day) {
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        bool meant = costs_no_id(series) || costs_same_id(rate->series, series);
        if (rate->line != line || rate->since_day <= day || !meant) continue;
        if (costs_rate_stands(book, rate)) return rate->since_day;
    }
    return 0;
}
