#include "lib/base/core/str.h"
#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

#include <string.h>

#include "systems/trade/shared/trade_text/trade_text.h"

static bool same_text(const char *left, const char *right, size_t bytes) {
    return core_str_eq(core_str_from_bounded(left, bytes), core_str_from_bounded(right, bytes));
}

static uint32_t find_inventory(const mix_sales_book *book, const char *inventory) {
    for (uint32_t index = 0; index < book->item_count && index < MIX_SALES_ITEMS; index++) {
        if (same_text(book->items[index].inventory, inventory, MIX_INVENTORY_BYTES)) return index + 1u;
    }
    return 0;
}

/* Fills the first MIX_INVENTORY_BYTES - 1 bytes: the name, then zeros. */
static void keep_inventory(char *kept, const char *inventory) {
    core_str_t name = core_str_from_bounded(inventory, MIX_INVENTORY_BYTES - 1);
    if (name.len != 0) memcpy(kept, name.ptr, name.len);
    memset(kept + name.len, 0, MIX_INVENTORY_BYTES - 1 - name.len);
}

uint32_t mix_sales_item_of(mix_sales_book *book, const char *inventory) {
    uint32_t found;
    if (inventory[0] == 0) return 0;
    found = find_inventory(book, inventory);
    if (found != 0) return found;
    if (book->item_count >= MIX_SALES_ITEMS) {
        if (book->menu_full < UINT32_MAX) book->menu_full++;
        return 0;
    }
    keep_inventory(book->items[book->item_count].inventory, inventory);
    book->item_count++;
    return book->item_count;
}

void mix_sales_book_on_put_item(mix_sales_book *book, const ev_head *head, const pos_put_item *event) {
    char inventory[MIX_INVENTORY_BYTES];
    uint32_t item;
    mix_sales_item *found;
    (void)head;
    trade_text_keep(inventory, event->inv, sizeof inventory);
    item = mix_sales_item_of(book, inventory);
    if (item == 0) return;
    found = &book->items[item - 1u];
    found->pos_id = event->pos_id;
    found->price_cents = event->price_cents;
    for (uint8_t group = 0; group < MIX_SALES_GROUPS; group++) {
        found->groups[group] = group < event->n_groups ? event->groups[group] : 0u;
    }
}

void mix_sales_book_on_put_item_name(mix_sales_book *book, const ev_head *head, const pos_put_name *event) {
    (void)head;
    if (event->pos_id == 0) return;
    for (uint32_t index = 0; index < book->item_count && index < MIX_SALES_ITEMS; index++) {
        if (book->items[index].pos_id != event->pos_id) continue;
        trade_text_keep(book->items[index].name, event->name, MIX_SALES_NAME_BYTES);
    }
}

static mix_sales_category *category_of(mix_sales_book *book, uint32_t group) {
    for (uint32_t index = 0; index < book->category_count && index < MIX_SALES_CATEGORIES; index++) {
        if (book->categories[index].group == group) return &book->categories[index];
    }
    if (book->category_count >= MIX_SALES_CATEGORIES) return NULL;
    book->categories[book->category_count].group = group;
    return &book->categories[book->category_count++];
}

void mix_sales_book_on_category_name(mix_sales_book *book, const ev_head *head, const pos_group *event) {
    mix_sales_category *found = event->group != 0 ? category_of(book, event->group) : NULL;
    (void)head;
    if (found == NULL) return;
    trade_text_keep(found->name, event->name, MIX_SALES_NAME_BYTES);
}

const mix_sales_item *mix_sales_item_at(const mix_sales_book *book, uint32_t item) {
    if (book == NULL || item == 0 || item > book->item_count || item > MIX_SALES_ITEMS) return NULL;
    return &book->items[item - 1u];
}
