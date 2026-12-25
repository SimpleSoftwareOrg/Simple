#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum {
    RECIPES_ASK_ID_BYTES = 16,
    RECIPES_ASK_OPEN_BYTES = 24,
    RECIPES_ASK_AMOUNT_TEXT_BYTES = 32,
    RECIPES_ASK_PART_AMOUNT_BYTES = 40,
    RECIPES_ASK_SIZE_TEXT_BYTES = 48,
    RECIPES_ASK_PART_NAME_BYTES = 80,
    RECIPES_ASK_SUMMARY_BYTES = RECIPES_ASK_SUMMARY_MAX + 1
};

enum {
    RECIPES_ASK_STATE_STOCK_ITEM = 0,
    RECIPES_ASK_STATE_NO_RECIPE_YET = 1,
    RECIPES_ASK_STATE_USES_NO_STOCK = 2,
    RECIPES_ASK_STATE_RECIPE = 3
};

typedef struct recipes_ask_state_pair {
    const char *key;
    const char *words;
} recipes_ask_state_pair;

static const recipes_ask_state_pair recipes_ask_state_pairs[] = {
    [RECIPES_ASK_STATE_STOCK_ITEM] = {"stock_item", "Stock item"},
    [RECIPES_ASK_STATE_NO_RECIPE_YET] = {"no_recipe_yet", "No recipe yet"},
    [RECIPES_ASK_STATE_USES_NO_STOCK] = {"uses_no_stock", "Uses no stock"},
    [RECIPES_ASK_STATE_RECIPE] = {"recipe", "Recipe"},
};

static uint8_t recipes_ask_data_state_code(const recipes_book *book, const recipes_item *item,
                                           const trade_drain_recipe *recipe) {
    if (item != NULL && recipes_book_is_stock(book, item)) return RECIPES_ASK_STATE_STOCK_ITEM;
    if (recipe == NULL) return RECIPES_ASK_STATE_NO_RECIPE_YET;
    if (recipe->count == 0u) return RECIPES_ASK_STATE_USES_NO_STOCK;
    return RECIPES_ASK_STATE_RECIPE;
}

static const recipes_ask_state_pair *recipes_ask_data_state_pair(uint8_t state) {
    size_t count = sizeof recipes_ask_state_pairs / sizeof recipes_ask_state_pairs[0];
    if (state >= count) return &recipes_ask_state_pairs[RECIPES_ASK_STATE_RECIPE];
    return &recipes_ask_state_pairs[state];
}

static void recipes_ask_data_put_state(rows *builder, const recipes_book *book, const recipes_item *item,
                                       const trade_drain_recipe *recipe) {
    const recipes_ask_state_pair *pair = recipes_ask_data_state_pair(recipes_ask_data_state_code(book, item, recipe));
    rows_text(builder, RECIPES_ASK_PRODUCT_KEY_STATE, core_str_from_cstr(pair->key));
    rows_text(builder, RECIPES_ASK_PRODUCT_KEY_STATE_WORDS, core_str_from_cstr(pair->words));
}

static void recipes_ask_data_id(rows *builder, uint8_t key, uint32_t number) {
    char digits[RECIPES_ASK_ID_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return;
    core_buf_put_u64(&buffer, number);
    rows_text(builder, key, core_buf_str(&buffer));
}

static void recipes_ask_data_item_name(rows *builder, const recipes_item *item) {
    size_t bytes = 0;
    if (item == NULL) {
        rows_text(builder, RECIPES_ASK_PRODUCT_KEY_NAME, core_str_from_cstr("not on the menu"));
        return;
    }
    bytes = recipes_ask_name_bytes(item->name);
    if (bytes == 0u) {
        rows_text(builder, RECIPES_ASK_PRODUCT_KEY_NAME, core_str_from_cstr("(no name)"));
        return;
    }
    rows_text_masked(builder, RECIPES_ASK_PRODUCT_KEY_NAME, (core_str_t){item->name, bytes}, ROWS_MASK_SPACE);
}

static void recipes_ask_data_group(rows *builder, const recipes_book *book, const recipes_item *item) {
    const recipes_category *category = NULL;
    size_t bytes = 0;
    if (item == NULL) return;
    category = item->group_count > 0u ? recipes_book_category(book, item->groups[0]) : NULL;
    if (category == NULL) {
        rows_text(builder, RECIPES_ASK_PRODUCT_KEY_GROUP, core_str_from_cstr("no category"));
        return;
    }
    bytes = recipes_ask_name_bytes(category->name);
    if (bytes == 0u) {
        rows_text(builder, RECIPES_ASK_PRODUCT_KEY_GROUP, core_str_from_cstr("(no name)"));
        return;
    }
    rows_text_masked(builder, RECIPES_ASK_PRODUCT_KEY_GROUP, (core_str_t){category->name, bytes}, ROWS_MASK_SPACE);
}

static void recipes_ask_data_stock(rows *builder, const recipes_book *book, uint32_t product) {
    char size_text[RECIPES_ASK_SIZE_TEXT_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, size_text, sizeof size_text)) return;
    recipes_ask_data_put_size(&buffer, recipes_book_size(book, product));
    rows_text(builder, RECIPES_ASK_PRODUCT_KEY_SIZE, core_buf_str(&buffer));
    rows_unsigned(builder, RECIPES_ASK_PRODUCT_KEY_USED_BY, recipes_book_users(book, product));
}

