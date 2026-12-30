#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_costs/src/view_costs_part.h"

static void put_income(rows *builder, const costs_night_income *income) {
    if (income->state == COSTS_NIGHT_SALES_ABSENT) {
        rows_text(builder, VIEW_COSTS_KEY_INCOME, core_str_from_cstr("none"));
        return;
    }
    rows_text(builder, VIEW_COSTS_KEY_INCOME, core_str_from_cstr(income->state == COSTS_NIGHT_SALES_KNOWN ? "known" : "no_vat"));
    rows_cents(builder, VIEW_COSTS_KEY_GROSS, income->gross_cents);
    if (income->state == COSTS_NIGHT_SALES_KNOWN) rows_cents(builder, VIEW_COSTS_KEY_NET, income->net_cents);
    rows_unsigned(builder, VIEW_COSTS_KEY_BAR_VAT, income->till[COSTS_NIGHT_BAR].net_known);
    rows_unsigned(builder, VIEW_COSTS_KEY_DOOR_VAT, income->till[COSTS_NIGHT_DOOR].net_known);
    rows_unsigned(builder, VIEW_COSTS_KEY_OTHER_VAT, income->till[COSTS_NIGHT_OTHER].net_known);
}

static void fill_night(rows *builder, const void *subject) {
    const view_costs_sheet_read *read = subject;
    const costs_night *night = &read->scratch->reckoned;
    char date[WORDS_DATE_BYTES];
    rows_begin(builder, VIEW_COSTS_ROW_NIGHT);
    rows_text(builder, VIEW_COSTS_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_signed(builder, VIEW_COSTS_KEY_DAY, read->night);
    rows_unsigned(builder, VIEW_COSTS_KEY_FINAL, money_sales_shared_night_final(read->sales, read->night));
    put_income(builder, &night->income);
    rows_unsigned(builder, VIEW_COSTS_KEY_BEYOND, (night->reasons & (COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_OVERFLOW)) != 0);
    rows_unsigned(builder, VIEW_COSTS_KEY_KNOWN, night->left_known);
    rows_unsigned(builder, VIEW_COSTS_KEY_UNKNOWN, night->n_unknown);
    rows_unsigned(builder, VIEW_COSTS_KEY_GUESSED, night->n_estimated);
    if (night->cost_known) rows_cents(builder, VIEW_COSTS_KEY_COSTS, night->cost_cents);
    view_costs_put_lines(builder, read);
    view_costs_put_loose(builder, read);
}

static bool sheet_reckoned(const view_costs_sheet_read *read) {
    if (read == NULL || read->book == NULL || read->venue == NULL || read->sales == NULL || read->scratch == NULL ||
        read->night < VIEW_COSTS_SHEET_NIGHT_MIN || read->night > VIEW_COSTS_SHEET_NIGHT_MAX) return false;
    costs_night_input input = {.book = read->book, .venue = read->venue, .sales = read->sales,
                               .picked = &read->scratch->picked, .day = read->night};
    costs_night_pick(read->book, read->night, &read->scratch->picked);
    costs_night_reckon(&input, &read->scratch->gathered, &read->scratch->reckoned);
    view_costs_choose(&read->scratch->reckoned, &read->scratch->choice);
    return true;
}

static bool said_for_the_night(const costs_night_row *row) {
    return row->from == COSTS_FROM_BILL || row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_SHIFTS || row->from == COSTS_NIGHT_FROM_SEVERAL;
}

bool view_costs_sheet_known(const view_costs_sheet_read *read) {
    if (!sheet_reckoned(read)) return false;
    const costs_night *night = &read->scratch->reckoned;
    if (night->n_rows == 0) return false;
    if (night->n_loose > 0) return true;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        if (said_for_the_night(&night->row[index])) return true;
    }
    return false;
}

bool view_costs_sheet_night_collect(const view_costs_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_night, .subject = read};
    if (bytes != NULL) *bytes = 0;
    return sheet_reckoned(read) && rows_collect(&reply, place, capacity, bytes);
}
