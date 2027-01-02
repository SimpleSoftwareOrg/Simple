#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_split.h"

uint32_t model_count_bits(uint32_t mask) {
    uint32_t count = 0u;
    for (uint32_t bit = 0u; bit < COSTS_MONTH_NIGHTS_CAP; bit++) count += (mask >> bit) & 1u;
    return count;
}

uint32_t model_first_bit(uint32_t mask) {
    for (uint32_t bit = 0u; bit < COSTS_MONTH_NIGHTS_CAP; bit++) {
        if ((mask & (1u << bit)) != 0u) return bit;
    }
    return 0u;
}

static bool model_before(const costs_gap *left, const costs_gap *right) {
    uint32_t left_n = model_count_bits(left->nights);
    uint32_t right_n = model_count_bits(right->nights);
    if (left_n != right_n) return left_n > right_n;
    if (left->kind != right->kind) return left->kind < right->kind;
    if (left->kind == COSTS_GAP_CREW) return model_first_bit(left->nights) < model_first_bit(right->nights);
    if (left->line[0] != right->line[0]) return left->line[0] < right->line[0];
    return model_first_bit(left->nights) < model_first_bit(right->nights);
}

void model_sort_gaps(costs_gap *list, uint32_t count) {
    for (uint32_t outer = 0u; outer < count; outer++) {
        for (uint32_t inner = outer + 1u; inner < count; inner++) {
            if (!model_before(&list[inner], &list[outer])) continue;
            costs_gap swap = list[outer];
            list[outer] = list[inner];
            list[inner] = swap;
        }
    }
}

static bool model_place_filled(uint32_t line, int32_t day, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_place place = {.line = line, .day = day, .part = 0u};
    uint32_t bill_fact = 0u;
    if (event != NULL) memcpy(place.event, event, MONEY_COSTS_ID_BYTES);
    return costs_entered(&gaps_book, &place) != NULL || costs_billed(&gaps_book, &place, &bill_fact) != NULL;
}

static uint32_t model_line_cost(uint32_t line, int32_t day) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t count = 0u;
    if (gaps_book.line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return 1u;
    while (costs_night_next_event(&gaps_venue, day, &cursor, &met)) {
        if (!met.cancelled && !model_place_filled(line, day, met.held.identity)) count++;
    }
    return count != 0u ? count : 1u;
}

static uint32_t model_night_cost(const costs_gap *base, int32_t day, bool crew) {
    uint32_t total = 0u;
    if (!crew) return model_line_cost(base->line[0], day);
    for (uint32_t idx = 0u; idx < base->n_lines; idx++) total += model_line_cost(base->line[idx], day);
    return total;
}

uint32_t model_take_part(const costs_gap *base, uint32_t remaining, bool crew, uint32_t *entries) {
    uint32_t part = 0u;
    uint32_t used = 0u;
    for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        uint32_t need;
        if ((remaining & (1u << off)) == 0u) continue;
        need = model_night_cost(base, GAPS_JAN + (int32_t)off, crew);
        if (part != 0u && used + need > COSTS_GAPS_SAVE_MAX) break;
        part |= 1u << off;
        used += need;
    }
    *entries = used;
    return part;
}

void model_emit_crew_parts(fuzz_gap_list *out, costs_gap base, uint32_t nights) {
    while (nights != 0u) {
        uint32_t entries = 0u;
        uint32_t part = model_take_part(&base, nights, true, &entries);
        costs_gap item = base;
        item.nights = part;
        item.entries = entries;
        item.priced = true;
        (void)snprintf(item.key, sizeof item.key, "crew-%02u", model_first_bit(part) + 1u);
        out->items[out->count++] = item;
        nights &= ~part;
    }
}

static uint32_t model_filled_day(uint32_t line, int32_t day) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t filled = 0u;
    if (gaps_book.line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) {
        return model_place_filled(line, day, NULL) ? 1u : 0u;
    }
    while (costs_night_next_event(&gaps_venue, day, &cursor, &met)) {
        if (!met.cancelled && model_place_filled(line, day, met.held.identity)) filled++;
    }
    return filled;
}

bool model_line_use_day(uint32_t line, uint32_t nights) {
    uint32_t first_off = model_first_bit(nights);
    uint32_t prior = 0u;
    for (uint32_t off = 0u; off < first_off; off++) prior += model_filled_day(line, GAPS_JAN + (int32_t)off);
    return prior > 0u;
}

static bool model_place_vat_known(uint32_t line, int32_t day, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_fit_ask ask = {.book = &gaps_book, .venue = &gaps_venue, .only_event = event,
                         .line = line, .day = day, .month_last = GAPS_LAST_JAN};
    return costs_gaps_vat_of(&ask, NULL, NULL);
}

