#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTH_NEXT_DAYS = 31 };

uint32_t view_month_nights(const costs_month *month) {
    return month->n_nights < COSTS_MONTH_NIGHTS_CAP ? month->n_nights : COSTS_MONTH_NIGHTS_CAP;
}

uint32_t view_month_rows(const costs_month *month) {
    return month->n_rows < COSTS_LINES_CAP ? month->n_rows : COSTS_LINES_CAP;
}

uint32_t view_month_belows(const costs_month *month) {
    return month->n_below < COSTS_LINES_CAP ? month->n_below : COSTS_LINES_CAP;
}

uint32_t view_month_unknown_lines(const costs_month *month) {
    uint32_t unknown = 0;
    for (uint32_t index = 0; index < view_month_rows(month); index++) unknown += !month->row[index].below && !month->row[index].known ? 1u : 0u;
    return unknown;
}

static bool view_month_any_estimated(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_rows(month); index++) {
        if (!month->row[index].below && month->row[index].estimated) return true;
    }
    return false;
}

static bool view_month_cost_entered(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_rows(month); index++) {
        if (month->row[index].known) return true;
    }
    for (uint32_t index = 0; index < view_month_belows(month); index++) {
        if (month->below[index].known) return true;
    }
    return month->ahead_cents != 0 || month->ahead_below_cents != 0;
}

static bool view_month_beyond(const costs_month *month) {
    return (month->gaps & (COSTS_MONTH_GAP_LIMIT | COSTS_MONTH_GAP_OVERFLOW)) != 0;
}

bool view_month_empty(const costs_month *month) {
    if (!month->begun || view_month_beyond(month)) return false;
    if (view_month_nights(month) > 0 || month->n_with_income > 0 || month->n_incomplete > 0) return false;
    if (month->gross_cents != 0 || month->tip_cents != 0) return false;
    return !month->has_lines || !view_month_cost_entered(month);
}

static bool view_month_whole(const costs_month *month) {
    return month->has_lines && view_month_unknown_lines(month) == 0 && month->n_incomplete == 0 && costs_month_goods_whole(&month->goods);
}

static bool view_month_income_whole(const costs_month *month) {
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        const costs_month_night *night = &month->night[index];
        if (night->income_state == COSTS_NIGHT_SALES_NO_VAT) return false;
        if (night->took_place && night->income_state != COSTS_NIGHT_SALES_KNOWN) return false;
    }
    return true;
}

static void view_month_put_states(rows *builder, const costs_month *month) {
    view_month_put_switch(builder, VIEW_MONTH_KEY_BEGUN, month->begun);
    view_month_put_switch(builder, VIEW_MONTH_KEY_SO_FAR, month->open || month->n_not_final > 0);
    view_month_put_switch(builder, VIEW_MONTH_KEY_EMPTY, view_month_empty(month));
    view_month_put_switch(builder, VIEW_MONTH_KEY_RECKONED, month->has_lines);
    view_month_put_switch(builder, VIEW_MONTH_KEY_KNOWN, month->left_known && !view_month_empty(month));
    view_month_put_switch(builder, VIEW_MONTH_KEY_WHOLE, view_month_whole(month));
    view_month_put_switch(builder, VIEW_MONTH_KEY_INCOME_WHOLE, view_month_income_whole(month));
    view_month_put_switch(builder, VIEW_MONTH_KEY_ESTIMATED, month->has_lines && month->estimated);
    view_month_put_switch(builder, VIEW_MONTH_KEY_BEYOND, view_month_beyond(month));
}

static void view_month_put_cost(rows *builder, const costs_month *month, bool known) {
    int64_t cost = month->goods.known ? month->goods.net_cents : 0;
    bool over = __builtin_add_overflow(cost, month->night_cents, &cost) || __builtin_add_overflow(cost, month->month_cents, &cost);
    view_month_put_known(builder, VIEW_MONTH_KEY_COST, known && !over, cost);
}

static bool view_month_tips_told(const costs_month *month) {
    return month->n_tips_unknown == 0 || month->n_tips_known != 0 || month->tip_cents != 0;
}

static uint32_t view_month_held_nights(const costs_month *month) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        if (month->night[index].took_place) held++;
    }
    return held;
}

static void view_month_put_sums(rows *builder, const costs_month *month) {
    bool income = month->begun && month->sums_known;
    bool lines = month->has_lines && month->sums_known;
    view_month_put_known(builder, VIEW_MONTH_KEY_GROSS, income, month->gross_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_NET, income && month->net_known, month->net_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_TIPS, month->sums_known && view_month_tips_told(month), month->tip_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_NIGHTS_COST, lines && month->begun, month->night_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_MONTH_COST, lines, month->month_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_LATER, lines, month->ahead_cents);
    view_month_put_known(builder, VIEW_MONTH_KEY_LATER_BELOW, lines, month->ahead_below_cents);
    view_month_put_cost(builder, month, lines && month->begun);
}

static void view_month_put_open_day(rows *builder, const costs_month *month) {
    int32_t newest = 0;
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        const costs_month_night *night = &month->night[index];
        if (!night->final && night->day > newest) newest = night->day;
    }
    if (newest > 0) rows_signed(builder, VIEW_MONTH_KEY_OPEN_DAY, newest);
}

