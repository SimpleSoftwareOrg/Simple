#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

enum { WAITS_LINE_BYTES = 2 * POS_NAME_BYTES + 48 };

static const rows_field waits_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "words", .shape = VIEW_PRODUCTS_SHAPE_WAITING_ASKED, .key = VIEW_PRODUCTS_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked for"},
    {.name = "words", .shape = VIEW_PRODUCTS_SHAPE_WAITING_NOTE, .key = VIEW_PRODUCTS_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Till"},
};

static const rows_list waits_lists[] = {
    {.name = "asked", .shape = VIEW_PRODUCTS_SHAPE_WAITING_ASKED, .parent = VIEW_PRODUCTS_SHAPE_WAITING},
    {.name = "notes", .shape = VIEW_PRODUCTS_SHAPE_WAITING_NOTE, .parent = VIEW_PRODUCTS_SHAPE_WAITING},
};

const rows_table view_products_waiting_table = {.columns = waits_columns,
                                                .lists = waits_lists,
                                                .shape = VIEW_PRODUCTS_SHAPE_WAITING,
                                                .column_count = sizeof waits_columns / sizeof waits_columns[0],
                                                .list_count = sizeof waits_lists / sizeof waits_lists[0]};

static void waits_line(rows *builder, uint16_t shape, core_str_t words) {
    rows_begin(builder, shape);
    view_products_put_user(builder, VIEW_PRODUCTS_PAGE_KEY_WORDS, words);
}

static void waits_asked(rows *builder, const char *head, core_str_t what) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr(head));
    core_buf_put_str(&line, what);
    waits_line(builder, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_group(rows *builder, const char *head, const items_menu *menu, uint32_t group) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t name;
    if (!core_buf_init(&name, storage, sizeof storage)) return;
    view_products_data_append_group(&name, menu, group);
    waits_asked(builder, head, core_buf_str(&name));
}

static void waits_price(rows *builder, const char *head, int32_t cents) {
    char storage[WORDS_CENTS_BYTES + 8];
    char digits[WORDS_CENTS_BYTES];
    core_buf_t price;
    if (!core_buf_init(&price, storage, sizeof storage)) return;
    core_buf_put(&price, digits, words_cents_text(cents, digits, sizeof digits));
    core_buf_put_str(&price, core_str_from_cstr(" \xe2\x82\xac"));
    waits_asked(builder, head, core_buf_str(&price));
}

static void waits_added(rows *builder, const items_menu *menu, const items_change_info *change) {
    waits_asked(builder, "New product", (core_str_t){NULL, 0});
    waits_group(builder, "Group: ", menu, change->group);
    waits_price(builder, "Price: ", change->price_cents);
    if (change->forbid != 0u) waits_asked(builder, "Not on sale at first", (core_str_t){NULL, 0});
}

static void waits_changed(rows *builder, const items_menu *menu, const items_change_info *change) {
    if ((change->mask & POS_FIELD_NAME) != 0u) waits_asked(builder, "New name: ", change->name);
    if ((change->mask & POS_FIELD_GROUP) != 0u) waits_group(builder, "New group: ", menu, change->group);
    if ((change->mask & POS_FIELD_PRICE) != 0u) waits_price(builder, "New price: ", change->price_cents);
    if ((change->mask & POS_FIELD_SALES) == 0u) return;
    waits_asked(builder, change->forbid != 0u ? "Take it off sale" : "Put it on sale", (core_str_t){NULL, 0});
}

static void waits_refused(rows *builder, const char *words, core_str_t reason) {
    waits_line(builder, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, core_str_from_cstr(words));
    if (reason.len > 0u) waits_line(builder, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, reason);
}

static void waits_state(rows *builder, const items_menu *menu, const items_change_info *change) {
    items_category_info category;
    if (change->state == POS_STATE_FAILED) {
        waits_refused(builder, "Refused by the till", change->reason);
        return;
    }
    if (!view_products_waits_for_category(change)) {
        waits_refused(builder, "Not in the till yet", (core_str_t){NULL, 0});
        return;
    }
    if (items_category_describe(menu, change->group, &category) && category.state == POS_STATE_FAILED) {
        waits_refused(builder, "Its group was refused by the till", category.reason);
        return;
    }
    waits_refused(builder, "Waiting for its group", (core_str_t){NULL, 0});
}

void view_products_waits_row(rows *builder, const items_menu *menu, uint32_t change_id) {
    items_change_info change;
    if (!items_change_get(menu, change_id, &change)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_WAITING);
    view_products_data_put_id_open(builder, change.pos_id, change.key);
    view_products_data_put_change_name(builder, menu, &change);
    if (change.kind == POS_CHANGE_ADD) waits_added(builder, menu, &change);
    else waits_changed(builder, menu, &change);
    waits_state(builder, menu, &change);
}
