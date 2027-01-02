#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

typedef struct fit_cursor {
    const costs_fit_ask *ask;
    const uint8_t *only_series;
    costs_night_cursor night;
    costs_night_event met;
    bool only;
    bool used_any;
    bool done;
} fit_cursor;

typedef struct standing_scan {
    costs_fit_rate rate;
    bool seen_any;
    bool seen_amt;
} standing_scan;

uint32_t costs_gaps_stored_rates(const costs_book *book) {
    return book->n_rates < COSTS_RATES_CAP ? book->n_rates : COSTS_RATES_CAP;
}

static uint32_t stored_usual(const costs_book *book) {
    return book->n_usual < COSTS_USUAL_CAP ? book->n_usual : COSTS_USUAL_CAP;
}

static uint8_t paid_of_fact(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < costs_gaps_stored_rates(book); index++) {
        if (book->rate[index].said.fact == fact) return book->rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static fit_cursor open_cursor(const costs_fit_ask *ask, const uint8_t *only_series) {
    bool only = ask->only_event != NULL && !costs_no_id(ask->only_event);
    return (fit_cursor){.ask = ask, .only_series = only_series, .only = only};
}

static bool next_only_series(fit_cursor *cursor, uint8_t out[MONEY_COSTS_ID_BYTES]) {
    while (costs_night_next_event(cursor->ask->venue, cursor->ask->day, &cursor->night, &cursor->met)) {
        if (!costs_same_id(cursor->met.held.identity, cursor->ask->only_event)) continue;
        memcpy(out, cursor->met.held.series, MONEY_COSTS_ID_BYTES);
        cursor->done = true;
        return true;
    }
    memset(out, 0, MONEY_COSTS_ID_BYTES);
    cursor->done = true;
    return true;
}

static bool next_night_series(fit_cursor *cursor, uint8_t out[MONEY_COSTS_ID_BYTES]) {
    while (costs_night_next_event(cursor->ask->venue, cursor->ask->day, &cursor->night, &cursor->met)) {
        if (cursor->met.cancelled) continue;
        cursor->used_any = true;
        memcpy(out, cursor->met.held.series, MONEY_COSTS_ID_BYTES);
        return true;
    }
    cursor->done = true;
    if (cursor->used_any) return false;
    memset(out, 0, MONEY_COSTS_ID_BYTES);
    return true;
}

static bool next_series(fit_cursor *cursor, uint8_t out[MONEY_COSTS_ID_BYTES]) {
    uint8_t how = cursor->ask->book->line[cursor->ask->line - 1u].how;
    if (cursor->done) return false;
    if (cursor->only_series != NULL) {
        memcpy(out, cursor->only_series, MONEY_COSTS_ID_BYTES);
        cursor->done = true;
        return true;
    }
    if (cursor->ask->venue == NULL || how == MONEY_COSTS_PER_MONTH) {
        memset(out, 0, MONEY_COSTS_ID_BYTES);
        cursor->done = true;
        return true;
    }
    return cursor->only ? next_only_series(cursor, out) : next_night_series(cursor, out);
}

static costs_fit_rate rate_from_answer(const costs_book *book, const costs_rate_answer *ans, uint8_t from) {
    return (costs_fit_rate){.amount = ans->amount, .since_day = ans->since_day, .fact = ans->fact,
                            .vat = ans->vat, .paid = paid_of_fact(book, ans->fact), .from = from,
                            .estimated = ans->estimated};
}

static void note_diff(costs_fit_rate *best, const costs_fit_rate *next) {
    if (best->amount != next->amount) best->two_amount = true;
    if (best->vat != next->vat) best->two_vat = true;
    if (best->paid != next->paid) best->two_paid = true;
}

static void merge_standing(standing_scan *scan, const costs_book *book, const costs_rate_answer *ans) {
    bool is_amt = ans->kind == COSTS_RATE_AMOUNT;
    costs_fit_rate next;
    if (!scan->seen_any) {
        scan->seen_any = true;
        scan->seen_amt = is_amt;
        if (is_amt) scan->rate = rate_from_answer(book, ans, COSTS_FIT_FROM_STANDING);
        return;
    }
    if (scan->seen_amt != is_amt) {
        scan->rate = (costs_fit_rate){.from = COSTS_FIT_FROM_STANDING,
                                      .two_amount = true,
                                      .two_vat = true,
                                      .two_paid = true};
        return;
    }
    if (!is_amt) return;
    next = rate_from_answer(book, ans, COSTS_FIT_FROM_STANDING);
    note_diff(&scan->rate, &next);
}

static costs_rate_answer rate_eval(const costs_fit_ask *ask, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                   int32_t day, uint8_t weekday) {
    costs_when when = {.day = day, .weekday = weekday};
    memcpy(when.series, series, MONEY_COSTS_ID_BYTES);
    return costs_rate_for(ask->book, ask->line, &when);
}

static costs_fit_rate rate_standing(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    standing_scan scan = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_rate_answer ans = rate_eval(ask, series, ask->day, weekday);
        merge_standing(&scan, ask->book, &ans);
    }
    return scan.rate;
}

