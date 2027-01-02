#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

typedef struct fit_cursor {
    const costs_fit_ask *ask;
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

static uint32_t stored_rates(const costs_book *book) {
    return book->n_rates < COSTS_RATES_CAP ? book->n_rates : COSTS_RATES_CAP;
}

static uint32_t stored_usual(const costs_book *book) {
    return book->n_usual < COSTS_USUAL_CAP ? book->n_usual : COSTS_USUAL_CAP;
}

static uint8_t paid_of_fact(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        if (book->rate[index].said.fact == fact) return book->rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static fit_cursor open_cursor(const costs_fit_ask *ask) {
    bool only = ask->only_event != NULL && !costs_no_id(ask->only_event);
    return (fit_cursor){.ask = ask, .only = only};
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

static bool next_series(fit_cursor *cursor, uint8_t out[MONEY_COSTS_ID_BYTES]) {
    uint8_t how = cursor->ask->book->line[cursor->ask->line - 1u].how;
    if (cursor->done) return false;
    if (cursor->ask->venue == NULL || how == MONEY_COSTS_PER_MONTH) {
        memset(out, 0, MONEY_COSTS_ID_BYTES);
        cursor->done = true;
        return true;
    }
    if (cursor->only) return next_only_series(cursor, out);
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
        scan->rate.two_amount = true;
        scan->rate.two_vat = true;
        scan->rate.from = COSTS_FIT_FROM_STANDING;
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

static costs_fit_rate rate_standing(const costs_fit_ask *ask, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask);
    standing_scan scan = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_rate_answer ans = rate_eval(ask, series, ask->day, weekday);
        merge_standing(&scan, ask->book, &ans);
    }
    return scan.rate;
}

static bool rate_matches_any(const costs_fit_ask *ask, const money_costs_rate_set *rate, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask);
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
    bool later;
    bool found;
} fit_window;

static bool day_in_window(const costs_fit_ask *ask, int32_t since_day, const fit_window *win) {
    if (win->later) {
        if (since_day <= ask->day || since_day > ask->month_last) return false;
        return !win->found || since_day < win->best_day;
    }
    if (since_day >= ask->day) return false;
    return !win->found || since_day > win->best_day;
}

static bool rate_pick_day(const costs_fit_ask *ask, uint8_t weekday, bool later, int32_t *best_day) {
    uint32_t bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS);
    fit_window win = {.later = later};
    for (uint32_t index = 0; index < stored_rates(ask->book); index++) {
        const money_costs_rate_set *rate = &ask->book->rate[index].said;
        if (rate->line != ask->line || rate->state != MONEY_COSTS_RATE_IS_SET) continue;
        if ((rate->amount_days & bit) == 0u) continue;
        if (!day_in_window(ask, rate->since_day, &win)) continue;
        if (!rate_matches_any(ask, rate, weekday)) continue;
        win.best_day = rate->since_day;
        win.found = true;
    }
    *best_day = win.best_day;
    return win.found;
}

static costs_fit_rate rate_collect_day(const costs_fit_ask *ask, int32_t day, uint8_t weekday, uint8_t from) {
    fit_cursor cursor = open_cursor(ask);
    costs_fit_rate best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_rate_answer ans = rate_eval(ask, series, day, weekday);
        costs_fit_rate next;
        if (ans.kind != COSTS_RATE_AMOUNT || ans.since_day != day) continue;
        next = rate_from_answer(ask->book, &ans, from);
        if (best.from == COSTS_FIT_FROM_NONE) best = next;
        else note_diff(&best, &next);
    }
    return best;
}

static costs_fit_rate fit_rate(const costs_fit_ask *ask, uint8_t weekday) {
    costs_fit_rate standing = rate_standing(ask, weekday);
    int32_t best_day = 0;
    if (standing.from != COSTS_FIT_FROM_NONE) return standing;
    if (rate_pick_day(ask, weekday, true, &best_day)) {
        return rate_collect_day(ask, best_day, weekday, COSTS_FIT_FROM_LATER);
    }
    if (rate_pick_day(ask, weekday, false, &best_day)) {
        return rate_collect_day(ask, best_day, weekday, COSTS_FIT_FROM_BEFORE);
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

static costs_fit_usual usual_standing(const costs_fit_ask *ask, uint8_t weekday, bool *any_said) {
    fit_cursor cursor = open_cursor(ask);
    costs_fit_usual best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    *any_said = false;
    while (next_series(&cursor, series)) {
        costs_fit_usual ans = usual_eval(ask, series, ask->day, weekday);
        if (!ans.said) continue;
        *any_said = true;
        if (ans.number == 0u || !usual_better(&best, &ans)) continue;
        best = ans;
        best.from = COSTS_FIT_FROM_STANDING;
    }
    return best;
}

static bool usual_matches_any(const costs_fit_ask *ask, const money_costs_usual_set *usual, uint8_t weekday) {
    fit_cursor cursor = open_cursor(ask);
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_fit_usual ans;
        if (!costs_no_id(usual->series) && !costs_same_id(usual->series, series)) continue;
        ans = usual_eval(ask, series, usual->since_day, weekday);
        if (ans.said && ans.number > 0u && ans.since_day == usual->since_day) return true;
    }
    return false;
}

static bool usual_pick_day(const costs_fit_ask *ask, uint8_t weekday, bool later, int32_t *best_day) {
    uint32_t bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS);
    fit_window win = {.later = later};
    for (uint32_t index = 0; index < stored_usual(ask->book); index++) {
        const money_costs_usual_set *usual = &ask->book->usual[index];
        if (usual->line != ask->line || usual->state != MONEY_COSTS_USUAL_IS_SET || usual->number == 0u) continue;
        if ((usual->days & bit) == 0u) continue;
        if (!day_in_window(ask, usual->since_day, &win)) continue;
        if (!usual_matches_any(ask, usual, weekday)) continue;
        win.best_day = usual->since_day;
        win.found = true;
    }
    *best_day = win.best_day;
    return win.found;
}

