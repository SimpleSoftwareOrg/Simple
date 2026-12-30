#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

typedef struct recipes_ask_unsold {
    const recipes_ask_run *run;
    const recipes_ask_nights *nights;
} recipes_ask_unsold;

static const char every_text[] = "Every product sold has a recipe.\n";
static const char every_own_text[] = "Every product sold has a recipe or a supplier article of its own.\n";
static const char own_text[] = "Left out: products a supplier article restocks by the piece; one sold is one drained, see get_stock_drain.\n";

static void fill_product(rows *builder, const recipes_book *book, const trade_drain_missing *missing) {
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    rows_literal(builder, "- ");
    recipes_ask_item_head(builder, book, missing->product);
    rows_literal(builder, ": ");
    recipes_ask_amount(builder, missing->quantity_milli);
    rows_literal(builder, " sold\n");
}

static void fill_missing(rows *builder, const void *subject) {
    const recipes_ask_unsold *unsold = subject;
    const trade_drain_output *total = &unsold->run->scratch->total;
    uint32_t count = total->unrecipied_count < TRADE_DRAIN_MISSING_MAX ? total->unrecipied_count : TRADE_DRAIN_MISSING_MAX;
    recipes_ask_nights_head(builder, unsold->nights, "Sold without a recipe");
    if (unsold->nights->found == 0u) return;
    recipes_ask_nights_full(builder, unsold->nights);
    for (uint32_t index = 0; index < count; index++) {
        if (rows_shown(builder) > RECIPES_ASK_PAGE_BYTES) {
            recipes_ask_line(builder, "More products not shown: ");
            rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, count - index);
            rows_literal(builder, "; ask for fewer nights.\n");
            return;
        }
        fill_product(builder, unsold->run->book, &total->unrecipied[index]);
    }
    if (count == 0u) recipes_ask_line(builder, unsold->nights->own ? every_own_text : every_text);
    if (unsold->nights->own) recipes_ask_line(builder, own_text);
}

void recipes_ask_missing(const recipes_ask_run *run) {
    recipes_ask_nights nights;
    recipes_ask_unsold unsold = {.run = run, .nights = &nights};
    if (!recipes_ask_read_nights(run, &nights)) {
        recipes_ask_say_failure(run);
        return;
    }
    if (!recipes_ask_drained(run, &nights)) return;
    recipes_ask_reply(run, fill_missing, &unsold, 0);
}
