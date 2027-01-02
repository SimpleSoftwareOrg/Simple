#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_split.h"

typedef struct event_series_list {
    const uint8_t (*series)[MONEY_COSTS_ID_BYTES];
    uint32_t count;
} event_series_list;

typedef struct later_day_window {
    int32_t start_day;
    int32_t best_day;
    uint32_t weekday_bit;
} later_day_window;

typedef struct usual_query {
    uint32_t line;
    int32_t day;
    uint32_t weekday_bit;
    const uint8_t *series;
} usual_query;

typedef struct ev_fit_one {
    int64_t amount;
    int32_t r_since;
    int32_t u_since;
    uint32_t u_num;
    uint16_t vat;
    uint8_t paid;
    uint8_t r_from;
    uint8_t u_from;
    bool u_said;
} ev_fit_one;

typedef struct standing_state {
    ev_fit_one first;
    bool any_amount;
    bool any_none;
    bool agreed;
} standing_state;

static const uint8_t ev_every_series[MONEY_COSTS_ID_BYTES];

static const uint8_t *list_series_at(const event_series_list *list, uint32_t slot) {
    return list->count != 0u ? list->series[slot] : ev_every_series;
}

static uint32_t list_series_count(const event_series_list *list) {
    return list->count != 0u ? list->count : 1u;
}

static uint8_t ev_paid_of(uint32_t fact) {
    for (uint32_t index = 0u; index < gaps_book.n_rates; index++) {
        if (gaps_book.rate[index].said.fact == fact) return gaps_book.rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static costs_rate_answer ev_rate_eval(uint32_t line, int32_t day, uint8_t weekday,
                                      const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    costs_when when = {.day = day, .weekday = weekday};
    memcpy(when.series, ser, MONEY_COSTS_ID_BYTES);
    return costs_rate_for(&gaps_book, line, &when);
}

static void set_ev_rate(ev_fit_one *out, const costs_rate_answer *ans, uint8_t from) {
    out->r_from = from;
    out->amount = ans->amount;
    out->vat = ans->vat;
    out->paid = ev_paid_of(ans->fact);
    out->r_since = ans->since_day;
}

static bool ev_day_in_window(int32_t since_day, const later_day_window *window) {
    if (since_day <= window->start_day || since_day > GAPS_LAST_JAN) return false;
    return window->best_day == 0 || since_day < window->best_day;
}

static bool ev_rate_in_window(uint32_t line, const money_costs_rate_set *rate,
                              const later_day_window *window) {
    if (rate->line != line || rate->state != MONEY_COSTS_RATE_IS_SET) return false;
    if ((rate->amount_days & window->weekday_bit) == 0u) return false;
    return ev_day_in_window(rate->since_day, window);
}

static bool ev_series_matches(const uint8_t rule_series[MONEY_COSTS_ID_BYTES],
                              const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    return costs_no_id(rule_series) || costs_same_id(rule_series, ser);
}

static int32_t ev_rate_later_day(uint32_t line, int32_t first_day, uint8_t weekday,
                                 const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    later_day_window window = {.start_day = first_day, .weekday_bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS)};
    for (uint32_t index = 0u; index < gaps_book.n_rates; index++) {
        const money_costs_rate_set *rate = &gaps_book.rate[index].said;
        costs_rate_answer ans;
        if (!ev_rate_in_window(line, rate, &window) || !ev_series_matches(rate->series, ser)) continue;
        ans = ev_rate_eval(line, rate->since_day, weekday, ser);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == rate->since_day) {
            window.best_day = rate->since_day;
        }
    }
    return window.best_day;
}

static void ev_rate_fit(uint32_t line, int32_t first_day, const uint8_t ser[MONEY_COSTS_ID_BYTES], ev_fit_one *out) {
    uint8_t weekday = costs_weekday(first_day);
    costs_rate_answer ans = ev_rate_eval(line, first_day, weekday, ser);
    int32_t best;
    if (ans.kind == COSTS_RATE_AMOUNT) {
        set_ev_rate(out, &ans, COSTS_FIT_FROM_STANDING);
        return;
    }
    best = ev_rate_later_day(line, first_day, weekday, ser);
    if (best == 0) return;
    ans = ev_rate_eval(line, best, weekday, ser);
    if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == best) set_ev_rate(out, &ans, COSTS_FIT_FROM_LATER);
}

static bool ev_usual_matches(const money_costs_usual_set *usual, const usual_query *query) {
    if (usual->line != query->line || usual->state != MONEY_COSTS_USUAL_IS_SET) return false;
    if (usual->since_day > query->day || (usual->days & query->weekday_bit) == 0u) return false;
    return costs_same_id(usual->series, query->series) && costs_usual_stands(&gaps_book, usual);
}

