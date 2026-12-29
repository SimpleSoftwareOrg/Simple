#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static const char *view_month_unknown_why(uint8_t why) {
    if (why == COSTS_WHY_NO_RATE) return "there is no rate for this month";
    return why == COSTS_WHY_TWO_RATES ? "two rates say something else" : "not all of it is known";
}

static const char *view_month_row_how(const costs_book *book, const costs_night_row *row) {
    uint8_t result = 0;
    if (!row->known) return row->why == COSTS_WHY_NOT_KNOWN ? "no amount entered" : view_month_unknown_why(row->why);
    result = view_month_line_result(book, row->line);
    if (result == MONEY_COSTS_IS_SET_ASIDE) return "set aside, not spent";
    if (result == MONEY_COSTS_IS_ONCE) return "comes once";
    if (row->estimated) return "estimate, until the bill is here";
    if (row->from == COSTS_FROM_BILL) return "by bill";
    if (row->from == COSTS_FROM_ENTRY) return "entered by an owner";
    return "every month";
}

static uint8_t view_month_line_shape(const costs_night_row *row) {
    return row->known ? VIEW_MONTH_SHAPE_LINE : VIEW_MONTH_SHAPE_MISSING;
}

static void view_month_put_line_row(rows *builder, const view_month_sheet_read *read, const costs_night_row *row) {
    rows_begin(builder, view_month_line_shape(row));
    view_month_put_line_name(builder, read->book, row->line);
    view_month_put_words(builder, VIEW_MONTH_KEY_HOW, view_month_row_how(read->book, row));
    if (row->known) view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", row->cents);
    else view_month_put_words(builder, VIEW_MONTH_KEY_AMOUNT, "not known yet");
}

static uint32_t view_month_shown_lines(const costs_month *month) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < view_month_rows(month); index++) shown += month->row[index].below ? 0 : 1;
    return shown;
}

static void view_month_line_amounts(const costs_month *month, view_month_amounts *amounts) {
    uint32_t count = view_month_rows(month);
    *amounts = (view_month_amounts){.month = month};
    for (uint8_t index = 0; index < count && amounts->count < COSTS_LINES_CAP; index++) {
        if (month->row[index].below) continue;
        amounts->chosen[amounts->count] = index;
        amounts->count++;
    }
}

static bool view_month_any_estimated(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_rows(month); index++) {
        if (!month->row[index].below && month->row[index].estimated) return true;
    }
    return false;
}

static void view_month_put_lines(rows *builder, const view_month_sheet_read *read, uint8_t shape, uint64_t folded) {
    uint32_t count = view_month_rows(read->month);
    uint32_t place = 0;
    for (uint32_t index = 0; index < count; index++) {
        const costs_night_row *row = &read->month->row[index];
        if (row->below) continue;
        if (view_month_line_shape(row) == shape && (place >= COSTS_LINES_CAP || (folded >> place & 1u) == 0)) {
            view_month_put_line_row(builder, read, row);
        }
        place++;
    }
}

static void view_month_put_total(rows *builder, const view_month_sheet_read *read, bool estimated) {
    const char *name = "Together";
    rows_begin(builder, VIEW_MONTH_SHAPE_TOTAL);
    if (view_month_unknown_month_rows(read->month) > 0) name = "Known so far";
    else if (estimated) name = "Together, about";
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, name);
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", read->month->month_cents);
}

void view_month_fill_lines(rows *builder, const view_month_sheet_read *read) {
    view_month_amounts amounts;
    view_month_fold fold;
    if (!view_month_sheet_has(read->month, VIEW_MONTH_CARD_COSTS)) return;
    view_month_line_amounts(read->month, &amounts);
    uint64_t folded = view_month_folded(&amounts, VIEW_MONTH_COSTS_SINGLE);
    rows_begin(builder, VIEW_MONTH_SHAPE_COSTS);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Costs of the month");
    view_month_put_lines(builder, read, VIEW_MONTH_SHAPE_MISSING, folded);
    view_month_put_lines(builder, read, VIEW_MONTH_SHAPE_LINE, folded);
    view_month_sum_fold(&amounts, folded, &fold);
    if (fold.count > 0) view_month_put_fold(builder, &fold, false);
    view_month_put_total(builder, read, view_month_any_estimated(read->month));
}

static void view_month_put_below_row(rows *builder, const view_month_sheet_read *read, const costs_month_below *below) {
    rows_begin(builder, below->known ? VIEW_MONTH_SHAPE_BELOW : VIEW_MONTH_SHAPE_APART);
    view_month_put_line_name(builder, read->book, below->line);
    view_month_put_words(builder, VIEW_MONTH_KEY_HOW, "an investment");
    if (below->known) view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", below->cents);
    else view_month_put_words(builder, VIEW_MONTH_KEY_AMOUNT, "not known yet");
}

static void view_month_put_tips(rows *builder, int64_t tip_cents) {
    rows_begin(builder, VIEW_MONTH_SHAPE_BELOW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Tips");
    view_month_put_words(builder, VIEW_MONTH_KEY_HOW, "for the staff");
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", tip_cents);
}

static void view_month_below_amounts(const costs_month *month, uint32_t count, view_month_amounts *amounts) {
    *amounts = (view_month_amounts){.month = month, .below = true};
    for (uint8_t index = 0; index < count && index < COSTS_LINES_CAP; index++) {
        amounts->chosen[index] = index;
        amounts->count = index + 1u;
    }
}

static uint32_t view_month_shown_belows(const costs_month *month) {
    return month->has_lines ? view_month_belows(month) : 0;
}

bool view_month_sheet_has(const costs_month *month, uint32_t card) {
    if (card == VIEW_MONTH_CARD_COSTS) return month->has_lines && view_month_shown_lines(month) > 0;
    if (card == VIEW_MONTH_CARD_APART) return view_month_shown_belows(month) > 0 || month->tip_cents != 0;
    if (card == VIEW_MONTH_CARD_NIGHTS) return !view_month_empty(month);
    return true;
}

void view_month_fill_below(rows *builder, const view_month_sheet_read *read) {
    uint32_t count = view_month_shown_belows(read->month);
    view_month_amounts amounts;
    view_month_fold fold;
    if (!view_month_sheet_has(read->month, VIEW_MONTH_CARD_APART)) return;
    view_month_below_amounts(read->month, count, &amounts);
    uint64_t folded = view_month_folded(&amounts, VIEW_MONTH_BELOW_SINGLE);
    rows_begin(builder, VIEW_MONTH_SHAPE_EXTRA);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Not in the result");
    for (uint32_t index = 0; index < amounts.count; index++) {
        if ((folded >> index & 1u) == 0) view_month_put_below_row(builder, read, &read->month->below[index]);
    }
    view_month_sum_fold(&amounts, folded, &fold);
    if (fold.count > 0) view_month_put_fold(builder, &fold, true);
    if (read->month->tip_cents != 0) view_month_put_tips(builder, read->month->tip_cents);
}
