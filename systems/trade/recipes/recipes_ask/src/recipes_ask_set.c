#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { PREFIX_DIGIT = sizeof "components[" - 1, PREFIX_ITEM_END = sizeof "components[0]" - 1 };

static const char *const recipes_ask_set_keys[] = {"product", "components"};
static const char *const recipes_ask_part_keys[] = {"stock", "amount", "unit"};
static const char recipes_ask_index_digits[] = "01234567";

static const args_field product_field = {.name = "product", .missing = "product is required",
                                         .wrong = "product must be a POS product id such as 101",
                                         .bad = "product must be a POS product id such as 101"};
static const args_field stock_field = {.name = "stock", .missing = ".stock is required",
                                       .wrong = ".stock must be a POS product id such as 201",
                                       .bad = ".stock must be a POS product id such as 201"};
static const args_field amount_field = {
    .name = "amount", .missing = ".amount is required",
    .wrong = ".amount must be a number of ml or pieces above 0, at most 10000, with at most three decimals",
    .bad = ".amount must be a number of ml or pieces above 0, at most 10000, with at most three decimals",
    .low = 1, .high = RECIPES_AMOUNT_MILLI_MAX};
static const args_field unit_field = {.name = "unit", .wrong = ".unit must be ml or piece", .bad = ".unit must be ml or piece"};

typedef struct part_read {
    const recipes_ask_run *run;
    const trade_drain_recipe *recipe;
    uint32_t index;
    uint8_t unit;
    uint8_t reserved[3];
} part_read;

static bool part_shape(const part_read *read, const json_value_t *item) {
    char prefix[] = "components[0].";
    args_keys keys = {.names = recipes_ask_part_keys, .count = sizeof recipes_ask_part_keys / sizeof recipes_ask_part_keys[0],
                      .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    prefix[PREFIX_DIGIT] = recipes_ask_index_digits[read->index];
    if (json_type(item) != JSON_OBJECT) {
        prefix[PREFIX_ITEM_END] = 0;
        args_fail(read->run->reader, prefix);
        core_buf_put_str(read->run->reader->text, core_str_from_cstr(" must be an object with stock, amount and unit"));
        return false;
    }
    return args_known_in(read->run->reader, item, &keys, core_str_from_cstr(prefix));
}

static bool part_on_pos(const part_read *read, uint32_t stock) {
    args_reader *reader = read->run->reader;
    if (stock < RECIPES_KEEP_OWN_STOCK_MIN) return recipes_ask_stock(reader, read->run->book, stock, ".stock: product ") != NULL;
    recipes_ask_fail_id(reader, ".stock: no supplier article restocks ", stock, "; add one with set_article first");
    return false;
}

static void part_stock(const part_read *read, const trade_drain_part *part) {
    args_reader *reader = read->run->reader;
    trade_drain_size pack = recipes_book_pack(read->run->book, part->stock);
    if (recipes_book_link(read->run->book, part->stock) == NULL && !part_on_pos(read, part->stock)) return;
    for (uint32_t earlier = 0; earlier < read->index; earlier++) {
        if (read->recipe->parts[earlier].stock == part->stock) recipes_ask_fail_id(reader, ".stock: product ", part->stock, " is listed twice");
    }
    if (pack.size_milli <= 0) {
        recipes_ask_fail_id(reader, ".stock: product ", part->stock, " has no size yet; set it with set_stock_size first");
    } else if (read->unit != 0u && read->unit != pack.unit) {
        recipes_ask_fail_id(reader, ".unit: product ", part->stock, pack.unit == RECIPES_UNIT_ML ? " is measured in ml" : " is counted in pieces");
    }
}

static void part_fields(part_read *read, const json_value_t *item, trade_drain_part *part) {
    args_reader *reader = read->run->reader;
    const json_value_t *root = reader->root;
    size_t mark = core_buf_str(reader->text).len;
    core_buf_put_str(reader->text, core_str_from_cstr("components["));
    core_buf_put_u64(reader->text, read->index);
    core_buf_put_char(reader->text, ']');
    reader->root = item;
    (void)recipes_ask_product(reader, &stock_field, &part->stock);
    (void)recipes_ask_milli(reader, &amount_field, &part->amount_milli);
    (void)recipes_ask_unit(reader, &unit_field, &read->unit);
    reader->root = root;
    if (!args_failing(reader)) part_stock(read, part);
    if (!args_failing(reader)) core_buf_truncate(reader->text, mark);
}

static void read_parts(const recipes_ask_run *run, trade_drain_recipe *recipe) {
    const json_value_t *list = args_value(run->reader, "components");
    part_read read = {.run = run, .recipe = recipe};
    if (args_failing(run->reader)) return;
    if (list == NULL) args_fail(run->reader, "components is required");
    if (list != NULL && (json_type(list) != JSON_ARRAY || json_len(list) > RECIPES_PARTS_MAX)) {
        args_fail(run->reader, "components must be a list of at most 8 stock items");
    }
    for (uint32_t index = 0; index < json_len(list) && index < RECIPES_PARTS_MAX && !args_failing(run->reader); index++) {
        read.index = index;
        read.unit = 0;
        if (part_shape(&read, json_at(list, index))) part_fields(&read, json_at(list, index), &recipe->parts[index]);
        recipe->count++;
    }
}

static void product_holds(const recipes_ask_run *run, uint32_t product) {
    const recipes_item *item = recipes_book_item(run->book, product);
    bool known = recipes_book_recipe(run->book, product) != NULL;
    if (args_failing(run->reader)) return;
    if (item == NULL || item->status != POS_STATUS_NORMAL) {
        recipes_ask_fail_id(run->reader, "product: there is no product ", product, " on the POS menu");
    } else if (!known && run->book->recipe_count >= RECIPES_KEEP_RECIPES) {
        args_fail(run->reader, "the recipe book is full: 512 recipes");
    }
}

static void emit_recipe(const recipes_ask_run *run, const trade_drain_recipe *recipe) {
    recipes_recipe_set event;
    recipes_part parts[RECIPES_PARTS_MAX];
    uint32_t tail_bytes = recipe->count;
    unsigned char *tail = NULL;
    tail_bytes *= RECIPES_ASK_PART_BYTES;
    memset(&event, 0, sizeof event);
    memset(parts, 0, sizeof parts);
    event.product = recipe->product;
    event.count = recipe->count;
    for (uint32_t index = 0; index < recipe->count; index++) {
        parts[index].stock = recipe->parts[index].stock;
        parts[index].amount_milli = recipe->parts[index].amount_milli;
    }
    tail = recipes_ask_emit_recipe_set(run->out, &event, tail_bytes);
    if (tail == NULL) return;
    if (tail_bytes > 0u) memcpy(tail, parts, tail_bytes);
    ev_commit(run->out);
}

void recipes_ask_set(const recipes_ask_run *run) {
    trade_drain_recipe recipe;
    recipes_ask_shown shown = {.book = run->book, .recipe = &recipe, .head = "Recipe set: "};
    memset(&recipe, 0, sizeof recipe);
    recipes_ask_known(run, recipes_ask_set_keys, sizeof recipes_ask_set_keys / sizeof recipes_ask_set_keys[0]);
    (void)recipes_ask_product(run->reader, &product_field, &recipe.product);
    read_parts(run, &recipe);
    product_holds(run, recipe.product);
    if (recipes_ask_refused(run) || recipes_ask_nobody(run)) return;
    emit_recipe(run, &recipe);
    shown.product = recipe.product;
    recipes_ask_reply(run, recipes_ask_fill_shown, &shown, 0);
}