static void recipes_ask_data_summary_cell(rows *builder, const recipes_book *book, const trade_drain_recipe *recipe) {
    char text[RECIPES_ASK_SUMMARY_BYTES];
    core_str_t built;
    if (recipe == NULL || recipe->count == 0u) return;
    built = recipes_ask_data_summary(book, recipe, text, sizeof text);
    rows_text_masked(builder, RECIPES_ASK_PRODUCT_KEY_SUMMARY, built, ROWS_MASK_SPACE);
}

static void recipes_ask_data_product(rows *builder, const recipes_book *book, uint32_t product, bool with_summary) {
    const recipes_item *item = recipes_book_item(book, product);
    const trade_drain_recipe *recipe = recipes_book_recipe(book, product);
    if (item == NULL && recipe == NULL) return;
    rows_begin(builder, RECIPES_ASK_SHAPE_PRODUCT);
    recipes_ask_data_id(builder, RECIPES_ASK_PRODUCT_KEY_ID, product);
    recipes_ask_data_item_name(builder, item);
    recipes_ask_data_group(builder, book, item);
    recipes_ask_data_put_state(builder, book, item, recipe);
    if (item != NULL && recipes_book_is_stock(book, item)) recipes_ask_data_stock(builder, book, product);
    if (with_summary) recipes_ask_data_summary_cell(builder, book, recipe);
}

static void recipes_ask_data_open(rows *builder, const recipes_book *book, uint32_t stock) {
    char link[RECIPES_ASK_OPEN_BYTES];
    core_buf_t buffer;
    if (recipes_book_item(book, stock) == NULL || !core_buf_init(&buffer, link, sizeof link)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("product:"));
    core_buf_put_u64(&buffer, stock);
    rows_text(builder, RECIPES_ASK_PART_KEY_OPEN, core_buf_str(&buffer));
}

static void recipes_ask_data_unit(rows *builder, uint8_t unit) {
    if (unit == RECIPES_UNIT_ML) {
        rows_text(builder, RECIPES_ASK_PART_KEY_UNIT, core_str_from_cstr("ml"));
    } else if (unit == RECIPES_UNIT_PIECE) {
        rows_text(builder, RECIPES_ASK_PART_KEY_UNIT, core_str_from_cstr("piece"));
    }
}

static void recipes_ask_data_part_amounts(rows *builder, const trade_drain_part *part, uint8_t unit) {
    char text[RECIPES_ASK_PART_AMOUNT_BYTES];
    char digits[RECIPES_ASK_AMOUNT_TEXT_BYTES];
    core_buf_t buffer;
    if (core_buf_init(&buffer, text, sizeof text)) {
        recipes_ask_data_put_amount(&buffer, part->amount_milli);
        recipes_ask_data_put_unit(&buffer, unit, part->amount_milli);
        rows_text(builder, RECIPES_ASK_PART_KEY_AMOUNT, core_buf_str(&buffer));
    }
    if (core_buf_init(&buffer, digits, sizeof digits)) {
        recipes_ask_data_put_amount(&buffer, part->amount_milli);
        rows_text(builder, RECIPES_ASK_PART_KEY_AMOUNT_NUMBER, core_buf_str(&buffer));
    }
}

static void recipes_ask_data_part_row(rows *builder, const recipes_book *book, const trade_drain_part *part) {
    trade_drain_size pack = recipes_book_pack(book, part->stock);
    char text[RECIPES_ASK_PART_NAME_BYTES];
    core_buf_t buffer;
    rows_begin(builder, RECIPES_ASK_SHAPE_PART);
    recipes_ask_data_id(builder, RECIPES_ASK_PART_KEY_ID, part->stock);
    recipes_ask_data_open(builder, book, part->stock);
    recipes_ask_data_part_amounts(builder, part, pack.unit);
    if (core_buf_init(&buffer, text, sizeof text)) {
        recipes_ask_data_put_part_name(&buffer, book, part->stock);
        rows_text_masked(builder, RECIPES_ASK_PART_KEY_NAME, core_buf_str(&buffer), ROWS_MASK_SPACE);
    }
    if (core_buf_init(&buffer, text, sizeof text)) {
        recipes_ask_data_put_size(&buffer, pack.size_milli > 0 ? &pack : NULL);
        rows_text(builder, RECIPES_ASK_PART_KEY_PACK, core_buf_str(&buffer));
    }
    recipes_ask_data_unit(builder, pack.unit);
}

void recipes_ask_fill_get_data(rows *builder, const void *subject) {
    const recipes_ask_shown *shown = subject;
    const trade_drain_recipe *recipe = shown->recipe;
    const recipes_item *item = recipes_book_item(shown->book, shown->product);
    uint32_t count = 0;
    if (item == NULL && recipe == NULL) return;
    recipes_ask_data_product(builder, shown->book, shown->product, false);
    if (recipe == NULL) return;
    count = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        recipes_ask_data_part_row(builder, shown->book, &recipe->parts[index]);
    }
}

void recipes_ask_fill_list_data(rows *builder, const void *subject) {
    const recipes_ask_listing *listing = subject;
    uint32_t count = listing->book->item_count < RECIPES_KEEP_ITEMS ? listing->book->item_count : RECIPES_KEEP_ITEMS;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const recipes_item *item = &listing->book->items[index];
        if (!recipes_ask_listed(listing, item)) continue;
        seen++;
        if (seen <= listing->offset) continue;
        recipes_ask_data_product(builder, listing->book, item->pos_id, true);
    }
}