static bool ev_usual_newer(const money_costs_usual_set *usual, const money_costs_usual_set *best) {
    if (best == NULL || usual->since_day != best->since_day) return best == NULL || usual->since_day > best->since_day;
    return usual->fact > best->fact;
}

static const money_costs_usual_set *ev_usual_of(uint32_t line, int32_t day, uint8_t weekday,
                                                const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    usual_query query = {.line = line, .day = day,
                         .weekday_bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS), .series = ser};
    const money_costs_usual_set *best = NULL;
    for (uint32_t index = 0u; index < gaps_book.n_usual; index++) {
        const money_costs_usual_set *usual = &gaps_book.usual[index];
        if (ev_usual_matches(usual, &query) && ev_usual_newer(usual, best)) best = usual;
    }
    return best;
}

static const money_costs_usual_set *ev_usual_eval(uint32_t line, int32_t day, uint8_t weekday,
                                                  const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    const money_costs_usual_set *top = ev_usual_of(line, day, weekday, ser);
    return top != NULL ? top : ev_usual_of(line, day, weekday, ev_every_series);
}

static void set_ev_usual(ev_fit_one *out, const money_costs_usual_set *top, uint8_t from) {
    out->u_said = true;
    out->u_from = from;
    out->u_num = top->number;
    out->u_since = top->since_day;
}

static bool ev_usual_in_window(uint32_t line, const money_costs_usual_set *usual,
                               const later_day_window *window) {
    if (usual->line != line || usual->state != MONEY_COSTS_USUAL_IS_SET) return false;
    if (usual->number == 0u || (usual->days & window->weekday_bit) == 0u) return false;
    return ev_day_in_window(usual->since_day, window);
}

static int32_t ev_usual_later_day(uint32_t line, int32_t first_day, uint8_t weekday,
                                  const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    later_day_window window = {.start_day = first_day, .weekday_bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS)};
    for (uint32_t index = 0u; index < gaps_book.n_usual; index++) {
        const money_costs_usual_set *usual = &gaps_book.usual[index];
        const money_costs_usual_set *top;
        if (!ev_usual_in_window(line, usual, &window) || !ev_series_matches(usual->series, ser)) continue;
        top = ev_usual_eval(line, usual->since_day, weekday, ser);
        if (top != NULL && top->number > 0u && top->since_day == usual->since_day) {
            window.best_day = usual->since_day;
        }
    }
    return window.best_day;
}

static void ev_usual_fit(uint32_t line, int32_t first_day, const uint8_t ser[MONEY_COSTS_ID_BYTES], ev_fit_one *out) {
    uint8_t weekday = costs_weekday(first_day);
    const money_costs_usual_set *top = ev_usual_eval(line, first_day, weekday, ser);
    int32_t best;
    if (top != NULL && top->number > 0u) {
        set_ev_usual(out, top, COSTS_FIT_FROM_STANDING);
        return;
    }
    best = ev_usual_later_day(line, first_day, weekday, ser);
    if (best == 0) return;
    top = ev_usual_eval(line, best, weekday, ser);
    if (top != NULL && top->number > 0u && top->since_day == best) set_ev_usual(out, top, COSTS_FIT_FROM_LATER);
}

static bool ev_same_usual(const ev_fit_one *left, const ev_fit_one *right) {
    if (left->u_said != right->u_said) return false;
    if (!left->u_said) return true;
    return left->u_from == right->u_from && left->u_num == right->u_num && left->u_since == right->u_since;
}

static bool ev_same_fit(const ev_fit_one *left, const ev_fit_one *right) {
    if (left->r_from != right->r_from || left->amount != right->amount || left->vat != right->vat) return false;
    if (left->paid != right->paid || left->r_since != right->r_since) return false;
    return ev_same_usual(left, right);
}

bool model_events_agree(uint32_t line, int32_t day,
                        const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                        uint32_t n_series) {
    ev_fit_one first = {0};
    if (n_series <= 1u) return true;
    ev_rate_fit(line, day, series[0], &first);
    ev_usual_fit(line, day, series[0], &first);
    for (uint32_t slot = 1u; slot < n_series; slot++) {
        ev_fit_one next = {0};
        ev_rate_fit(line, day, series[slot], &next);
        ev_usual_fit(line, day, series[slot], &next);
        if (!ev_same_fit(&first, &next)) return false;
    }
    return true;
}

