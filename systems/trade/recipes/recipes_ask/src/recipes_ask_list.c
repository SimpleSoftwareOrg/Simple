#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static const char *const recipes_ask_list_keys[] = {"category", "missing_only", "offset"};

static const args_field missing_field = {.name = "missing_only", .wrong = "missing_only must be true or false"};
static const args_field offset_field = {.name = "offset", .wrong = "offset must be a whole number from 0",
                                        .bad = "offset must be a whole number from 0", .low = 0, .high = UINT32_MAX};

static bool in_group(const recipes_item *item, uint32_t group) {
    uint32_t count = item->group_count < RECIPES_KEEP_GROUPS ? item->group_count : RECIPES_KEEP_GROUPS;
    for (uint32_t index = 0; index < count; index++) {
        if (item->groups[index] == group) return true;
    }
    return false;
}

bool recipes_ask_listed(const recipes_ask_listing *listing, const recipes_item *item) {
    if (item->status != POS_STATUS_NORMAL) return false;
    if (listing->group != 0u && !in_group(item, listing->group)) return false;
    if (!listing->missing_only) return true;
    return !recipes_book_is_stock(listing->book, item) && recipes_book_recipe(listing->book, item->pos_id) == NULL;
}

static void fill_item(rows *builder, const recipes_book *book, const recipes_item *item) {
    const trade_drain_recipe *recipe = recipes_book_recipe(book, item->pos_id);
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    recipes_ask_item_head(builder, book, item->pos_id);
    rows_literal(builder, " | ");
    if (recipes_book_is_stock(book, item)) {
        rows_literal(builder, "stock item, ");
        recipes_ask_size_text(builder, recipes_book_size(book, item->pos_id));
    } else if (recipe != NULL) {
        recipes_ask_parts(builder, book, recipe);
    } else {
        rows_literal(builder, "no recipe");
    }
    rows_literal(builder, "\n");
}

static void fill_more(rows *builder, uint32_t next) {
    recipes_ask_line(builder, "More: offset ");
    rows_unsigned(builder, RECIPES_ASK_KEY_NUMBER, next);
    rows_literal(builder, "\n");
}

static void fill_list(rows *builder, const void *subject) {
    const recipes_ask_listing *listing = subject;
    uint32_t count = listing->book->item_count < RECIPES_KEEP_ITEMS ? listing->book->item_count : RECIPES_KEEP_ITEMS;
    uint32_t seen = 0;
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        const recipes_item *item = &listing->book->items[index];
        if (!recipes_ask_listed(listing, item)) continue;
        seen++;
        if (seen <= listing->offset) continue;
        if (rows_shown(builder) > RECIPES_ASK_PAGE_BYTES) {
            fill_more(builder, seen - 1u);
            return;
        }
        fill_item(builder, listing->book, item);
        shown++;
    }
    if (shown == 0u) recipes_ask_line(builder, "No products match.\n");
}

static uint32_t group_named(const recipes_book *book, core_str_t name) {
    uint32_t count = book->category_count < RECIPES_KEEP_CATEGORIES ? book->category_count : RECIPES_KEEP_CATEGORIES;
    for (uint32_t index = 0; index < count; index++) {
        const recipes_category *category = &book->categories[index];
        if (core_str_eq(name, (core_str_t){category->name, recipes_ask_name_bytes(category->name)})) return category->group;
    }
    return 0;
}

static uint32_t group_numbered(const recipes_book *book, const json_value_t *member) {
    uint64_t number = 0;
    uint32_t group = 0;
    if (!json_get_u64(member, &number) || !core_narrow_u32(number, &group)) return 0;
    return recipes_book_category(book, group) != NULL ? group : 0u;
}

static uint32_t read_group(const recipes_ask_run *run) {
    const json_value_t *member = args_value(run->reader, "category");
    core_str_t name = {NULL, 0};
    uint32_t group = 0;
    if (member == NULL || args_failing(run->reader)) return 0;
    if (json_get_str(member, &name)) {
        group = group_named(run->book, name);
    } else if (json_type(member) == JSON_NUMBER) {
        group = group_numbered(run->book, member);
    } else {
        args_fail(run->reader, "category must be a category name or number");
        return 0;
    }
    if (group == 0u) args_fail(run->reader, "category: there is no such category");
    return group;
}

void recipes_ask_list(const recipes_ask_run *run) {
    recipes_ask_listing listing = {.book = run->book};
    uint64_t offset;
    recipes_ask_known(run, recipes_ask_list_keys, sizeof recipes_ask_list_keys / sizeof recipes_ask_list_keys[0]);
    listing.group = read_group(run);
    listing.missing_only = args_bool_or(run->reader, &missing_field, listing.missing_only);
    offset = args_u64_or(run->reader, &offset_field, 0);
    if (!core_narrow_u32(offset, &listing.offset)) args_fail(run->reader, offset_field.wrong);
    if (recipes_ask_refused(run)) return;
    rows_reply reply = {.fill = fill_list, .subject = &listing, .fill_data = recipes_ask_fill_list_data,
                        .table = &recipes_ask_product_table};
    recipes_ask_answer(run, &reply);
}
