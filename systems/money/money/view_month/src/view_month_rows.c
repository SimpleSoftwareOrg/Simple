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

static void view_month_put_counted_warn(rows *builder, uint32_t count, const char *one, const char *many) {
    view_month_line line;
    if (count == 0) return;
    view_month_open(&line);
    view_month_count(&line, count, one, many);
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
    view_month_put_counted_warn(builder, month->n_incomplete, "night is not complete", "nights are not complete");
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

static void view_month_say_goods_sold(view_month_line *line, const costs_month_goods *goods) {
    if (goods->units_sold == 0) {
        if (costs_month_goods_whole(goods)) view_month_say(line, ", no products sold");
        return;
    }
    view_month_say(line, ", for ");
    if (costs_month_goods_whole(goods)) {
        view_month_say(line, "all ");
    } else if (goods->units_covered < goods->units_sold) {
        view_month_count(line, goods->units_covered, "of", "of");
        view_month_say(line, " ");
    }
    view_month_count(line, goods->units_sold, "product sold", "products sold");
}

static void view_month_put_goods_about(rows *builder, const costs_month_goods *goods) {
    view_month_line line;
    view_month_open(&line);
    view_month_say(&line, "by recipe");
    view_month_say_goods_sold(&line, goods);
    view_month_say_goods_items(&line, goods->items_without_price);
    view_month_say_goods_products(&line, goods->products_without_recipe);
    if (goods->known && !costs_month_goods_whole(goods)) view_month_say(&line, ", it can become more");
    view_month_put_about(builder, &line);
}

static void view_month_put_goods(rows *builder, const costs_month *month) {
    const costs_month_goods *goods = &month->goods;
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Goods used");
    if (goods->known) view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", view_month_negated(goods->net_cents));
    else view_month_put_words(builder, VIEW_MONTH_KEY_AMOUNT, "");
    view_month_put_goods_about(builder, goods);
    if (!goods->known) view_month_put_row_words(builder, VIEW_MONTH_SHAPE_GAP, "not known");
    view_month_put_counted_warn(builder, goods->nights_without, "night is not counted", "nights are not counted");
}

static void view_month_put_month_cost(rows *builder, const costs_month *month) {
    rows_begin(builder, VIEW_MONTH_SHAPE_ROW);
    view_month_put_words(builder, VIEW_MONTH_KEY_NAME, "Costs of the month");
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", view_month_negated(month->month_cents));
    view_month_put_row_words(builder, VIEW_MONTH_SHAPE_ABOUT, "the whole month");
    view_month_put_counted_warn(builder, view_month_unknown_month_rows(month), "cost is not known", "costs are not known");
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
