#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static const char *view_month_why(uint8_t why) {
    if (why == COSTS_WHY_NOT_KNOWN) return "no_entry";
    if (why == COSTS_WHY_NO_RATE) return "no_rate";
    return why == COSTS_WHY_TWO_RATES ? "two_rates" : "part";
}

static const char *view_month_result(uint8_t result) {
    if (result == MONEY_COSTS_IS_SET_ASIDE) return "aside";
    return result == MONEY_COSTS_IS_ONCE ? "once" : "cost";
}

static const char *view_month_source(uint8_t from) {
    if (from == COSTS_FROM_BILL) return "bill";
    return from == COSTS_FROM_ENTRY ? "entry" : "rate";
}

static void view_month_put_line(rows *builder, const view_month_sheet_read *read, const costs_night_row *row) {
    rows_begin(builder, VIEW_MONTH_SHAPE_LINE);
    view_month_put_line_name(builder, read->book, row->line);
    view_month_put_words(builder, VIEW_MONTH_KEY_RESULT, view_month_result(view_month_line_result(read->book, row->line)));
    view_month_put_switch(builder, VIEW_MONTH_KEY_ESTIMATED, row->estimated);
    view_month_put_words(builder, VIEW_MONTH_KEY_SOURCE, row->known ? view_month_source(row->from) : view_month_why(row->why));
    view_month_put_known(builder, VIEW_MONTH_KEY_CENTS, row->known, row->cents);
}

static void view_month_put_below(rows *builder, const view_month_sheet_read *read, const costs_month_below *below) {
    rows_begin(builder, VIEW_MONTH_SHAPE_BELOW);
    view_month_put_line_name(builder, read->book, below->line);
    view_month_put_known(builder, VIEW_MONTH_KEY_CENTS, below->known, below->cents);
    view_month_put_switch(builder, VIEW_MONTH_KEY_ESTIMATED, below->estimated);
}

static void view_month_line_amounts(const costs_month *month, view_month_amounts *amounts) {
    uint32_t count = view_month_rows(month);
    *amounts = (view_month_amounts){.month = month};
    for (uint8_t index = 0; index < count; index++) {
        if (month->row[index].below) continue;
        amounts->chosen[amounts->count] = index;
        amounts->count++;
    }
}

static void view_month_below_amounts(const costs_month *month, view_month_amounts *amounts) {
    uint32_t count = view_month_belows(month);
    *amounts = (view_month_amounts){.month = month, .count = count, .below = true};
    for (uint8_t index = 0; index < count; index++) amounts->chosen[index] = index;
}

static void view_month_put_lines(rows *builder, const view_month_sheet_read *read, const view_month_amounts *amounts, uint64_t folded) {
    for (uint32_t pass = 0; pass < VIEW_MONTH_PASSES; pass++) {
        for (uint32_t place = 0; place < amounts->count; place++) {
            const costs_night_row *row = &read->month->row[amounts->chosen[place]];
            if (row->known == (pass != 0) && view_month_stays(folded, place)) view_month_put_line(builder, read, row);
        }
    }
}

static void view_month_put_belows(rows *builder, const view_month_sheet_read *read, const view_month_amounts *amounts, uint64_t folded) {
    for (uint32_t pass = 0; pass < VIEW_MONTH_PASSES; pass++) {
        for (uint32_t place = 0; place < amounts->count; place++) {
            const costs_month_below *below = &read->month->below[amounts->chosen[place]];
            if (below->known == (pass != 0) && view_month_stays(folded, place)) view_month_put_below(builder, read, below);
        }
    }
}

void view_month_fill_lines(rows *builder, const view_month_sheet_read *read) {
    view_month_amounts amounts;
    view_month_fold fold;
    if (!read->month->has_lines) return;
    view_month_line_amounts(read->month, &amounts);
    uint64_t folded = view_month_folded(&amounts, VIEW_MONTH_COSTS_SINGLE);
    view_month_put_lines(builder, read, &amounts, folded);
    view_month_sum_fold(&amounts, folded, &fold);
    view_month_put_fold(builder, &fold, VIEW_MONTH_SHAPE_MORE);
}

void view_month_fill_below(rows *builder, const view_month_sheet_read *read) {
    view_month_amounts amounts;
    view_month_fold fold;
    if (!read->month->has_lines) return;
    view_month_below_amounts(read->month, &amounts);
    uint64_t folded = view_month_folded(&amounts, VIEW_MONTH_BELOW_SINGLE);
    view_month_put_belows(builder, read, &amounts, folded);
    view_month_sum_fold(&amounts, folded, &fold);
    view_month_put_fold(builder, &fold, VIEW_MONTH_SHAPE_MORE_BELOW);
}

static bool view_month_has_lines(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_rows(month); index++) {
        if (!month->row[index].below) return month->has_lines;
    }
    return false;
}

bool view_month_sheet_has(const costs_month *month, uint32_t card) {
    if (card == VIEW_MONTH_CARD_COSTS) return view_month_has_lines(month);
    if (card == VIEW_MONTH_CARD_APART) return (month->has_lines && view_month_belows(month) > 0) || month->tip_cents != 0 || month->n_tips_unknown != 0;
    return card != VIEW_MONTH_CARD_NIGHTS || !view_month_empty(month);
}
