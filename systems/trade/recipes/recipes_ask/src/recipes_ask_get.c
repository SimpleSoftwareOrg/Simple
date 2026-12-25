#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static const char *const recipes_ask_get_keys[] = {"product"};

static const args_field recipes_ask_product_field = {.name = "product", .missing = "product is required",
                                                     .wrong = "product must be a POS product id such as 101",
                                                     .bad = "product must be a POS product id such as 101"};

static void fill_stock(rows *builder, const recipes_ask_shown *shown) {
    const recipes_item *item = recipes_book_item(shown->book, shown->product);
    if (item == NULL || !recipes_book_is_stock(shown->book, item)) return;
    recipes_ask_line(builder, "Stock item, ");
    recipes_ask_size_text(builder, recipes_book_size(shown->book, shown->product));
    rows_literal(builder, "; used by ");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, recipes_book_users(shown->book, shown->product));
    rows_literal(builder, " recipes.\n");
}

static void fill_parts(rows *builder, const recipes_ask_shown *shown) {
    const trade_drain_recipe *recipe = shown->recipe;
    uint32_t count = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
    if (count == 0u) recipes_ask_line(builder, "Uses no stock.\n");
    for (uint32_t index = 0; index < count; index++) {
        trade_drain_size pack = recipes_book_pack(shown->book, recipe->parts[index].stock);
        recipes_ask_line(builder, "- ");
        recipes_ask_part(builder, shown->book, &recipe->parts[index]);
        rows_literal(builder, ", ");
        recipes_ask_size_text(builder, pack.size_milli > 0 ? &pack : NULL);
        rows_literal(builder, "\n");
    }
}

void recipes_ask_fill_shown(rows *builder, const void *subject) {
    const recipes_ask_shown *shown = subject;
    recipes_ask_line(builder, shown->head);
    recipes_ask_item_head(builder, shown->book, shown->product);
    rows_literal(builder, "\n");
    fill_stock(builder, shown);
    if (shown->recipe != NULL) {
        fill_parts(builder, shown);
    } else if (!shown->stock_item) {
        recipes_ask_line(builder, "No recipe yet.\n");
    }
}

void recipes_ask_get(const recipes_ask_run *run) {
    recipes_ask_shown shown = {.book = run->book, .head = ""};
    const recipes_item *item = NULL;
    recipes_ask_known(run, recipes_ask_get_keys, 1);
    (void)recipes_ask_product(run->reader, &recipes_ask_product_field, &shown.product);
    if (recipes_ask_refused(run)) return;
    item = recipes_book_item(run->book, shown.product);
    shown.recipe = recipes_book_recipe(run->book, shown.product);
    if (item == NULL && shown.recipe == NULL) recipes_ask_fail_id(run->reader, "product: there is no product ", shown.product, "");
    if (recipes_ask_refused(run)) return;
    shown.stock_item = item != NULL && recipes_book_is_stock(run->book, item);
    rows_reply reply = {.fill = recipes_ask_fill_shown, .subject = &shown, .fill_data = recipes_ask_fill_get_data,
                        .table = &recipes_ask_product_table};
    recipes_ask_answer(run, &reply);
}