static bool model_day_line_vat_known(uint32_t line, int32_t day) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    bool checked = false;
    if (gaps_book.line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return model_place_vat_known(line, day, NULL);
    while (costs_night_next_event(&gaps_venue, day, &cursor, &met)) {
        if (met.cancelled || model_place_filled(line, day, met.held.identity)) continue;
        checked = true;
        if (!model_place_vat_known(line, day, met.held.identity)) return false;
    }
    return checked ? true : model_place_vat_known(line, day, NULL);
}

bool model_gap_vat_known(const costs_gap *gap) {
    if (gap->kind == COSTS_GAP_BILL) return model_place_vat_known(gap->line[0], GAPS_JAN, NULL);
    for (uint32_t off = 0u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) == 0u) continue;
        for (uint32_t slot = 0u; slot < gap->n_lines && slot < COSTS_GAP_LINES_MAX; slot++) {
            if (!model_day_line_vat_known(gap->line[slot], GAPS_JAN + (int32_t)off)) return false;
        }
    }
    return true;
}

static bool model_same_rate(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (left->from != right->from) return false;
    if (left->from == COSTS_FIT_FROM_NONE) return true;
    if (left->two_amount != right->two_amount || left->two_vat != right->two_vat || left->two_paid != right->two_paid) return false;
    if (!left->two_amount && left->amount != right->amount) return false;
    if (!left->two_vat && left->vat != right->vat) return false;
    if (!left->two_paid && left->paid != right->paid) return false;
    return (left->two_amount || left->two_vat || left->two_paid) || left->since_day == right->since_day;
}

static bool model_same_usual(const costs_fit_usual *left, const costs_fit_usual *right) {
    if (left->said != right->said) return false;
    if (!left->said) return true;
    return left->from == right->from && left->number == right->number && left->since_day == right->since_day;
}

bool model_same_fit(const costs_fit_result *left, const costs_fit_result *right) {
    return model_same_rate(&left->rate, &right->rate) && model_same_usual(&left->usual, &right->usual);
}

bool model_same_crew_fit(uint64_t mask, int32_t first_day, int32_t other_day) {
    uint32_t count = 0u;
    for (uint32_t line = 1u; line <= COSTS_LINES_CAP && count < COSTS_GAP_LINES_MAX; line++) {
        costs_fit_ask left;
        costs_fit_ask right;
        costs_fit_result lf;
        costs_fit_result rf;
        if ((mask & (1ULL << (line - 1u))) == 0u) continue;
        count++;
        left = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                               .day = first_day, .month_last = GAPS_LAST_JAN};
        right = left;
        right.day = other_day;
        lf = costs_gaps_fit(&left);
        rf = costs_gaps_fit(&right);
        if (!model_same_fit(&lf, &rf)) return false;
    }
    return true;
}

uint32_t model_line_group(uint32_t line, uint32_t remaining, uint32_t start) {
    costs_fit_ask ask = {.book = &gaps_book, .venue = &gaps_venue, .line = line,
                         .day = GAPS_JAN + (int32_t)start, .month_last = GAPS_LAST_JAN};
    costs_fit_result want = costs_gaps_fit(&ask);
    uint32_t group = 1u << start;
    for (uint32_t off = start + 1u; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        costs_fit_result other;
        if ((remaining & (1u << off)) == 0u) continue;
        ask.day = GAPS_JAN + (int32_t)off;
        other = costs_gaps_fit(&ask);
        if (model_same_fit(&want, &other)) group |= 1u << off;
    }
    return group;
}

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

static uint8_t ev_paid_of(uint32_t fact) {
    for (uint32_t i = 0u; i < gaps_book.n_rates; i++) {
        if (gaps_book.rate[i].said.fact == fact) return gaps_book.rate[i].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static costs_rate_answer ev_rate_eval(uint32_t line, int32_t day, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    costs_when when = {.day = day, .weekday = wd};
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

static int32_t ev_rate_later_day(uint32_t line, int32_t d0, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    int32_t best = 0;
    for (uint32_t i = 0u; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        costs_rate_answer ans;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET || (r->amount_days & bit) == 0u) continue;
        if (r->since_day <= d0 || r->since_day > GAPS_LAST_JAN || (best != 0 && r->since_day >= best)) continue;
        if (!costs_no_id(r->series) && !costs_same_id(r->series, ser)) continue;
        ans = ev_rate_eval(line, r->since_day, wd, ser);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == r->since_day) best = r->since_day;
    }
    return best;
}

static void ev_rate_fit(uint32_t line, int32_t d0, const uint8_t ser[MONEY_COSTS_ID_BYTES], ev_fit_one *out) {
    uint8_t wd = costs_weekday(d0);
    costs_rate_answer ans = ev_rate_eval(line, d0, wd, ser);
    int32_t best;
    if (ans.kind == COSTS_RATE_AMOUNT) {
        set_ev_rate(out, &ans, COSTS_FIT_FROM_STANDING);
        return;
    }
    best = ev_rate_later_day(line, d0, wd, ser);
    if (best == 0) return;
    ans = ev_rate_eval(line, best, wd, ser);
    if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == best) set_ev_rate(out, &ans, COSTS_FIT_FROM_LATER);
}

