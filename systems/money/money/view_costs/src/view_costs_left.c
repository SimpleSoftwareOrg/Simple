#include <stdint.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

static bool estimated(const costs_night *night) {
    return night->n_estimated > 0;
}

static bool all_costs(const costs_night *night) {
    return night->cost_known && night->n_unknown == 0 && night->n_loose == 0;
}

typedef struct lead_figure {
    const char *before;
    const char *words;
    int64_t cents;
    uint8_t shape;
    uint8_t reserved[7];
} lead_figure;

static void put_lead(rows *builder, const lead_figure *lead) {
    rows_begin(builder, lead->shape);
    view_costs_put_money(builder, VIEW_COSTS_KEY_AMOUNT, lead->before, lead->cents);
    view_costs_put_words(builder, VIEW_COSTS_KEY_TEXT, lead->words);
}

static const char *left_words(bool loss, bool open) {
    if (loss) return open ? "is the loss of this night so far." : "is the loss of this night.";
    return open ? "is left of this night so far." : "is left of this night.";
}

static void put_leading(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    bool open = !money_sales_shared_night_final(read->sales, read->night);
    if (night->left_known) {
        lead_figure left = {.shape = night->left_cents > 0 ? VIEW_COSTS_ROW_GOOD : VIEW_COSTS_ROW_LEAD, .before = estimated(night) ? "about " : "",
                            .cents = night->left_cents, .words = left_words(night->left_cents < 0, open)};
        put_lead(builder, &left);
        return;
    }
    lead_figure came = {.shape = VIEW_COSTS_ROW_LEAD, .before = "", .cents = night->income.net_cents,
                        .words = open ? "came in so far, without VAT." : "came in, without VAT."};
    if (night->income.state == COSTS_NIGHT_SALES_NO_VAT) {
        came.cents = night->income.gross_cents;
        came.words = open ? "came in so far, with VAT." : "came in, with VAT.";
    }
    if (night->income.state != COSTS_NIGHT_SALES_ABSENT) put_lead(builder, &came);
    rows_begin(builder, VIEW_COSTS_ROW_WAIT);
    view_costs_put_words(builder, VIEW_COSTS_KEY_TEXT, "What is left is not known yet.");
}

static void put_sum(rows *builder, const char *name, const view_costs_line *about, int64_t cents) {
    rows_begin(builder, VIEW_COSTS_ROW_SUM);
    view_costs_put_words(builder, VIEW_COSTS_KEY_NAME, name);
    view_costs_put(builder, VIEW_COSTS_KEY_ABOUT, about);
    view_costs_put_money(builder, VIEW_COSTS_KEY_AMOUNT, "", cents);
}

static void put_came_in(rows *builder, const costs_night_income *income) {
    view_costs_line about;
    view_costs_open(&about);
    if (income->state == COSTS_NIGHT_SALES_ABSENT) return;
    if (income->state == COSTS_NIGHT_SALES_NO_VAT) {
        view_costs_say(&about, "the VAT is not entered");
        put_sum(builder, "Came in, with VAT", &about, income->gross_cents);
        return;
    }
    view_costs_money(&about, income->gross_cents);
    view_costs_say(&about, " with VAT");
    put_sum(builder, "Came in, without VAT", &about, income->net_cents);
}

static void put_costs(rows *builder, const costs_night *night) {
    view_costs_line about;
    view_costs_open(&about);
    if (all_costs(night)) {
        view_costs_say(&about, "without VAT");
        put_sum(builder, estimated(night) ? "Costs, about" : "Costs", &about, -night->cost_cents);
        return;
    }
    if (night->n_unknown > 0) view_costs_count(&about, night->n_unknown, "is missing", "are missing");
    else view_costs_say(&about, "not all are known");
    put_sum(builder, "Costs known so far", &about, -night->cost_cents);
}

void view_costs_fill_left(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    put_leading(builder, read);
    put_came_in(builder, &night->income);
    put_costs(builder, night);
    if (!night->left_known) return;
    rows_begin(builder, VIEW_COSTS_ROW_LAST);
    view_costs_put_words(builder, VIEW_COSTS_KEY_NAME, estimated(night) ? "Left, about" : "Left");
    view_costs_put_money(builder, VIEW_COSTS_KEY_AMOUNT, "", night->left_cents);
    rows_begin(builder, VIEW_COSTS_ROW_NOTE);
    view_costs_put_words(builder, VIEW_COSTS_KEY_TEXT, "Rent, goods and the other costs of the month are not taken off here.");
}