static void view_month_put_counts(rows *builder, const costs_month *month) {
    rows_unsigned(builder, VIEW_MONTH_KEY_TIPS_UNKNOWN, month->n_tips_unknown);
    rows_unsigned(builder, VIEW_MONTH_KEY_NIGHTS, view_month_held_nights(month));
    rows_unsigned(builder, VIEW_MONTH_KEY_INCOME_NIGHTS, month->n_with_income);
    rows_unsigned(builder, VIEW_MONTH_KEY_TO_COME, month->n_to_come);
    rows_unsigned(builder, VIEW_MONTH_KEY_OPEN, month->n_not_final);
    view_month_put_open_day(builder, month);
    if (!month->has_lines) return;
    rows_unsigned(builder, VIEW_MONTH_KEY_INCOMPLETE, month->n_incomplete);
    rows_unsigned(builder, VIEW_MONTH_KEY_UNKNOWN, view_month_unknown_lines(month));
    view_month_put_switch(builder, VIEW_MONTH_KEY_ABOUT, view_month_any_estimated(month));
}

void view_month_fill_month(rows *builder, const view_month_sheet_read *read) {
    char month[WORDS_MONTH_BYTES];
    rows_text(builder, VIEW_MONTH_KEY_ID, (core_str_t){month, words_month_text(read->first, month, sizeof month)});
    rows_signed(builder, VIEW_MONTH_KEY_MONTH_DAY, read->first);
    view_month_put_states(builder, read->month);
    view_month_put_sums(builder, read->month);
    view_month_put_counts(builder, read->month);
}

void view_month_fill_goods(rows *builder, const costs_month *month) {
    const costs_month_goods *goods = &month->goods;
    if (!month->has_lines) return;
    view_month_put_known(builder, VIEW_MONTH_KEY_GOODS, goods->known, goods->net_cents);
    view_month_put_switch(builder, VIEW_MONTH_KEY_GOODS_WHOLE, costs_month_goods_whole(goods));
    rows_unsigned(builder, VIEW_MONTH_KEY_SOLD, goods->units_sold);
    rows_unsigned(builder, VIEW_MONTH_KEY_COVERED, goods->units_covered);
    rows_unsigned(builder, VIEW_MONTH_KEY_NO_PRICE, goods->items_without_price);
    rows_unsigned(builder, VIEW_MONTH_KEY_NO_RECIPE, goods->products_without_recipe);
    rows_unsigned(builder, VIEW_MONTH_KEY_UNCOUNTED, goods->nights_without);
}

static void view_month_put_side(rows *builder, int32_t day, const char *side) {
    char month[WORDS_MONTH_BYTES];
    size_t length = words_month_text(day, month, sizeof month);
    rows_begin(builder, VIEW_MONTH_SHAPE_SIDE);
    view_month_put_words(builder, VIEW_MONTH_KEY_ID, side);
    view_month_put_words(builder, VIEW_MONTH_KEY_SIDE, side);
    rows_signed(builder, VIEW_MONTH_KEY_MONTH_DAY, day);
    view_month_put_link(builder, "money_month:", month, length);
}

void view_month_fill_sides(rows *builder, const view_month_sheet_read *read) {
    int32_t after = read->first + VIEW_MONTH_NEXT_DAYS;
    if (read->first > VIEW_MONTH_SHEET_NIGHT_MIN) view_month_put_side(builder, read->first - 1, "before");
    if (read->month->begun && !read->month->open && after <= VIEW_MONTH_SHEET_NIGHT_MAX) view_month_put_side(builder, after, "after");
}

static uint32_t view_month_kept(const costs_month *month, uint32_t chosen[VIEW_MONTH_NEWEST], uint32_t *total) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < view_month_nights(month); index++) {
        uint32_t place = held < VIEW_MONTH_NEWEST ? held : VIEW_MONTH_NEWEST;
        if (month->night[index].left_known) continue;
        (*total)++;
        while (place > 0 && month->night[chosen[place - 1u]].day < month->night[index].day) {
            if (place < VIEW_MONTH_NEWEST) chosen[place] = chosen[place - 1u];
            place--;
        }
        if (place < VIEW_MONTH_NEWEST) chosen[place] = index;
        if (held < VIEW_MONTH_NEWEST) held++;
    }
    return held;
}

static const char *view_month_unfinished_why(const costs_month_night *night) {
    if (night->missing > 0) return "costs";
    if ((night->reasons & COSTS_NIGHT_LEFT_NO_SALES) != 0) return "income";
    return (night->reasons & COSTS_NIGHT_LEFT_NO_VAT) != 0 ? "vat" : "limit";
}

void view_month_fill_unfinished(rows *builder, const costs_month *month) {
    uint32_t chosen[VIEW_MONTH_NEWEST] = {0};
    uint32_t total = 0;
    if (!month->has_lines) return;
    uint32_t held = view_month_kept(month, chosen, &total);
    if (total < month->n_incomplete) total = month->n_incomplete;
    rows_unsigned(builder, VIEW_MONTH_KEY_FURTHER, total > held ? total - held : 0u);
    while (held > 0) {
        held--;
        const costs_month_night *night = &month->night[chosen[held]];
        rows_begin(builder, VIEW_MONTH_SHAPE_UNFINISHED);
        rows_signed(builder, VIEW_MONTH_KEY_NIGHT_DAY, night->day);
        view_month_put_words(builder, VIEW_MONTH_KEY_WHY, view_month_unfinished_why(night));
        rows_unsigned(builder, VIEW_MONTH_KEY_MISSING, night->missing);
    }
}