static costs_fit_usual usual_collect_day(const costs_fit_ask *ask, int32_t day, uint8_t weekday, uint8_t from) {
    fit_cursor cursor = open_cursor(ask);
    costs_fit_usual best = {0};
    uint8_t series[MONEY_COSTS_ID_BYTES];
    while (next_series(&cursor, series)) {
        costs_fit_usual ans = usual_eval(ask, series, day, weekday);
        if (!ans.said || ans.number == 0u || ans.since_day != day) continue;
        if (!usual_better(&best, &ans)) continue;
        best = ans;
        best.from = from;
    }
    return best;
}

static costs_fit_usual fit_usual(const costs_fit_ask *ask, uint8_t weekday) {
    bool any_said = false;
    costs_fit_usual standing;
    int32_t best_day = 0;
    if (ask->book->line[ask->line - 1u].how == MONEY_COSTS_SHARE_OF_DOOR) return (costs_fit_usual){0};
    standing = usual_standing(ask, weekday, &any_said);
    if (standing.said) return standing;
    if (usual_pick_day(ask, weekday, true, &best_day)) {
        return usual_collect_day(ask, best_day, weekday, COSTS_FIT_FROM_LATER);
    }
    if (!any_said && usual_pick_day(ask, weekday, false, &best_day)) {
        return usual_collect_day(ask, best_day, weekday, COSTS_FIT_FROM_BEFORE);
    }
    return standing;
}

costs_fit_result costs_gaps_fit(const costs_fit_ask *ask) {
    costs_fit_result result = {0};
    uint8_t weekday;
    if (ask == NULL || ask->book == NULL || ask->line == 0u) return result;
    if (ask->line > ask->book->n_lines || ask->line > COSTS_LINES_CAP) return result;
    weekday = ask->book->line[ask->line - 1u].how == MONEY_COSTS_PER_MONTH ? 0u : costs_weekday(ask->day);
    result.rate = fit_rate(ask, weekday);
    result.usual = fit_usual(ask, weekday);
    return result;
}

static bool rate_ordered_at_or_after(const money_costs_rate_set *end, const money_costs_rate_set *rate) {
    if (end->since_day != rate->since_day) return end->since_day > rate->since_day;
    return end->fact > rate->fact;
}

static bool rate_not_ended(const costs_book *book, const money_costs_rate_set *rate) {
    if (!costs_rate_stands(book, rate)) return false;
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        const money_costs_rate_set *end = &book->rate[index].said;
        if (end->line != rate->line || end->state != MONEY_COSTS_RATE_IS_ENDED) continue;
        if (!costs_no_id(end->series) && !costs_same_id(end->series, rate->series)) continue;
        if (rate_ordered_at_or_after(end, rate) && costs_rate_stands(book, end)) return false;
    }
    return true;
}

static bool all_rates_agree_vat(const costs_book *book, uint32_t line, uint16_t *vat) {
    bool found = false;
    uint16_t agreed = 0u;
    if (book == NULL || line == 0u || line > book->n_lines || line > COSTS_LINES_CAP) return false;
    for (uint32_t index = 0; index < stored_rates(book); index++) {
        const money_costs_rate_set *rate = &book->rate[index].said;
        if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET || rate->amount_days == 0u) continue;
        if (!rate_not_ended(book, rate)) continue;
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

static bool same_rate_fit(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (left->from != right->from) return false;
    if (left->from == COSTS_FIT_FROM_NONE) return true;
    if (left->two_amount != right->two_amount || left->two_vat != right->two_vat || left->two_paid != right->two_paid) return false;
    if (!left->two_amount && left->amount != right->amount) return false;
    if (!left->two_vat && left->vat != right->vat) return false;
    if (!left->two_paid && left->paid != right->paid) return false;
    return (left->two_amount || left->two_vat || left->two_paid) || left->since_day == right->since_day;
}

static bool same_usual_fit(const costs_fit_usual *left, const costs_fit_usual *right) {
    if (left->said != right->said) return false;
    if (!left->said) return true;
    return left->from == right->from && left->number == right->number && left->since_day == right->since_day;
}

bool costs_gaps_same_fit(const costs_fit_result *left, const costs_fit_result *right) {
    return same_rate_fit(&left->rate, &right->rate) && same_usual_fit(&left->usual, &right->usual);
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