static bool rate_matches_any(const costs_fit_ask *ask, const uint8_t *only_series,
                             const money_costs_rate_set *rate, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_rate_answer ans;
        if (!costs_no_id(rate->series) && !costs_same_id(rate->series, series)) continue;
        ans = rate_eval(ask, series, rate->since_day, weekday);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == rate->since_day) return true;
    }
    return false;
}

typedef struct fit_window {
    int32_t best_day;
    bool found;
} fit_window;

static bool day_in_window(const costs_fit_ask *ask, int32_t since_day, const fit_window *win) {
    if (since_day <= ask->day || since_day > ask->month_last) return false;
    return !win->found || since_day < win->best_day;
}

static bool rate_pick_day(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday, int32_t *best_day) {
    uint32_t bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS);
    fit_window win = {0};
    for (uint32_t index = 0; index < costs_gaps_stored_rates(ask->book); index++) {
        const money_costs_rate_set *rate = &ask->book->rate[index].said;
        if (rate->line != ask->line || rate->state != MONEY_COSTS_RATE_IS_SET) continue;
        if ((rate->amount_days & bit) == 0u) continue;
        if (!day_in_window(ask, rate->since_day, &win)) continue;
        if (!rate_matches_any(ask, only_series, rate, weekday)) continue;
        win.best_day = rate->since_day;
        win.found = true;
    }
    *best_day = win.best_day;
    return win.found;
}

static costs_fit_rate rate_collect_day(const costs_fit_ask *ask, const uint8_t *only_series, int32_t day, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    costs_fit_rate best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_rate_answer ans = rate_eval(ask, series, day, weekday);
        costs_fit_rate next;
        if (ans.kind != COSTS_RATE_AMOUNT || ans.since_day != day) continue;
        next = rate_from_answer(ask->book, &ans, COSTS_FIT_FROM_LATER);
        if (best.from == COSTS_FIT_FROM_NONE) best = next;
        else note_diff(&best, &next);
    }
    return best;
}

static costs_fit_rate fit_rate(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday) {
    costs_fit_rate standing = rate_standing(ask, only_series, weekday);
    int32_t best_day = 0;
    if (standing.from != COSTS_FIT_FROM_NONE) return standing;
    if (rate_pick_day(ask, only_series, weekday, &best_day)) {
        return rate_collect_day(ask, only_series, best_day, weekday);
    }
    return standing;
}

static bool usual_newer(const money_costs_usual_set *usual, const costs_fit_usual *best) {
    if (!best->said) return true;
    if (usual->since_day != best->since_day) return usual->since_day > best->since_day;
    return usual->fact > best->fact;
}

