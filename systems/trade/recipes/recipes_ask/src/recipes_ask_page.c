#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

static const rows_field recipes_ask_page_columns[] = {
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_PRODUCT_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING,
     .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "The number of the product"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_PRODUCT_KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Name", .fact = "Its name; not known when it has none or is not on the menu"},
    {.name = "on_menu", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_ON_MENU, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "On the menu", .fact = "Whether the menu of the till has it"},
    {.name = "stock", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_STOCK, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Stock item", .fact = "Whether it is a stock item, which recipes use"},
    {.name = "recipe", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_RECIPE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Recipe", .states = "none empty parts", .fact = "Whether a recipe is written, and whether it uses any stock"},
    {.name = "size_milli", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_SIZE, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Size",
     .fact = "What one bottle or pack of the stock item holds, in thousandths of the unit; not known when none is written"},
    {.name = "unit", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_UNIT, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Unit", .states = "ml piece", .fact = "The unit of the size; not known when none is written"},
    {.name = "used_by_count", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_USED_BY, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Used by", .fact = "How many recipes use the stock item; not known for a drink"},
    {.name = "more_users_count", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_FACT_MORE_USERS, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "More drinks", .fact = "How many more drinks use it than the two lists tell; not known when they tell its own recipe"},
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING,
     .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "The number of the product"},
    {.name = "to_product", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_OPEN, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product", .fact = "The page of the product"},
    {.name = "role", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_FACT_ROLE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Role", .states = "part user",
     .fact = "Whether it goes into this recipe, or is a drink that uses this stock item"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "What", .fact = "Its name, on the menu or at the supplier; not known when it has none"},
    {.name = "amount_milli", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_AMOUNT, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "How much", .fact = "The amount in one drink, in thousandths of the unit"},
    {.name = "unit", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_UNIT, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Unit", .states = "ml piece", .fact = "The unit of the amount; not known when the stock item has none"},
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING,
     .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "The number of the product"},
    {.name = "role", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_FACT_ROLE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Role", .states = "part user",
     .fact = "Whether it goes into this recipe, or is a drink that uses this stock item"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "What", .fact = "Its name, on the menu or at the supplier; not known when it has none"},
    {.name = "article_code", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_FACT_ARTICLE_CODE, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Article of the supplier", .fact = "The code the supplier gives it; not known when no article belongs to it"},
    {.name = "product_number", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_FACT_PRODUCT_NUMBER,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Number at the till", .fact = "The number of the product, to be shown where a name is missing"},
    {.name = "amount_milli", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_AMOUNT, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "How much", .fact = "The amount in one drink, in thousandths of the unit"},
    {.name = "unit", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_UNIT, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Unit", .states = "ml piece", .fact = "The unit of the amount; not known when the stock item has none"},
};

static const rows_list recipes_ask_page_lists[] = {
    {.name = "parts", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .parent = RECIPES_ASK_SHAPE_PAGE},
    {.name = "plain", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .parent = RECIPES_ASK_SHAPE_PAGE},
};

const rows_table recipes_ask_page_table = {.columns = recipes_ask_page_columns,
                                           .lists = recipes_ask_page_lists,
                                           .shape = RECIPES_ASK_SHAPE_PAGE,
                                           .column_count = sizeof recipes_ask_page_columns / sizeof recipes_ask_page_columns[0],
                                           .list_count = sizeof recipes_ask_page_lists / sizeof recipes_ask_page_lists[0]};

typedef struct recipes_ask_page {
    const recipes_book *book;
    const recipes_item *item;
    const trade_drain_recipe *recipe;
    uint32_t product;
    uint8_t reserved[4];
} recipes_ask_page;

static void recipes_ask_page_unit(rows *builder, uint8_t key, uint8_t unit) {
    if (unit == RECIPES_UNIT_ML) rows_text(builder, key, core_str_from_cstr("ml"));
    if (unit == RECIPES_UNIT_PIECE) rows_text(builder, key, core_str_from_cstr("piece"));
}

static void recipes_ask_page_name(rows *builder, uint8_t key, core_str_t name) {
    if (name.len > 0u) rows_text_masked(builder, key, name, ROWS_MASK_SPACE);
}

static core_str_t recipes_ask_page_item_name(const recipes_item *item) {
    return item == NULL ? (core_str_t){NULL, 0} : (core_str_t){item->name, recipes_ask_name_bytes(item->name)};
}

static const char *recipes_ask_page_state(const trade_drain_recipe *recipe) {
    if (recipe == NULL) return "none";
    return recipe->count == 0u ? "empty" : "parts";
}

static void recipes_ask_page_stock(rows *builder, const recipes_ask_page *page, bool listed) {
    uint32_t users = recipes_book_users(page->book, page->product);
    const trade_drain_size *size = recipes_book_size(page->book, page->product);
    if (size != NULL && size->size_milli > 0) {
        rows_signed(builder, RECIPES_ASK_FACT_SIZE, size->size_milli);
        recipes_ask_page_unit(builder, RECIPES_ASK_FACT_UNIT, size->unit);
    }
    rows_unsigned(builder, RECIPES_ASK_FACT_USED_BY, users);
    if (listed) rows_unsigned(builder, RECIPES_ASK_FACT_MORE_USERS, users > RECIPES_ASK_USERS_MAX ? users - RECIPES_ASK_USERS_MAX : 0u);
}

void recipes_ask_page_row(rows *builder, const recipes_book *book, uint32_t product, const char *role) {
    const recipes_item *item = recipes_book_item(book, product);
    rows_begin(builder, item != NULL ? RECIPES_ASK_SHAPE_PAGE_PART : RECIPES_ASK_SHAPE_PAGE_PLAIN);
    recipes_ask_data_id(builder, RECIPES_ASK_PART_KEY_ID, product);
    recipes_ask_data_open(builder, book, product);
    rows_text(builder, RECIPES_ASK_FACT_ROLE, core_str_from_cstr(role));
    recipes_ask_page_name(builder, RECIPES_ASK_PART_KEY_NAME, recipes_ask_page_item_name(item));
    if (item == NULL) rows_unsigned(builder, RECIPES_ASK_FACT_PRODUCT_NUMBER, product);
}

void recipes_ask_page_amount(rows *builder, const recipes_book *book, uint32_t stock, int64_t milli) {
    rows_signed(builder, RECIPES_ASK_PART_KEY_AMOUNT, milli);
    recipes_ask_page_unit(builder, RECIPES_ASK_PART_KEY_UNIT, recipes_book_pack(book, stock).unit);
}

static void recipes_ask_page_part(rows *builder, const recipes_book *book, const trade_drain_part *part) {
    const recipes_link *link = recipes_book_item(book, part->stock) == NULL ? recipes_book_link(book, part->stock) : NULL;
    recipes_ask_page_row(builder, book, part->stock, "part");
    if (link != NULL) {
        recipes_ask_page_name(builder, RECIPES_ASK_PART_KEY_NAME, recipes_ask_article_name(link));
        recipes_ask_page_name(builder, RECIPES_ASK_FACT_ARTICLE_CODE, recipes_ask_article_code(link));
    }
    recipes_ask_page_amount(builder, book, part->stock, part->amount_milli);
}

static void recipes_ask_page_head(rows *builder, const recipes_ask_page *page, bool stock) {
    rows_begin(builder, RECIPES_ASK_SHAPE_PAGE);
    recipes_ask_data_id(builder, RECIPES_ASK_PRODUCT_KEY_ID, page->product);
    recipes_ask_page_name(builder, RECIPES_ASK_PRODUCT_KEY_NAME, recipes_ask_page_item_name(page->item));
    rows_unsigned(builder, RECIPES_ASK_FACT_ON_MENU, page->item != NULL);
    rows_unsigned(builder, RECIPES_ASK_FACT_STOCK, stock);
    rows_text(builder, RECIPES_ASK_FACT_RECIPE, core_str_from_cstr(recipes_ask_page_state(page->recipe)));
}

static void recipes_ask_page_parts(rows *builder, const recipes_ask_page *page) {
    if (page->recipe == NULL) return;
    uint32_t count = page->recipe->count < RECIPES_PARTS_MAX ? page->recipe->count : RECIPES_PARTS_MAX;
    for (uint32_t index = 0; index < count; index++) recipes_ask_page_part(builder, page->book, &page->recipe->parts[index]);
}

static void recipes_ask_fill_page(rows *builder, const void *subject) {
    const recipes_ask_page *page = subject;
    bool stock = page->item != NULL && recipes_book_is_stock(page->book, page->item);
    bool has_parts = page->recipe != NULL && page->recipe->count > 0u;
    if (page->item == NULL && page->recipe == NULL) return;
    recipes_ask_page_head(builder, page, stock);
    if (stock) recipes_ask_page_stock(builder, page, !has_parts);
    if (stock && !has_parts) recipes_ask_page_users(builder, page->book, page->product);
    else recipes_ask_page_parts(builder, page);
}

bool recipes_ask_product_collect(const recipes_book *book, uint32_t product, recipes_ask_place *place) {
    recipes_ask_page page = {.book = book, .product = product};
    rows_reply reply = {.fill = recipes_ask_fill_page, .subject = &page};
    if (place == NULL) return false;
    place->bytes = 0;
    if (book == NULL || product == 0u || place->place == NULL) return false;
    page.item = recipes_book_item(book, product);
    page.recipe = recipes_book_recipe(book, product);
    return rows_collect(&reply, place->place, place->capacity, &place->bytes);
}
