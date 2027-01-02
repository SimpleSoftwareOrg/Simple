#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/tests/costs_gaps_fuzz_fit.h"

typedef struct model_lookup {
    uint32_t line;
    int32_t day;
    int32_t last;
    uint8_t weekday;
    const model_night *night;
} model_lookup;

typedef struct model_rate_scan {
    int32_t target_day;
    bool standing;
    bool any;
    bool amount;
    bool has;
    bool conflict;
    uint8_t paid;
} model_rate_scan;

static const uint8_t model_every_series[MONEY_COSTS_ID_BYTES];

static const uint8_t *model_series_at(const model_night *night, uint32_t place) {
    return night->n_series != 0u ? night->series[place] : model_every_series;
}

static uint32_t model_series_count(const model_night *night) {
    return night->n_series != 0u ? night->n_series : 1u;
}

static bool model_day_is_better(int32_t since, int32_t start_day, int32_t last, const int32_t *found_day) {
    return since > start_day && since <= last && (found_day == NULL || since < *found_day);
}

static bool model_rate_begins(const money_costs_rate_set *rate, uint8_t weekday, const model_night *night) {
    for (uint32_t slot = 0; slot < model_series_count(night); slot++) {
        const uint8_t *ser = model_series_at(night, slot);
        costs_when when = {.day = rate->since_day, .weekday = weekday};
        costs_rate_answer ans;
        if (!costs_no_id(rate->series) && !costs_same_id(rate->series, ser)) continue;
        memcpy(when.series, ser, MONEY_COSTS_ID_BYTES);
        ans = costs_rate_for(&gaps_book, rate->line, &when);
        if (ans.kind == COSTS_RATE_AMOUNT && ans.since_day == rate->since_day) return true;
    }
    return false;
}

static bool model_rate_best_day(const model_lookup *lookup, int32_t *out_day) {
    uint32_t bit = 1u << (lookup->weekday % MONEY_COSTS_WEEKDAYS);
    bool found = false;
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        const money_costs_rate_set *rate = &gaps_book.rate[index].said;
        if (rate->line != lookup->line || rate->state != MONEY_COSTS_RATE_IS_SET) continue;
        if ((rate->amount_days & bit) == 0u) continue;
        if (!model_day_is_better(rate->since_day, lookup->day, lookup->last, found ? out_day : NULL)) continue;
        if (!model_rate_begins(rate, lookup->weekday, lookup->night)) continue;
        *out_day = rate->since_day;
        found = true;
    }
    return found;
}

bool model_rate_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    model_lookup lookup = {.line = line, .day = day, .last = last,
                           .weekday = costs_weekday(day), .night = night};
    int32_t unused = 0;
    return model_rate_best_day(&lookup, &unused);
}

static bool model_usual_matches(const money_costs_usual_set *usual, const model_lookup *lookup,
                                const uint8_t want[MONEY_COSTS_ID_BYTES]) {
    uint32_t bit = 1u << (lookup->weekday % MONEY_COSTS_WEEKDAYS);
    if (usual->line != lookup->line || usual->state != MONEY_COSTS_USUAL_IS_SET) return false;
    if (usual->since_day > lookup->day || (usual->days & bit) == 0u) return false;
    return costs_same_id(usual->series, want) && costs_usual_stands(&gaps_book, usual);
}

static bool model_usual_is_newer(const money_costs_usual_set *usual, const money_costs_usual_set *best) {
    if (best == NULL || usual->since_day != best->since_day) {
        return best == NULL || usual->since_day > best->since_day;
    }
    return usual->fact > best->fact;
}

static const money_costs_usual_set *model_usual_of(const model_lookup *lookup,
                                                   const uint8_t want[MONEY_COSTS_ID_BYTES]) {
    const money_costs_usual_set *best = NULL;
    for (uint32_t index = 0; index < gaps_book.n_usual; index++) {
        const money_costs_usual_set *usual = &gaps_book.usual[index];
        if (model_usual_matches(usual, lookup, want) && model_usual_is_newer(usual, best)) best = usual;
    }
    return best;
}

static bool model_usual_on_day(const model_lookup *lookup, const uint8_t ser[MONEY_COSTS_ID_BYTES],
                               const money_costs_usual_set **out) {
    *out = model_usual_of(lookup, ser);
    if (*out == NULL) *out = model_usual_of(lookup, model_every_series);
    return *out != NULL;
}

