#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

typedef struct night_fill {
    costs_gap gap;
    bool full;
} night_fill;

static bool any_event_has_later_usual(const costs_gaps_span *span, uint32_t line, int32_t day) {
    costs_fit_ask ask = {.book = span->input->book, .venue = span->input->venue,
                         .line = line, .day = day, .month_last = span->last};
    costs_night_cursor cursor = {.step = 0u};
    costs_night_event met;
    while (costs_night_next_event(span->input->venue, day, &cursor, &met)) {
        costs_fit_result one;
        if (met.cancelled || costs_gaps_place_filled(span->input->book, line, day, met.held.identity)) continue;
        ask.only_event = met.held.identity;
        one = costs_gaps_fit(&ask);
        if (one.usual.from == COSTS_FIT_FROM_LATER && one.usual.number > 0u) return true;
    }
    return false;
}

static bool line_missing_other(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    const costs_night_row *row = costs_gaps_row_of(&span->scratch->reckoned, line);
    costs_fit_ask ask = {.book = book, .venue = span->input->venue, .line = line,
                         .day = day, .month_last = span->last};
    costs_fit_result fit;
    if (book->line[line - 1u].how == MONEY_COSTS_PER_PERSON_EVENT &&
        span->scratch->gathered.n_live == 0u) return false;
    if (row != NULL) return costs_gaps_row_missing(row);
    fit = costs_gaps_fit(&ask);
    if (fit.rate.from == COSTS_FIT_FROM_LATER) return true;
    if (fit.usual.from != COSTS_FIT_FROM_LATER) return false;
    if (fit.usual.said) return fit.usual.number > 0u;
    return any_event_has_later_usual(span, line, day);
}

bool costs_gaps_scan_day(const costs_gaps_span *span, int32_t day, costs_gaps_day_masks *masks) {
    costs_night_input one = {.book = span->input->book, .venue = span->input->venue,
                             .sales = span->input->sales, .picked = &span->scratch->picked,
                             .day = day};
    const costs_book *book = span->input->book;
    *masks = (costs_gaps_day_masks){0};
    costs_night_reckon(&one, &span->scratch->gathered, &span->scratch->reckoned);
    if (!costs_night_took_place(&one, &span->scratch->gathered)) return false;
    if (costs_night_day_open(&one, &span->scratch->gathered)) return false;
    for (uint32_t line = 1u; line <= book->n_lines && line <= COSTS_LINES_CAP; line++) {
        uint64_t bit = 1ULL << (line - 1u);
        if (costs_gaps_line_skipped(book, line, day)) continue;
        if (costs_gaps_is_crew(span, line, day)) {
            if (costs_gaps_row_missing(costs_gaps_row_of(&span->scratch->reckoned, line))) masks->crew |= bit;
        } else if (line_missing_other(span, line, day)) {
            masks->other |= bit;
        }
    }
    return true;
}

static void add_mask_lines(const costs_gaps_span *span, int32_t day, uint64_t mask, night_fill *fill) {
    for (uint32_t line = 1u; line <= COSTS_LINES_CAP && !fill->full; line++) {
        uint32_t need;
        if ((mask & (1ULL << (line - 1u))) == 0u) continue;
        if (fill->gap.n_lines >= COSTS_GAP_LINES_MAX) {
            fill->full = true;
            break;
        }
        need = costs_gaps_line_cost(span, line, day);
        if (fill->gap.n_lines != 0u && fill->gap.entries + need > COSTS_GAPS_SAVE_MAX) {
            fill->full = true;
            break;
        }
        fill->gap.line[fill->gap.n_lines] = line;
        fill->gap.n_lines++;
        fill->gap.entries += need;
    }
}

static void add_night_gap(const costs_gaps_span *span, int32_t day, const costs_gaps_day_masks *masks, costs_gaps *out) {
    uint32_t offset = (uint32_t)(day - span->input->first);
    night_fill fill = {.gap = {.nights = 1u << offset, .kind = COSTS_GAP_NIGHT}};
    add_mask_lines(span, day, masks->crew, &fill);
    add_mask_lines(span, day, masks->other, &fill);
    if (fill.gap.n_lines == 0u) return;
    fill.gap.vat_known = costs_gaps_vat_known(span, &fill.gap);
    costs_gaps_key(fill.gap.key, "night-", offset + 1u, true);
    costs_gaps_insert(out, &fill.gap);
}

void costs_gaps_take_nights(const costs_gaps_span *span, costs_gaps *out) {
    for (int32_t day = span->input->first; day <= span->upto; day++) {
        costs_gaps_day_masks masks;
        if (!costs_gaps_scan_day(span, day, &masks)) continue;
        if (masks.crew != 0u || masks.other != 0u) add_night_gap(span, day, &masks, out);
    }
}
