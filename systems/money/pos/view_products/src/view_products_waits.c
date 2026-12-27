#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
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
    {.name = "end_words", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_END_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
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

typedef struct view_products_waits_out {
    rows *builder;
    view_products_end *end;
} view_products_waits_out;

static void waits_line(view_products_waits_out out, uint16_t shape, core_str_t words) {
    if (out.end != NULL) {
        view_products_end_add(out.end, words);
        return;
    }
    rows_begin(out.builder, shape);
    view_products_put_user(out.builder, VIEW_PRODUCTS_PAGE_KEY_WORDS, words);
}

static void waits_asked(view_products_waits_out out, const char *head, core_str_t what) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t line;
    size_t len = strlen(head);
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    if (out.end != NULL && len >= 2u && head[len - 2u] == ':') {
        core_buf_put(&line, head, len - 2u);
        core_buf_put_char(&line, ' ');
    } else {
        core_buf_put(&line, head, len);
    }
    core_buf_put_str(&line, what);
    waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_group(view_products_waits_out out, const char *head, const items_menu *menu, uint32_t group) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t name;
    if (!core_buf_init(&name, storage, sizeof storage)) return;
    view_products_data_append_group(&name, menu, group);
    waits_asked(out, head, core_buf_str(&name));
}

static void waits_price(view_products_waits_out out, const char *head, int32_t cents) {
    char storage[WORDS_CENTS_BYTES + 8];
    char digits[WORDS_CENTS_BYTES];
    core_buf_t price;
    if (!core_buf_init(&price, storage, sizeof storage)) return;
    core_buf_put(&price, digits, words_cents_text(cents, digits, sizeof digits));
    core_buf_put_str(&price, core_str_from_cstr(" \xe2\x82\xac"));
    waits_asked(out, head, core_buf_str(&price));
}

static void waits_added(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    waits_asked(out, "New product", (core_str_t){NULL, 0});
    waits_group(out, "Group: ", menu, change->group);
    waits_price(out, "Price: ", change->price_cents);
    if (change->forbid != 0u) waits_asked(out, "Not on sale at first", (core_str_t){NULL, 0});
}

static void waits_changed(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    if ((change->mask & POS_FIELD_NAME) != 0u) waits_asked(out, "New name: ", change->name);
    if ((change->mask & POS_FIELD_GROUP) != 0u) waits_group(out, "New group: ", menu, change->group);
    if ((change->mask & POS_FIELD_PRICE) != 0u) waits_price(out, "New price: ", change->price_cents);
    if ((change->mask & POS_FIELD_SALES) == 0u) return;
    waits_asked(out, change->forbid != 0u ? "Take it off sale" : "Put it on sale", (core_str_t){NULL, 0});
}

static void waits_refused(view_products_waits_out out, const char *words, core_str_t reason) {
    if (words != NULL) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, core_str_from_cstr(words));
    if (reason.len > 0u) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, reason);
}

static void waits_state(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    items_category_info category;
    if (change->state == POS_STATE_FAILED) {
        waits_refused(out, "Refused by the till", change->reason);
        return;
    }
    if (out.end != NULL && change->state != POS_STATE_WAITING) {
        waits_refused(out, "Not understood", (core_str_t){NULL, 0});
        return;
    }
    if (!view_products_waits_for_category(change)) {
        waits_refused(out, out.end != NULL ? NULL : "Not in the till yet", (core_str_t){NULL, 0});
        return;
    }
    if (items_category_describe(menu, change->group, &category) && category.state == POS_STATE_FAILED) {
        waits_refused(out, "Its group was refused by the till", category.reason);
        return;
    }
    waits_refused(out, "Waiting for its group", (core_str_t){NULL, 0});
}

static bool view_products_end_blank(unsigned char byte) {
    return byte <= ' ' || byte == 0x7Fu;
}

static size_t view_products_end_step(const unsigned char *bytes, size_t len) {
    size_t step = json_utf8_seq_len(bytes, len);
    return step == 0u ? 1u : step;
}

static size_t view_products_end_cut(const unsigned char *bytes, size_t len) {
    size_t position = 0u;
    size_t word_end = 0u;
    size_t cut_blank = 0u;
    while (position < len) {
        size_t step = view_products_end_step(bytes + position, len - position);
        bool blank = step == 1u && view_products_end_blank(bytes[position]);
        if (blank) cut_blank = word_end;
        if (position + step > VIEW_PRODUCTS_END_LIMIT - 3u) break;
        if (!blank && bytes[position] != ',') word_end = position + step;
        position += step;
    }
    return cut_blank > 0u ? cut_blank : position;
}

void view_products_end_add(view_products_end *end, core_str_t text) {
    size_t room;
    size_t take;
    if (text.len == 0u || text.ptr == NULL || end->over) return;
    if (end->used > 0u) {
        if (end->used + 2u > sizeof end->bytes) {
            end->over = true;
            return;
        }
        memcpy(end->bytes + end->used, ", ", 2u);
        end->used += 2u;
    }
    room = sizeof end->bytes - end->used;
    take = text.len <= room ? text.len : room;
    if (take > 0u) memcpy(end->bytes + end->used, text.ptr, take);
    end->used += take;
    if (text.len > take) end->over = true;
}

void view_products_end_emit(rows *builder, uint8_t key, const view_products_end *end) {
    char out[VIEW_PRODUCTS_END_ROOM];
    size_t cut;
    if (end->used == 0u) return;
    if (!end->over && end->used <= VIEW_PRODUCTS_END_LIMIT) {
        view_products_put_user(builder, key, (core_str_t){end->bytes, end->used});
        return;
    }
    cut = view_products_end_cut((const unsigned char *)end->bytes, end->used);
    if (cut > 0u) memcpy(out, end->bytes, cut);
    memcpy(out + cut, "\xE2\x80\xA6", 3u);
    view_products_put_user(builder, key, (core_str_t){out, cut + 3u});
}

void view_products_waits_row(rows *builder, const items_menu *menu, uint32_t change_id) {
    items_change_info change;
    view_products_end end = {0};
    view_products_waits_out end_out = {.builder = builder, .end = &end};
    view_products_waits_out row_out = {.builder = builder};
    if (!items_change_get(menu, change_id, &change)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_WAITING);
    view_products_data_put_id_open(builder, change.pos_id, change.key);
    view_products_data_put_change_name(builder, menu, &change);
    waits_state(end_out, menu, &change);
    if (change.kind == POS_CHANGE_ADD) waits_added(end_out, menu, &change);
    else waits_changed(end_out, menu, &change);
    view_products_end_emit(builder, VIEW_PRODUCTS_PAGE_KEY_END_WORDS, &end);
    if (change.kind == POS_CHANGE_ADD) waits_added(row_out, menu, &change);
    else waits_changed(row_out, menu, &change);
    waits_state(row_out, menu, &change);
}
