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
    static costs_month_scratch cost_scratch;
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t count = 0u;
    if (gaps_book.line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return 1u;
    costs_pick(&gaps_book, day, day, &cost_scratch.picked);
    while (costs_night_next_event(&gaps_venue, day, &cursor, &met)) {
        costs_night_input one = {.book = &gaps_book, .venue = &gaps_venue, .sales = &gaps_sales,
                                 .picked = &cost_scratch.picked, .day = day, .only_event = met.held.identity};
        if (!met.cancelled && costs_gaps_event_missing(&one, &cost_scratch, line)) count++;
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
        out->items[out->count] = item;
        out->count++;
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

static bool model_same_rate_flags(const costs_fit_rate *left, const costs_fit_rate *right) {
    return left->two_amount == right->two_amount && left->two_vat == right->two_vat &&
           left->two_paid == right->two_paid;
}

static bool model_rate_has_conflict(const costs_fit_rate *rate) {
    return rate->two_amount || rate->two_vat || rate->two_paid;
}

static bool model_same_rate_values(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (!left->two_amount && left->amount != right->amount) return false;
    if (!left->two_vat && left->vat != right->vat) return false;
    if (!left->two_paid && left->paid != right->paid) return false;
    return model_rate_has_conflict(left) || left->since_day == right->since_day;
}

static bool model_same_rate(const costs_fit_rate *left, const costs_fit_rate *right) {
    if (left->from != right->from) return false;
    if (left->from == COSTS_FIT_FROM_NONE) return true;
    return model_same_rate_flags(left, right) && model_same_rate_values(left, right);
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
        costs_fit_result left_fit;
        costs_fit_result right_fit;
        if ((mask & (1ULL << (line - 1u))) == 0u) continue;
        count++;
        left = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                               .day = first_day, .month_last = GAPS_LAST_JAN};
        right = left;
        right.day = other_day;
        left_fit = costs_gaps_fit(&left);
        right_fit = costs_gaps_fit(&right);
        if (!model_same_fit(&left_fit, &right_fit)) return false;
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