static const money_costs_usual_set *ev_usual_of(uint32_t line, int32_t day, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    const money_costs_usual_set *best = NULL;
    for (uint32_t i = 0u; i < gaps_book.n_usual; i++) {
        const money_costs_usual_set *u = &gaps_book.usual[i];
        if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET || u->since_day > day) continue;
        if ((u->days & bit) == 0u || !costs_same_id(u->series, ser) || !costs_usual_stands(&gaps_book, u)) continue;
        if (best == NULL || u->since_day > best->since_day || (u->since_day == best->since_day && u->fact > best->fact)) best = u;
    }
    return best;
}

static const money_costs_usual_set *ev_usual_eval(uint32_t line, int32_t day, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    const money_costs_usual_set *top = ev_usual_of(line, day, wd, ser);
    return top != NULL ? top : ev_usual_of(line, day, wd, every);
}

static void set_ev_usual(ev_fit_one *out, const money_costs_usual_set *top, uint8_t from) {
    out->u_said = true;
    out->u_from = from;
    out->u_num = top->number;
    out->u_since = top->since_day;
}

static int32_t ev_usual_later_day(uint32_t line, int32_t d0, uint8_t wd, const uint8_t ser[MONEY_COSTS_ID_BYTES]) {
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    int32_t best = 0;
    for (uint32_t i = 0u; i < gaps_book.n_usual; i++) {
        const money_costs_usual_set *u = &gaps_book.usual[i];
        const money_costs_usual_set *top;
        if (u->line != line || u->state != MONEY_COSTS_USUAL_IS_SET || u->number == 0u || (u->days & bit) == 0u) continue;
        if (u->since_day <= d0 || u->since_day > GAPS_LAST_JAN || (best != 0 && u->since_day >= best)) continue;
        if (!costs_no_id(u->series) && !costs_same_id(u->series, ser)) continue;
        top = ev_usual_eval(line, u->since_day, wd, ser);
        if (top != NULL && top->number > 0u && top->since_day == u->since_day) best = u->since_day;
    }
    return best;
}

static void ev_usual_fit(uint32_t line, int32_t d0, const uint8_t ser[MONEY_COSTS_ID_BYTES], ev_fit_one *out) {
    uint8_t wd = costs_weekday(d0);
    const money_costs_usual_set *top = ev_usual_eval(line, d0, wd, ser);
    int32_t best;
    if (top != NULL && top->number > 0u) {
        set_ev_usual(out, top, COSTS_FIT_FROM_STANDING);
        return;
    }
    best = ev_usual_later_day(line, d0, wd, ser);
    if (best == 0) return;
    top = ev_usual_eval(line, best, wd, ser);
    if (top != NULL && top->number > 0u && top->since_day == best) set_ev_usual(out, top, COSTS_FIT_FROM_LATER);
}

static bool ev_same_fit(const ev_fit_one *left, const ev_fit_one *right) {
    if (left->r_from != right->r_from || left->amount != right->amount || left->vat != right->vat) return false;
    if (left->paid != right->paid || left->r_since != right->r_since) return false;
    if (left->u_said != right->u_said) return false;
    return !left->u_said || (left->u_from == right->u_from && left->u_num == right->u_num && left->u_since == right->u_since);
}

bool model_events_agree(uint32_t line, int32_t day,
                        const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                        uint32_t n_series) {
    ev_fit_one first = {0};
    if (n_series <= 1u) return true;
    ev_rate_fit(line, day, series[0], &first);
    ev_usual_fit(line, day, series[0], &first);
    for (uint32_t s = 1u; s < n_series; s++) {
        ev_fit_one next = {0};
        ev_rate_fit(line, day, series[s], &next);
        ev_usual_fit(line, day, series[s], &next);
        if (!ev_same_fit(&first, &next)) return false;
    }
    return true;
}

