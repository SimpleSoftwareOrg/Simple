#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static const rows_field page_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "price", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_PRICE,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Price in the till"},
    {.name = "words", .shape = VIEW_PRODUCTS_SHAPE_PAGE_NOTE, .key = VIEW_PRODUCTS_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "words", .shape = VIEW_PRODUCTS_SHAPE_PAGE_WAIT, .key = VIEW_PRODUCTS_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "What waits"},
    {.name = "end_words", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_END_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
};

static const rows_list page_lists[] = {
    {.name = "notes", .shape = VIEW_PRODUCTS_SHAPE_PAGE_NOTE, .parent = VIEW_PRODUCTS_SHAPE_PAGE},
    {.name = "waits", .shape = VIEW_PRODUCTS_SHAPE_PAGE_WAIT, .parent = VIEW_PRODUCTS_SHAPE_PAGE},
};

const rows_table view_products_page_table = {.columns = page_columns,
                                             .lists = page_lists,
                                             .shape = VIEW_PRODUCTS_SHAPE_PAGE,
                                             .column_count = sizeof page_columns / sizeof page_columns[0],
                                             .list_count = sizeof page_lists / sizeof page_lists[0]};

static const char *const page_sale_words[] = {
    [ITEMS_SALE_RETIRED] = "Not on sale now", [ITEMS_SALE_DELETED] = "Deleted at the till", [ITEMS_SALE_GONE] = "Gone from the till"};

static void page_line(rows *builder, uint16_t shape, const char *words) {
    rows_begin(builder, shape);
    rows_text(builder, VIEW_PRODUCTS_PAGE_KEY_WORDS, core_str_from_cstr(words));
}

static uint8_t page_waiting(const items_menu *menu, uint32_t key) {
    items_change_info change;
    return items_change_of(menu, key, &change) && change.state == POS_STATE_WAITING ? change.mask : 0;
}

static const char *page_sale(const items_menu *menu, const items_view *shown, bool in_till) {
    bool sells = items_till_sells(menu, shown->key);
    if (shown->sale == ITEMS_SALE_RETIRED && sells) return "To be taken off sale. The till still sells it";
    if (shown->sale == ITEMS_SALE_ON && in_till && !sells) return "To be put on sale. The till does not sell it yet";
    return shown->sale < sizeof page_sale_words / sizeof page_sale_words[0] ? page_sale_words[shown->sale] : NULL;
}

static bool page_left(const items_view *shown) {
    return shown->sale == ITEMS_SALE_GONE || shown->sale == ITEMS_SALE_DELETED;
}

static bool page_is_stock(const items_menu *menu, const items_view *shown) {
    core_str_t prefix = core_str_from_cstr("Stock: ");
    for (uint32_t index = 0; index < shown->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (core_str_starts_with(items_group_name(menu, shown->groups[index]), prefix)) return true;
    }
    return false;
}

static bool page_price(const items_menu *menu, const items_view *shown, int32_t *cents) {
    if (!items_till_price(menu, shown->key, cents) || page_left(shown)) return false;
    return *cents != 0 || !page_is_stock(menu, shown);
}

static void page_notes(rows *builder, const view_products_read *read, const items_view *shown, bool in_till) {
    uint8_t waiting = page_waiting(read->menu, shown->key);
    const char *sale = page_sale(read->menu, shown, in_till);
    if (sale != NULL) page_line(builder, VIEW_PRODUCTS_SHAPE_PAGE_NOTE, sale);
    if (!in_till) page_line(builder, VIEW_PRODUCTS_SHAPE_PAGE_NOTE, "Not in the till yet");
    if (in_till && (waiting & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0) {
        page_line(builder, VIEW_PRODUCTS_SHAPE_PAGE_NOTE, "Change not in the till yet");
    }
    if (read->owner && in_till && (waiting & POS_FIELD_PRICE) != 0) page_line(builder, VIEW_PRODUCTS_SHAPE_PAGE_WAIT, "New price waiting");
}

static void view_products_page_price_end(view_products_end *end, int32_t cents) {
    char storage[WORDS_CENTS_BYTES + 8];
    char digits[WORDS_CENTS_BYTES];
    core_buf_t price;
    if (!core_buf_init(&price, storage, sizeof storage)) return;
    core_buf_put(&price, digits, words_cents_text(cents, digits, sizeof digits));
    core_buf_put_str(&price, core_str_from_cstr(" \xe2\x82\xac"));
    view_products_end_add(end, core_buf_str(&price));
}

static void view_products_page_put_end(rows *builder, const items_menu *menu, const items_view *shown, bool in_till) {
    view_products_end end = {0};
    int32_t cents;
    uint8_t waiting = page_waiting(menu, shown->key);
    const char *sale = page_sale(menu, shown, in_till);
    if (sale != NULL) view_products_end_add(&end, core_str_from_cstr(sale));
    if (!in_till) view_products_end_add(&end, core_str_from_cstr("Not in the till yet"));
    if (in_till && (waiting & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0) {
        view_products_end_add(&end, core_str_from_cstr("Change not in the till yet"));
    }
    if (page_price(menu, shown, &cents)) view_products_page_price_end(&end, cents);
    view_products_end_emit(builder, VIEW_PRODUCTS_PAGE_KEY_END_WORDS, &end);
}

void view_products_page_row(rows *builder, const view_products_read *read, uint32_t key) {
    items_view shown;
    int32_t cents;
    if (!items_item_view(read->menu, key, &shown)) return;
    bool in_till = items_till_price(read->menu, key, &cents);
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_PAGE);
    view_products_data_put_id_open(builder, shown.pos_id, shown.key);
    if (shown.name.len == 0) {
        rows_text(builder, VIEW_PRODUCTS_PAGE_KEY_NAME, core_str_from_cstr("(no name)"));
    } else {
        view_products_put_user(builder, VIEW_PRODUCTS_PAGE_KEY_NAME, shown.name);
    }
    if (page_price(read->menu, &shown, &cents)) rows_cents(builder, VIEW_PRODUCTS_PAGE_KEY_PRICE, cents);
    view_products_page_put_end(builder, read->menu, &shown, in_till);
    page_notes(builder, read, &shown, in_till);
}
