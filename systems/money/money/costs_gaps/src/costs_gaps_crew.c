#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

typedef struct series_set {
    uint8_t id[COSTS_NIGHT_EVENTS_CAP][MONEY_COSTS_ID_BYTES];
    uint32_t count;
    bool over;
} series_set;

static void add_series(series_set *set, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < set->count; index++) {
        if (costs_same_id(set->id[index], series)) return;
    }
    if (set->count >= COSTS_NIGHT_EVENTS_CAP) {
        set->over = true;
        return;
    }
    memcpy(set->id[set->count], series, MONEY_COSTS_ID_BYTES);
    set->count++;
}

static void gather_series(const costs_gaps_span *span, int32_t day, series_set *out) {
    costs_night_input one = {.book = span->input->book, .venue = span->input->venue, .sales = span->input->sales,
                             .picked = &span->scratch->picked, .day = day};
    const costs_night_scratch *gathered = &span->scratch->gathered;
    memset(out, 0, sizeof *out);
    costs_night_gather(&one, &span->scratch->gathered);
    out->over = gathered->over;
    for (uint32_t index = 0; index < gathered->n_events; index++) {
        if (!gathered->cancelled[index]) add_series(out, gathered->events[index].series);
    }
}

static bool has_series(const series_set *set, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    for (uint32_t index = 0; index < set->count; index++) {
        if (costs_same_id(set->id[index], series)) return true;
    }
    return false;
}

static bool same_series(const series_set *left, const series_set *right) {
    if (left->over || right->over || left->count != right->count) return false;
    for (uint32_t index = 0; index < left->count; index++) {
        if (!has_series(right, left->id[index])) return false;
    }
    return true;
}

static uint64_t crew_mask_of_day(const costs_gaps_span *span, int32_t day) {
    costs_night_input one = {.book = span->input->book, .venue = span->input->venue, .sales = span->input->sales,
                             .picked = &span->scratch->picked, .day = day};
    const costs_book *book = span->input->book;
    uint64_t mask = 0;
    costs_night_reckon(&one, &span->scratch->gathered, &span->scratch->reckoned);
    if (!costs_gaps_took_place(span->input, &span->scratch->gathered, day)) return 0;
    for (uint32_t line = 1; line <= book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (costs_gaps_line_skipped(book, line, day) || !costs_line_has_position(book, line, day)) continue;
        if (costs_gaps_row_missing(costs_gaps_row_of(&span->scratch->reckoned, line))) mask |= 1ULL << (line - 1u);
    }
    return mask;
}

static void fill_lines(costs_gap *gap, uint64_t mask) {
    gap->n_lines = 0;
    for (uint32_t line = 1; line <= COSTS_LINES_CAP && gap->n_lines < COSTS_GAP_LINES_MAX; line++) {
        if ((mask & (1ULL << (line - 1u))) == 0u) continue;
        gap->line[gap->n_lines] = line;
        gap->n_lines++;
    }
}

__attribute__((noinline)) static bool day_matches_series(const costs_gaps_span *span, int32_t day, const series_set *want) {
    series_set other;
    gather_series(span, day, &other);
    return same_series(want, &other);
}

__attribute__((noinline)) static bool same_crew_fit(const costs_gaps_span *span, uint64_t mask, int32_t first_day,
                                                    int32_t other_day) {
    uint32_t count = 0u;
    for (uint32_t line = 1u; line <= COSTS_LINES_CAP && count < COSTS_GAP_LINES_MAX; line++) {
        costs_fit_ask left;
        costs_fit_ask right;
        costs_fit_result lf;
        costs_fit_result rf;
        if ((mask & (1ULL << (line - 1u))) == 0u) continue;
        count++;
        left = (costs_fit_ask){.book = span->input->book, .venue = span->input->venue, .line = line,
                               .day = first_day, .month_last = span->last};
        right = left;
        right.day = other_day;
        lf = costs_gaps_fit(&left);
        rf = costs_gaps_fit(&right);
        if (!costs_gaps_same_fit(&lf, &rf)) return false;
    }
    return true;
}

__attribute__((noinline)) static uint32_t collect_group(const costs_gaps_span *span, const uint64_t masks[COSTS_MONTH_NIGHTS_CAP],
                                                        uint32_t start, uint32_t assigned) {
    uint32_t count = (uint32_t)(span->upto - span->input->first + 1);
    int32_t first_day = span->input->first + (int32_t)start;
    series_set want;
    uint32_t nights = 1u << start;
    gather_series(span, first_day, &want);
    for (uint32_t offset = start + 1u; offset < count; offset++) {
        int32_t other_day = span->input->first + (int32_t)offset;
        if ((assigned & (1u << offset)) != 0u || masks[offset] != masks[start]) continue;
        if (!day_matches_series(span, other_day, &want)) continue;
        if (same_crew_fit(span, masks[start], first_day, other_day)) nights |= 1u << offset;
    }
    return nights;
}

static uint32_t crew_night_cost(const costs_gaps_span *span, const costs_gap *base, int32_t day) {
    uint32_t total = 0u;
    uint32_t live = 0u;
    bool live_known = false;
    for (uint32_t index = 0u; index < base->n_lines; index++) {
        uint32_t line = base->line[index];
        if (span->input->book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) {
            total += 1u;
            continue;
        }
        if (!live_known) {
            live = costs_gaps_live_events(span->input->venue, day);
            live_known = true;
        }
        total += live != 0u ? live : 1u;
    }
    return total;
}

static uint32_t take_crew_part(const costs_gaps_span *span, const costs_gap *base, uint32_t remaining) {
    uint32_t part = 0u;
    uint32_t used = 0u;
    for (uint32_t offset = 0u; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        uint32_t need;
        if ((remaining & (1u << offset)) == 0u) continue;
        need = crew_night_cost(span, base, span->input->first + (int32_t)offset);
        if (part != 0u && used + need > COSTS_GAPS_SAVE_MAX) break;
        part |= 1u << offset;
        used += need;
    }
    return part;
}

__attribute__((noinline)) static void add_crew_gap(const costs_gaps_span *span, costs_gaps *out, uint32_t nights, uint64_t mask) {
    costs_gap base = {.kind = COSTS_GAP_CREW};
    fill_lines(&base, mask);
    while (nights != 0u) {
        uint32_t part = take_crew_part(span, &base, nights);
        costs_gap gap = base;
        gap.nights = part;
        gap.vat_known = costs_gaps_vat_known(span, &gap);
        costs_gaps_key(gap.key, "crew-", costs_gaps_first_day(part) + 1u, true);
        costs_gaps_insert(out, &gap);
        nights &= ~part;
    }
}

void costs_gaps_take_crew(const costs_gaps_span *span, costs_gaps *out) {
    uint64_t masks[COSTS_MONTH_NIGHTS_CAP];
    uint32_t count = (uint32_t)(span->upto - span->input->first + 1);
    uint32_t assigned = 0;
    for (uint32_t offset = 0; offset < count; offset++) {
        masks[offset] = crew_mask_of_day(span, span->input->first + (int32_t)offset);
    }
    for (uint32_t offset = 0; offset < count; offset++) {
        uint32_t nights;
        if ((assigned & (1u << offset)) != 0u || masks[offset] == 0u) continue;
        nights = collect_group(span, masks, offset, assigned);
        assigned |= nights;
        add_crew_gap(span, out, nights, masks[offset]);
    }
}