static bool ev_same_rate(const ev_fit_one *left, const ev_fit_one *right) {
    if (left->r_from != right->r_from || left->amount != right->amount) return false;
    return left->vat == right->vat && left->paid == right->paid && left->r_since == right->r_since;
}

static bool ev_same_price(const ev_fit_one *left, const ev_fit_one *right) {
    return left->amount == right->amount && left->vat == right->vat && left->paid == right->paid;
}

static void ev_standing_step(standing_state *state, const costs_rate_answer *ans) {
    ev_fit_one next = {0};
    if (ans->kind != COSTS_RATE_AMOUNT) {
        state->any_none = true;
        return;
    }
    set_ev_rate(&next, ans, COSTS_FIT_FROM_STANDING);
    if (!state->any_amount) {
        state->first = next;
        state->any_amount = true;
    } else if (!ev_same_price(&next, &state->first)) {
        state->agreed = false;
    }
}

static bool model_standing_priced(uint32_t line, int32_t day, const event_series_list *list, bool *any_amount) {
    uint8_t weekday = costs_weekday(day);
    uint32_t count = list_series_count(list);
    standing_state state = {.agreed = true};
    for (uint32_t slot = 0u; slot < count; slot++) {
        costs_rate_answer ans = ev_rate_eval(line, day, weekday, list_series_at(list, slot));
        ev_standing_step(&state, &ans);
    }
    *any_amount = state.any_amount;
    return state.agreed && !state.any_none;
}

static bool model_later_day_matches(uint32_t line, const money_costs_rate_set *rate,
                                    const event_series_list *list, uint8_t weekday) {
    uint32_t count = list_series_count(list);
    for (uint32_t slot = 0u; slot < count; slot++) {
        const uint8_t *ser = list_series_at(list, slot);
        costs_rate_answer ans;
        if (!ev_series_matches(rate->series, ser)) continue;
        ans = ev_rate_eval(line, rate->since_day, weekday, ser);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == rate->since_day) return true;
    }
    return false;
}

static bool model_later_agree(uint32_t line, int32_t day, int32_t best, const event_series_list *list) {
    uint8_t weekday = costs_weekday(day);
    uint32_t count = list_series_count(list);
    ev_fit_one first = {0};
    bool has = false;
    for (uint32_t slot = 0u; slot < count; slot++) {
        costs_rate_answer ans = ev_rate_eval(line, best, weekday, list_series_at(list, slot));
        ev_fit_one next = {0};
        if (ans.kind != COSTS_RATE_AMOUNT || ans.since_day != best) continue;
        set_ev_rate(&next, &ans, COSTS_FIT_FROM_LATER);
        if (!has) {
            first = next;
            has = true;
        } else if (!ev_same_price(&next, &first)) {
            return false;
        }
    }
    return has;
}

static bool model_later_priced(uint32_t line, int32_t day, const event_series_list *list) {
    uint8_t weekday = costs_weekday(day);
    later_day_window window = {.start_day = day, .weekday_bit = 1u << (weekday % MONEY_COSTS_WEEKDAYS)};
    for (uint32_t index = 0u; index < gaps_book.n_rates; index++) {
        const money_costs_rate_set *rate = &gaps_book.rate[index].said;
        if (!ev_rate_in_window(line, rate, &window)) continue;
        if (model_later_day_matches(line, rate, list, weekday)) window.best_day = rate->since_day;
    }
    return window.best_day != 0 && model_later_agree(line, day, window.best_day, list);
}

static bool model_event_priced(uint32_t line, int32_t day, const event_series_list *list) {
    ev_fit_one first = {0};
    ev_rate_fit(line, day, list_series_at(list, 0u), &first);
    if (first.r_from == COSTS_FIT_FROM_NONE) return false;
    for (uint32_t slot = 1u; slot < list->count; slot++) {
        ev_fit_one next = {0};
        ev_rate_fit(line, day, list->series[slot], &next);
        if (!ev_same_rate(&first, &next)) return false;
    }
    return true;
}

bool model_day_priced(uint32_t line, int32_t day,
                      const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                      uint32_t n_series) {
    event_series_list list = {.series = series, .count = n_series};
    uint8_t how = gaps_book.line[line - 1u].how;
    bool any_amount = false;
    if (how != MONEY_COSTS_PER_HOUR && how != MONEY_COSTS_PER_PERSON_NIGHT &&
        how != MONEY_COSTS_PER_PERSON_EVENT) return false;
    if (how == MONEY_COSTS_PER_PERSON_EVENT) return model_event_priced(line, day, &list);
    if (model_standing_priced(line, day, &list, &any_amount) && any_amount) return true;
    return !any_amount && model_later_priced(line, day, &list);
}