static bool model_usual_begins(const money_costs_usual_set *usual, uint8_t weekday, const model_night *night) {
    model_lookup lookup = {.line = usual->line, .day = usual->since_day, .weekday = weekday, .night = night};
    for (uint32_t slot = 0; slot < model_series_count(night); slot++) {
        const uint8_t *ser = model_series_at(night, slot);
        const money_costs_usual_set *top = NULL;
        if (!costs_no_id(usual->series) && !costs_same_id(usual->series, ser)) continue;
        if (model_usual_on_day(&lookup, ser, &top) && top->since_day == usual->since_day) {
            return true;
        }
    }
    return false;
}

static bool model_usual_best_day(const model_lookup *lookup, int32_t *best_day) {
    uint32_t bit = 1u << (lookup->weekday % MONEY_COSTS_WEEKDAYS);
    bool found = false;
    if (gaps_book.line[lookup->line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return false;
    for (uint32_t index = 0; index < gaps_book.n_usual; index++) {
        const money_costs_usual_set *usual = &gaps_book.usual[index];
        if (usual->line != lookup->line || usual->state != MONEY_COSTS_USUAL_IS_SET) continue;
        if ((usual->days & bit) == 0u) continue;
        if (!model_day_is_better(usual->since_day, lookup->day, lookup->last, found ? best_day : NULL)) continue;
        if (!model_usual_begins(usual, lookup->weekday, lookup->night)) continue;
        *best_day = usual->since_day;
        found = true;
    }
    return found;
}

static bool model_usual_is_more(const money_costs_usual_set *one, const money_costs_usual_set *other) {
    if (other == NULL || one->number != other->number) return other == NULL || one->number > other->number;
    return one->since_day != other->since_day ? one->since_day > other->since_day : one->fact > other->fact;
}

bool model_usual_later(uint32_t line, int32_t day, int32_t last, const model_night *night) {
    model_lookup lookup = {.line = line, .day = day, .last = last,
                           .weekday = costs_weekday(day), .night = night};
    const money_costs_usual_set *top = NULL;
    int32_t best = 0;
    if (!model_usual_best_day(&lookup, &best)) return false;
    lookup.day = best;
    for (uint32_t slot = 0; slot < model_series_count(night); slot++) {
        const money_costs_usual_set *one = NULL;
        if (!model_usual_on_day(&lookup, model_series_at(night, slot), &one)) continue;
        if (one->since_day == best && model_usual_is_more(one, top)) top = one;
    }
    return top != NULL && top->number > 0u;
}

static uint8_t model_paid_of(uint32_t fact) {
    for (uint32_t index = 0; index < gaps_book.n_rates; index++) {
        if (gaps_book.rate[index].said.fact == fact) return gaps_book.rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static costs_rate_answer model_rate_for(const model_lookup *lookup, const uint8_t *series) {
    costs_when when = {.day = lookup->day, .weekday = lookup->weekday};
    memcpy(when.series, series, MONEY_COSTS_ID_BYTES);
    return costs_rate_for(&gaps_book, lookup->line, &when);
}

static bool model_rate_conflicts(const costs_rate_answer *answer, const costs_rate_answer *first, uint8_t paid) {
    return answer->amount != first->amount || answer->vat != first->vat || model_paid_of(answer->fact) != paid;
}

static bool model_rate_matches_mode(const model_rate_scan *scan, const costs_rate_answer *answer, bool is_amount) {
    if (scan->standing) return true;
    return is_amount && answer->since_day == scan->target_day;
}

static void model_rate_note_conflict(model_rate_scan *scan, const costs_rate_answer *answer,
                                     bool is_amount, const costs_rate_answer *first) {
    if (scan->standing && scan->any && scan->amount != is_amount) {
        scan->conflict = true;
    } else if (is_amount && scan->has && model_rate_conflicts(answer, first, scan->paid)) {
        scan->conflict = true;
    }
}

static void model_rate_record(model_rate_scan *scan, const costs_rate_answer *answer,
                              bool is_amount, costs_rate_answer *out) {
    if (is_amount && !scan->has) {
        *out = *answer;
        scan->paid = model_paid_of(answer->fact);
        scan->has = true;
    }
    if (!scan->any) scan->amount = is_amount;
    scan->any = true;
}

static bool model_rate_on(const model_lookup *lookup, bool standing, costs_rate_answer *out) {
    model_rate_scan scan = {.target_day = lookup->day, .standing = standing};
    for (uint32_t slot = 0; slot < model_series_count(lookup->night); slot++) {
        costs_rate_answer ans = model_rate_for(lookup, model_series_at(lookup->night, slot));
        bool is_amount = ans.kind == COSTS_RATE_AMOUNT;
        if (!model_rate_matches_mode(&scan, &ans, is_amount)) continue;
        model_rate_note_conflict(&scan, &ans, is_amount, out);
        model_rate_record(&scan, &ans, is_amount, out);
    }
    return scan.has && !scan.conflict;
}

static bool model_has_standing_rate(const model_lookup *lookup) {
    for (uint32_t slot = 0; slot < model_series_count(lookup->night); slot++) {
        if (model_rate_for(lookup, model_series_at(lookup->night, slot)).kind == COSTS_RATE_AMOUNT) return true;
    }
    return false;
}

static bool model_rate_fit(uint32_t line, int32_t start_day, const model_night *night, costs_rate_answer *out) {
    model_lookup lookup = {.line = line, .day = start_day, .last = GAPS_LAST_JAN,
                           .weekday = costs_weekday(start_day), .night = night};
    int32_t day = start_day;
    if (model_rate_on(&lookup, true, out)) return true;
    if (model_has_standing_rate(&lookup)) return false;
    if (!model_rate_best_day(&lookup, &day)) return false;
    lookup.day = day;
    return model_rate_on(&lookup, false, out);
}

static void model_usual_standing(const model_lookup *lookup, const money_costs_usual_set **out) {
    for (uint32_t slot = 0; slot < model_series_count(lookup->night); slot++) {
        const money_costs_usual_set *top = NULL;
        if (!model_usual_on_day(lookup, model_series_at(lookup->night, slot), &top)) continue;
        if (model_usual_is_more(top, *out)) *out = top;
    }
}

static bool model_usual_fit(uint32_t line, int32_t start_day, const model_night *night,
                            const money_costs_usual_set **out) {
    model_lookup lookup = {.line = line, .day = start_day, .last = GAPS_LAST_JAN,
                           .weekday = costs_weekday(start_day), .night = night};
    int32_t day = start_day;
    *out = NULL;
    model_usual_standing(&lookup, out);
    if (*out != NULL) return true;
    if (!model_usual_best_day(&lookup, &day)) return false;
    lookup.day = day;
    for (uint32_t slot = 0; slot < model_series_count(night); slot++) {
        const money_costs_usual_set *top = NULL;
        if (!model_usual_on_day(&lookup, model_series_at(night, slot), &top)) continue;
        if (top->since_day == day && model_usual_is_more(top, *out)) *out = top;
    }
    return *out != NULL;
}

static bool model_round_cents(uint32_t number, int64_t amount, int64_t *cents) {
    int64_t prod = 0;
    int64_t rounded;
    if (__builtin_mul_overflow((int64_t)number, amount, &prod)) return false;
    rounded = (prod + (prod < 0 ? -2 : 2)) / 4;
    if (rounded > MONEY_COSTS_CENTS_MAX || rounded < -MONEY_COSTS_CENTS_MAX) return false;
    *cents = rounded;
    return true;
}

__attribute__((noinline)) void gaps_model_suggest(uint32_t line, const model_night *nights, costs_gap *gap) {
    uint32_t first_off = model_first_bit(gap->nights);
    int32_t start_day = GAPS_JAN + (int32_t)first_off;
    const money_costs_usual_set *usual = NULL;
    costs_rate_answer rate = {.kind = COSTS_RATE_SILENT};
    int64_t cents = 0;
    if (gaps_book.line[line - 1].how == MONEY_COSTS_SHARE_OF_DOOR) return;
    if (gaps_book.line[line - 1].how == MONEY_COSTS_PER_PERSON_EVENT &&
        !model_events_agree(line, start_day, nights[first_off].series, nights[first_off].n_series)) return;
    if (!model_rate_fit(line, start_day, &nights[first_off], &rate)) return;
    if (!model_usual_fit(line, start_day, &nights[first_off], &usual) || usual->number == 0u) return;
    if (!model_round_cents(usual->number, rate.amount, &cents)) return;
    gap->suggested = true;
    gap->each_number = usual->number;
    gap->each_cents = cents;
    gap->since_day = rate.since_day > usual->since_day ? rate.since_day : usual->since_day;
}