static bool ev_same_rate(const ev_fit_one *left, const ev_fit_one *right) {
    if (left->r_from != right->r_from || left->amount != right->amount) return false;
    return left->vat == right->vat && left->paid == right->paid && left->r_since == right->r_since;
}

static bool model_standing_priced(uint32_t line, int32_t day,
                                  const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                                  uint32_t n_series, bool *any_amt) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint8_t wd = costs_weekday(day);
    uint32_t count = n_series != 0u ? n_series : 1u;
    ev_fit_one first = {0};
    bool any_non = false;
    bool ok = true;
    *any_amt = false;
    for (uint32_t s = 0u; s < count; s++) {
        costs_rate_answer ans = ev_rate_eval(line, day, wd, n_series != 0u ? series[s] : every);
        ev_fit_one next = {0};
        if (ans.kind != COSTS_RATE_AMOUNT) { any_non = true; continue; }
        set_ev_rate(&next, &ans, COSTS_FIT_FROM_STANDING);
        if (!*any_amt) { first = next; *any_amt = true; }
        else if (next.amount != first.amount || next.vat != first.vat || next.paid != first.paid) ok = false;
    }
    return ok && !any_non;
}

static bool model_later_day_matches(uint32_t line, const money_costs_rate_set *r,
                                    const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                                    uint32_t n_series, uint8_t wd) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint32_t count = n_series != 0u ? n_series : 1u;
    for (uint32_t s = 0u; s < count; s++) {
        const uint8_t *ser = n_series != 0u ? series[s] : every;
        costs_rate_answer ans;
        if (!costs_no_id(r->series) && !costs_same_id(r->series, ser)) continue;
        ans = ev_rate_eval(line, r->since_day, wd, ser);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == r->since_day) return true;
    }
    return false;
}

static bool model_later_agree(uint32_t line, int32_t day, int32_t best,
                              const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                              uint32_t n_series) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint8_t wd = costs_weekday(day);
    uint32_t count = n_series != 0u ? n_series : 1u;
    ev_fit_one first = {0};
    bool has = false;
    for (uint32_t s = 0u; s < count; s++) {
        costs_rate_answer ans = ev_rate_eval(line, best, wd, n_series != 0u ? series[s] : every);
        ev_fit_one next = {0};
        if (ans.kind != COSTS_RATE_AMOUNT || ans.since_day != best) continue;
        set_ev_rate(&next, &ans, COSTS_FIT_FROM_LATER);
        if (!has) { first = next; has = true; }
        else if (next.amount != first.amount || next.vat != first.vat || next.paid != first.paid) return false;
    }
    return has;
}

static bool model_later_priced(uint32_t line, int32_t day,
                               const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                               uint32_t n_series) {
    uint8_t wd = costs_weekday(day);
    uint32_t bit = 1u << (wd % MONEY_COSTS_WEEKDAYS);
    int32_t best = 0;
    for (uint32_t i = 0u; i < gaps_book.n_rates; i++) {
        const money_costs_rate_set *r = &gaps_book.rate[i].said;
        if (r->line != line || r->state != MONEY_COSTS_RATE_IS_SET || (r->amount_days & bit) == 0u) continue;
        if (r->since_day <= day || r->since_day > GAPS_LAST_JAN || (best != 0 && r->since_day >= best)) continue;
        if (model_later_day_matches(line, r, series, n_series, wd)) best = r->since_day;
    }
    return best != 0 && model_later_agree(line, day, best, series, n_series);
}

static bool model_event_priced(uint32_t line, int32_t day,
                               const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                               uint32_t n_series) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    ev_fit_one first = {0};
    ev_rate_fit(line, day, n_series != 0u ? series[0] : every, &first);
    if (first.r_from == COSTS_FIT_FROM_NONE) return false;
    for (uint32_t s = 1u; s < n_series; s++) {
        ev_fit_one next = {0};
        ev_rate_fit(line, day, series[s], &next);
        if (!ev_same_rate(&first, &next)) return false;
    }
    return true;
}

bool model_day_priced(uint32_t line, int32_t day,
                      const uint8_t series[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES],
                      uint32_t n_series) {
    uint8_t how = gaps_book.line[line - 1u].how;
    bool any_amt = false;
    if (how != MONEY_COSTS_PER_HOUR && how != MONEY_COSTS_PER_PERSON_NIGHT &&
        how != MONEY_COSTS_PER_PERSON_EVENT) return false;
    if (how == MONEY_COSTS_PER_PERSON_EVENT) return model_event_priced(line, day, series, n_series);
    if (model_standing_priced(line, day, series, n_series, &any_amt) && any_amt) return true;
    return !any_amt && model_later_priced(line, day, series, n_series);
}
