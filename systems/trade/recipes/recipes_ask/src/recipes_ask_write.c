#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static const char *const recipes_ask_remove_keys[] = {"product"};
static const char *const recipes_ask_size_keys[] = {"stock", "size", "unit"};

static const args_field product_field = {.name = "product", .missing = "product is required",
                                         .wrong = "product must be a POS product id such as 101",
                                         .bad = "product must be a POS product id such as 101"};
static const args_field stock_field = {.name = "stock", .missing = "stock is required",
                                       .wrong = "stock must be a POS product id such as 201",
                                       .bad = "stock must be a POS product id such as 201"};
static const args_field size_field = {
    .name = "size", .missing = "size is required",
    .wrong = "size must be a number above 0, at most 100000, with at most three decimals",
    .bad = "size must be a number above 0, at most 100000, with at most three decimals", .low = 1, .high = RECIPES_SIZE_MILLI_MAX};
static const args_field unit_field = {.name = "unit", .missing = "unit is required", .wrong = "unit must be ml or piece",
                                      .bad = "unit must be ml or piece"};

typedef struct recipes_ask_done {
    const recipes_book *book;
    const char *head;
    uint32_t product;
    uint32_t reserved;
    const trade_drain_size *size;
} recipes_ask_done;

static void fill_done(rows *builder, const void *subject) {
    const recipes_ask_done *done = subject;
    recipes_ask_line(builder, done->head);
    recipes_ask_item_head(builder, done->book, done->product);
    if (done->size != NULL) {
        rows_literal(builder, ": ");
        recipes_ask_size_text(builder, done->size);
    }
    rows_literal(builder, "\n");
}

void recipes_ask_remove(const recipes_ask_run *run) {
    recipes_recipe_dropped event;
    recipes_ask_done done = {.book = run->book, .head = "Recipe removed: "};
    memset(&event, 0, sizeof event);
    recipes_ask_known(run, recipes_ask_remove_keys, 1);
    (void)recipes_ask_product(run->reader, &product_field, &event.product);
    if (!args_failing(run->reader) && recipes_book_recipe(run->book, event.product) == NULL) {
        recipes_ask_fail_id(run->reader, "product: product ", event.product, " has no recipe");
    }
    if (recipes_ask_refused(run) || recipes_ask_nobody(run)) return;
    recipes_ask_emit_recipe_dropped(run->out, &event);
    done.product = event.product;
    recipes_ask_reply(run, fill_done, &done, 0);
}

static void size_holds(const recipes_ask_run *run, const recipes_size_set *event) {
    const trade_drain_size *size = recipes_book_size(run->book, event->stock);
    uint32_t users = 0;
    if (args_failing(run->reader) || recipes_ask_stock(run->reader, run->book, event->stock, "stock: product ") == NULL) return;
    if (size == NULL && run->book->size_count >= RECIPES_KEEP_SIZES) {
        args_fail(run->reader, "the size table is full: 256 sizes");
        return;
    }
    users = recipes_book_users(run->book, event->stock);
    if (size != NULL && size->unit != event->unit && users > 0u) {
        recipes_ask_fail_id(run->reader, "unit: ", users, " recipes use this stock item in its old unit; change them first");
    }
}

void recipes_ask_set_size(const recipes_ask_run *run) {
    recipes_size_set event;
    trade_drain_size size;
    recipes_ask_done done = {.book = run->book, .head = "Size set: ", .size = &size};
    memset(&event, 0, sizeof event);
    memset(&size, 0, sizeof size);
    recipes_ask_known(run, recipes_ask_size_keys, sizeof recipes_ask_size_keys / sizeof recipes_ask_size_keys[0]);
    (void)recipes_ask_product(run->reader, &stock_field, &event.stock);
    (void)recipes_ask_milli(run->reader, &size_field, &event.size_milli);
    (void)recipes_ask_unit(run->reader, &unit_field, &event.unit);
    size_holds(run, &event);
    if (recipes_ask_refused(run) || recipes_ask_nobody(run)) return;
    recipes_ask_emit_size_set(run->out, &event);
    size = (trade_drain_size){.stock = event.stock, .unit = event.unit, .size_milli = event.size_milli};
    done.product = event.stock;
    recipes_ask_reply(run, fill_done, &done, 0);
}