static costs_fit_usual usual_of_series(const costs_fit_ask *ask, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                       int32_t day, uint8_t weekday) {
    costs_fit_usual best = {0};
    uint32_t bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS);
    for (uint32_t index = 0; index < stored_usual(ask->book); index++) {
        const money_costs_usual_set *usual = &ask->book->usual[index];
        if (usual->line != ask->line || usual->state != MONEY_COSTS_USUAL_IS_SET) continue;
        if (usual->since_day > day || (usual->days & bit) == 0u) continue;
        if (!costs_same_id(usual->series, series) || !usual_newer(usual, &best)) continue;
        if (!costs_usual_stands(ask->book, usual)) continue;
        best = (costs_fit_usual){.number = usual->number, .since_day = usual->since_day,
                                 .fact = usual->fact, .said = true};
    }
    return best;
}

static costs_fit_usual usual_eval(const costs_fit_ask *ask, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                  int32_t day, uint8_t weekday) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    costs_fit_usual found = usual_of_series(ask, series, day, weekday);
    return found.said ? found : usual_of_series(ask, every, day, weekday);
}

static bool usual_better(const costs_fit_usual *best, const costs_fit_usual *next) {
    if (!best->said || next->number != best->number) return !best->said || next->number > best->number;
    if (next->since_day != best->since_day) return next->since_day > best->since_day;
    return next->fact > best->fact;
}

static costs_fit_usual usual_standing(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    costs_fit_usual best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_fit_usual ans = usual_eval(ask, series, ask->day, weekday);
        if (!ans.said || ans.number == 0u || !usual_better(&best, &ans)) continue;
        best = ans;
        best.from = COSTS_FIT_FROM_STANDING;
    }
    return best;
}

static bool usual_matches_any(const costs_fit_ask *ask, const uint8_t *only_series,
                              const money_costs_usual_set *usual, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_fit_usual ans;
        if (!costs_no_id(usual->series) && !costs_same_id(usual->series, series)) continue;
        ans = usual_eval(ask, series, usual->since_day, weekday);
        if (ans.said && ans.number > 0u && ans.since_day == usual->since_day) return true;
    }
    return false;
}

static bool usual_pick_day(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday, int32_t *best_day) {
    uint32_t bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS);
    fit_window win = {0};
    for (uint32_t index = 0; index < stored_usual(ask->book); index++) {
        const money_costs_usual_set *usual = &ask->book->usual[index];
        if (usual->line != ask->line || usual->state != MONEY_COSTS_USUAL_IS_SET || usual->number == 0u) continue;
        if ((usual->days & bit) == 0u) continue;
        if (!day_in_window(ask, usual->since_day, &win)) continue;
        if (!usual_matches_any(ask, only_series, usual, weekday)) continue;
        win.best_day = usual->since_day;
        win.found = true;
    }
    *best_day = win.best_day;
    return win.found;
}

static costs_fit_usual usual_collect_day(const costs_fit_ask *ask, const uint8_t *only_series, int32_t day, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask, only_series);
    costs_fit_usual best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_fit_usual ans = usual_eval(ask, series, day, weekday);
        if (!ans.said || ans.number == 0u || ans.since_day != day) continue;
        if (!usual_better(&best, &ans)) continue;
        best = ans;
        best.from = COSTS_FIT_FROM_LATER;
    }
    return best;
}

static costs_fit_usual fit_usual(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday) {
    costs_fit_usual standing;
    int32_t best_day = 0;
    if (ask->book->line[ask->line - 1u].how == MONEY_COSTS_SHARE_OF_DOOR) return (costs_fit_usual){0};
    standing = usual_standing(ask, only_series, weekday);
    if (standing.said) return standing;
    if (usual_pick_day(ask, only_series, weekday, &best_day)) {
        return usual_collect_day(ask, only_series, best_day, weekday);
    }
    return standing;
}

