#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static void view_month_put_came_name(rows *builder, const costs_month *month) {
    view_month_line line;
    view_month_open(&line);
    view_month_say(&line, "Came in, ");
    view_month_count(&line, month->n_with_income, "night", "nights");
    view_month_say(&line, month->net_known ? ", without VAT" : ", with VAT");
    view_month_put(builder, VIEW_MONTH_KEY_NAME, &line);
}

static void view_month_put_about(rows *builder, view_month_line *line) {
    rows_begin(builder, VIEW_MONTH_SHAPE_ABOUT);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, line);
}

static void view_month_put_came_about(rows *builder, const costs_month *month) {
    view_month_line line;
    if (month->net_known && month->gross_cents == month->net_cents) return;
    view_month_open(&line);
    if (!month->net_known) {
        view_month_say(&line, "the VAT is not entered");
    } else {
        view_month_money(&line, month->gross_cents);
        view_month_say(&line, " with VAT");
    }
    view_month_put_about(builder, &line);
}

static void view_month_put_came_in(rows *builder, const costs_month *month) {
    int64_t cents = month->net_known ? month->net_cents : month->gross_cents;
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_came_name(builder, month);
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", cents);
    view_month_put_came_about(builder, month);
}

static void view_month_put_incomplete(rows *builder, uint32_t incomplete) {
    view_month_line line;
    if (incomplete == 0) return;
    view_month_open(&line);
    view_month_count(&line, incomplete, "night is not complete", "nights are not complete");
    rows_begin(builder, VIEW_MONTH_SHAPE_WARN);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_nights_cost(rows *builder, const costs_month *month) {
    view_month_line line;
    view_month_open(&line);
    view_month_count(&line, view_month_nights(month), "night", "nights");
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Costs of the nights");
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", view_month_negated(month->night_cents));
    view_month_put_about(builder, &line);
    view_month_put_incomplete(builder, month->n_incomplete);
}

static void view_month_say_goods_items(view_month_line *line, uint32_t count) {
    if (count == 0) return;
    view_month_say(line, ", ");
    view_month_count(line, count, "item has no price", "items have no price");
}

static void view_month_say_goods_products(view_month_line *line, uint32_t count) {
    if (count == 0) return;
    view_month_say(line, ", ");
    view_month_count(line, count, "product has no recipe", "products have no recipe");
}

static void view_month_say_goods_nights(view_month_line *line, uint32_t count) {
    if (count == 0) return;
    view_month_say(line, ", goods of ");
    view_month_count(line, count, "night are not known", "nights are not known");
}

static void view_month_put_goods_about(rows *builder, const costs_month_goods *goods) {
    view_month_line line;
    view_month_open(&line);
    view_month_say(&line, "by recipe");
    view_month_say_goods_items(&line, goods->items_without_price);
    view_month_say_goods_products(&line, goods->products_without_recipe);
    view_month_say_goods_nights(&line, goods->nights_without);
    view_month_put_about(builder, &line);
}

static void view_month_put_goods(rows *builder, const costs_month *month) {
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Goods used");
    if (month->goods.known) {
        view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", view_month_negated(month->goods.net_cents));
        view_month_put_goods_about(builder, &month->goods);
        return;
    }
    view_month_put_words(builder, VIEW_MONTH_KEY_AMOUNT, "");
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_ABOUT, "by recipe");
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_GAP, "not known");
}

static void view_month_put_month_unknown(rows *builder, uint32_t unknown) {
    view_month_line line;
    if (unknown == 0) return;
    view_month_open(&line);
    view_month_count(&line, unknown, "cost is not known", "costs are not known");
    rows_begin(builder, VIEW_MONTH_SHAPE_WARN);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_month_cost(rows *builder, const costs_month *month) {
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Costs of the month");
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", view_month_negated(month->month_cents));
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_ABOUT, "the whole month");
    view_month_put_month_unknown(builder, view_month_unknown_month_rows(month));
}

void view_month_fill_rows(rows *builder, const view_month_sheet_read *read) {
    const costs_month *month = read->month;
    if (!month->begun || view_month_empty(month)) return;
    view_month_put_came_in(builder, month);
    if (!month->has_lines) return;
    view_month_put_nights_cost(builder, month);
    view_month_put_goods(builder, month);
    view_month_put_month_cost(builder, month);
}
