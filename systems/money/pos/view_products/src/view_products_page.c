#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static const rows_field page_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING,
     .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "The number of the product"},
    {.name = "to_product", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_OPEN, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product", .fact = "The page of the product"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Name", .fact = "Its name; not known when it has none"},
    {.name = "price_cents", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_PAGE_KEY_PRICE, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Price in the till",
     .fact = "The price the till has; not known when it has none, or the product is gone, or is a stock item"},
    {.name = "sale", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_FACT_SALE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "On sale", .states = "on off deleted gone leaving coming",
     .fact = "Whether it is on sale; leaving and coming: the till has not followed yet"},
    {.name = "waits", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_FACT_WAITS, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Waits", .states = "none new change",
     .fact = "What the till does not have yet: nothing, the whole product, or a new name or group"},
    {.name = "new_price_cents", .shape = VIEW_PRODUCTS_SHAPE_PAGE, .key = VIEW_PRODUCTS_FACT_NEW_PRICE, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_MONEY, .label = "New price", .fact = "A price that waits for the till; not known when none waits"},
};

const rows_table view_products_page_table = {.columns = page_columns,
                                             .shape = VIEW_PRODUCTS_SHAPE_PAGE,
                                             .column_count = sizeof page_columns / sizeof page_columns[0]};

static uint8_t page_waiting(const items_menu *menu, uint32_t key) {
    items_change_info change;
    return items_change_of(menu, key, &change) && change.state == POS_STATE_WAITING ? change.mask : 0;
}

static const char *page_sale(const items_menu *menu, const items_view *shown, bool in_till) {
    static const char *const states[] = {[ITEMS_SALE_RETIRED] = "off", [ITEMS_SALE_DELETED] = "deleted", [ITEMS_SALE_GONE] = "gone"};
    bool sells = items_till_sells(menu, shown->key);
    if (shown->sale == ITEMS_SALE_RETIRED && sells) return "leaving";
    if (shown->sale == ITEMS_SALE_ON && in_till && !sells) return "coming";
    const char *state = shown->sale < sizeof states / sizeof states[0] ? states[shown->sale] : NULL;
    return state == NULL ? "on" : state;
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

static const char *page_waits(uint8_t waiting, bool in_till) {
    if (!in_till) return "new";
    return (waiting & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0 ? "change" : "none";
}

static void page_new_price(rows *builder, const view_products_read *read, uint32_t key) {
    items_change_info change;
    if (!read->owner || !items_change_of(read->menu, key, &change) || change.state != POS_STATE_WAITING) return;
    if ((change.mask & POS_FIELD_PRICE) != 0) rows_cents(builder, VIEW_PRODUCTS_FACT_NEW_PRICE, change.price_cents);
}

void view_products_page_row(rows *builder, const view_products_read *read, uint32_t key) {
    items_view shown;
    int32_t cents;
    if (!items_item_view(read->menu, key, &shown)) return;
    bool in_till = items_till_price(read->menu, key, &cents);
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_PAGE);
    view_products_data_put_id_open(builder, shown.pos_id, shown.key);
    if (shown.name.len > 0) view_products_put_user(builder, VIEW_PRODUCTS_PAGE_KEY_NAME, shown.name);
    if (page_price(read->menu, &shown, &cents)) rows_cents(builder, VIEW_PRODUCTS_PAGE_KEY_PRICE, cents);
    rows_text(builder, VIEW_PRODUCTS_FACT_SALE, core_str_from_cstr(page_sale(read->menu, &shown, in_till)));
    rows_text(builder, VIEW_PRODUCTS_FACT_WAITS, core_str_from_cstr(page_waits(page_waiting(read->menu, shown.key), in_till)));
    if (in_till) page_new_price(builder, read, shown.key);
}
