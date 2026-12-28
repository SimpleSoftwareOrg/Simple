#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { RECIPES_ASK_PAGE_TEXT_BYTES = 128 };

static const rows_field recipes_ask_page_columns[] = {
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_PRODUCT_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE, .key = RECIPES_ASK_PRODUCT_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "words", .shape = RECIPES_ASK_SHAPE_PAGE_NOTE, .key = RECIPES_ASK_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product"},
    {.name = "amount", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "How much"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE_PART, .key = RECIPES_ASK_PART_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "What"},
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "amount", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "How much"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PAGE_PLAIN, .key = RECIPES_ASK_PART_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "What"},
};

static const rows_list recipes_ask_page_lists[] = {
    {.name = "notes", .shape = RECIPES_ASK_SHAPE_PAGE_NOTE, .parent = RECIPES_ASK_SHAPE_PAGE},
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

static void recipes_ask_page_note(rows *builder, core_str_t words) {
    rows_begin(builder, RECIPES_ASK_SHAPE_PAGE_NOTE);
    rows_text(builder, RECIPES_ASK_PAGE_KEY_WORDS, words);
}

static void recipes_ask_page_stock(rows *builder, const recipes_ask_page *page) {
    char text[RECIPES_ASK_PAGE_TEXT_BYTES];
    core_buf_t words;
    uint32_t users = recipes_book_users(page->book, page->product);
    if (!core_buf_init(&words, text, sizeof text)) return;
    core_buf_put_str(&words, core_str_from_cstr("Stock item, "));
    recipes_ask_data_put_size(&words, recipes_book_size(page->book, page->product));
    core_buf_put_str(&words, core_str_from_cstr(", used by "));
    core_buf_put_u64(&words, users);
    core_buf_put_str(&words, core_str_from_cstr(users == 1u ? " recipe." : " recipes."));
    recipes_ask_page_note(builder, core_buf_str(&words));
}

static void recipes_ask_page_notes(rows *builder, const recipes_ask_page *page) {
    if (page->item != NULL && recipes_book_is_stock(page->book, page->item)) {
        recipes_ask_page_stock(builder, page);
        return;
    }
    if (page->recipe == NULL) recipes_ask_page_note(builder, core_str_from_cstr("No recipe yet."));
    if (page->recipe != NULL && page->recipe->count == 0u) recipes_ask_page_note(builder, core_str_from_cstr("Uses no stock."));
}

void recipes_ask_page_row(rows *builder, const recipes_book *book, uint32_t product) {
    bool known = recipes_book_item(book, product) != NULL;
    rows_begin(builder, known ? RECIPES_ASK_SHAPE_PAGE_PART : RECIPES_ASK_SHAPE_PAGE_PLAIN);
    recipes_ask_data_id(builder, RECIPES_ASK_PART_KEY_ID, product);
    recipes_ask_data_open(builder, book, product);
}

static void recipes_ask_page_part(rows *builder, const recipes_book *book, const trade_drain_part *part) {
    char text[RECIPES_ASK_PAGE_TEXT_BYTES];
    core_buf_t words;
    recipes_ask_page_row(builder, book, part->stock);
    if (!core_buf_init(&words, text, sizeof text)) return;
    recipes_ask_data_put_amount(&words, part->amount_milli);
    recipes_ask_data_put_unit(&words, recipes_book_pack(book, part->stock).unit, part->amount_milli);
    rows_text(builder, RECIPES_ASK_PART_KEY_AMOUNT, core_buf_str(&words));
    if (!core_buf_init(&words, text, sizeof text)) return;
    recipes_ask_data_put_part_name(&words, book, part->stock);
    rows_text_masked(builder, RECIPES_ASK_PART_KEY_NAME, core_buf_str(&words), ROWS_MASK_SPACE);
}

static void recipes_ask_fill_page(rows *builder, const void *subject) {
    const recipes_ask_page *page = subject;
    bool stock = page->item != NULL && recipes_book_is_stock(page->book, page->item);
    bool has_parts = page->recipe != NULL && page->recipe->count > 0u;
    if (page->item == NULL && page->recipe == NULL) return;
    rows_begin(builder, RECIPES_ASK_SHAPE_PAGE);
    recipes_ask_data_id(builder, RECIPES_ASK_PRODUCT_KEY_ID, page->product);
    recipes_ask_data_item_name(builder, page->item);
    recipes_ask_page_notes(builder, page);
    if (stock && !has_parts) {
        recipes_ask_page_users(builder, page->book, page->product);
        return;
    }
    if (page->recipe == NULL) return;
    uint32_t count = page->recipe->count < RECIPES_PARTS_MAX ? page->recipe->count : RECIPES_PARTS_MAX;
    for (uint32_t index = 0; index < count; index++) recipes_ask_page_part(builder, page->book, &page->recipe->parts[index]);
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