static bool per_event_all(const costs_fit_ask *ask) {
    bool only = ask->only_event != NULL && !costs_no_id(ask->only_event);
    return ask->venue != NULL && !only && ask->book->line[ask->line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT;
}

static bool any_two(const costs_fit_rate *rate) {
    return rate->two_amount || rate->two_vat || rate->two_paid;
}

static void clear_rate_flags(costs_fit_rate *rate) {
    if (rate->two_amount) rate->amount = 0;
    if (rate->two_vat) rate->vat = 0;
    if (rate->two_paid) rate->paid = MONEY_COSTS_PAID_UNSAID;
    if (any_two(rate)) {
        rate->since_day = 0;
        rate->fact = 0u;
        rate->estimated = false;
    }
}

static uint8_t merged_rate_from(uint8_t left_from, uint8_t right_from) {
    bool standing = left_from == COSTS_FIT_FROM_STANDING || right_from == COSTS_FIT_FROM_STANDING;
    return standing ? COSTS_FIT_FROM_STANDING : COSTS_FIT_FROM_LATER;
}

static bool same_rate_origin(const costs_fit_rate *best, const costs_fit_rate *next) {
    return any_two(best) || any_two(next) || best->since_day == next->since_day;
}

static void mark_rate_conflicts(costs_fit_rate *best, const costs_fit_rate *next) {
    if (!same_rate_origin(best, next)) best->two_amount = true;
    best->two_amount = best->two_amount || next->two_amount || best->amount != next->amount;
    best->two_vat = best->two_vat || next->two_vat || best->vat != next->vat;
    best->two_paid = best->two_paid || next->two_paid || best->paid != next->paid;
}

static void merge_event_rate(costs_fit_rate *best, const costs_fit_rate *next) {
    if (best->from == COSTS_FIT_FROM_NONE && next->from == COSTS_FIT_FROM_NONE) return;
    if (best->from != next->from) {
        *best = (costs_fit_rate){.from = merged_rate_from(best->from, next->from),
                                 .two_amount = true, .two_vat = true, .two_paid = true};
        return;
    }
    mark_rate_conflicts(best, next);
    clear_rate_flags(best);
}

static costs_fit_result fit_with_series(const costs_fit_ask *ask, const uint8_t *only_series, uint8_t weekday) {
    return (costs_fit_result){.rate = fit_rate(ask, only_series, weekday),
                              .usual = fit_usual(ask, only_series, weekday)};
}

static void merge_event_usual(costs_fit_usual *best, const costs_fit_usual *next) {
    if (costs_gaps_same_usual(best, next)) return;
    if (best->from == COSTS_FIT_FROM_LATER || next->from == COSTS_FIT_FROM_LATER) {
        *best = (costs_fit_usual){.from = COSTS_FIT_FROM_LATER};
        return;
    }
    *best = (costs_fit_usual){0};
}

__attribute__((noinline)) static costs_fit_result fit_all_events(const costs_fit_ask *ask, uint8_t weekday) {
    costs_night_cursor cursor = {.step = 0u};
    costs_night_event met;
    costs_fit_result combined = {0};
    bool seen = false;
    while (costs_night_next_event(ask->venue, ask->day, &cursor, &met)) {
        costs_fit_result one;
        if (met.cancelled) continue;
        one = fit_with_series(ask, met.held.series, weekday);
        if (!seen) {
            combined = one;
            seen = true;
            continue;
        }
        merge_event_rate(&combined.rate, &one.rate);
        merge_event_usual(&combined.usual, &one.usual);
    }
    return seen ? combined : fit_with_series(ask, NULL, weekday);
}

costs_fit_result costs_gaps_fit(const costs_fit_ask *ask) {
    uint8_t weekday;
    if (ask == NULL || ask->book == NULL || ask->line == 0u) return (costs_fit_result){0};
    if (ask->line > ask->book->n_lines || ask->line > COSTS_LINES_CAP) return (costs_fit_result){0};
    weekday = ask->book->line[ask->line - 1u].how == MONEY_COSTS_PER_MONTH ? 0u : costs_weekday(ask->day);
    return per_event_all(ask) ? fit_all_events(ask, weekday) : fit_with_series(ask, NULL, weekday);
}
