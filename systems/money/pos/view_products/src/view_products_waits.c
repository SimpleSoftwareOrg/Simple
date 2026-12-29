#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"


enum { WAITS_LINE_BYTES = 2 * POS_NAME_BYTES + 48, WAITS_GROUP_LINE_BYTES = (POS_ITEM_GROUPS + 1) * POS_NAME_BYTES + 48 };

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
    const items_view *till;
} view_products_waits_out;

static void waits_line(view_products_waits_out out, uint16_t shape, core_str_t words) {
    if (out.end != NULL) {
        view_products_end_add(out.end, words);
        return;
    }
    rows_begin(out.builder, shape);
    view_products_put_user(out.builder, VIEW_PRODUCTS_PAGE_KEY_WORDS, words);
}

static void waits_put_head(core_buf_t *line, bool for_end, const char *head) {
    size_t len = strlen(head);
    if (for_end && len >= 2u && head[len - 2u] == ':') {
        core_buf_put(line, head, len - 2u);
        core_buf_put_char(line, ' ');
        return;
    }
    core_buf_put(line, head, len);
}

static void waits_append_old_name(core_buf_t *line, core_str_t name) {
    core_buf_put_str(line, core_str_from_cstr(" (now "));
    core_buf_put_str(line, name.len == 0u ? core_str_from_cstr("(no name)") : name);
    core_buf_put_char(line, ')');
}

static void waits_append_till_group(core_buf_t *line, const items_menu *menu, uint32_t group) {
    core_str_t name;
    if (items_till_group_name(menu, group, &name) && name.len != 0u) {
        core_buf_put_str(line, name);
        return;
    }
    core_buf_put_str(line, core_str_from_cstr("group "));
    view_products_data_format_group_id(line, group);
}

static void waits_append_old_groups(core_buf_t *line, const items_menu *menu, const items_view *till) {
    core_buf_put_str(line, core_str_from_cstr(" (now "));
    if (till->n_groups == 0u) core_buf_put_str(line, core_str_from_cstr("no group"));
    for (uint8_t index = 0u; index < till->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (index > 0u) core_buf_put_str(line, core_str_from_cstr(", "));
        waits_append_till_group(line, menu, till->groups[index]);
    }
    core_buf_put_char(line, ')');
}

static void waits_append_price(core_buf_t *line, int32_t cents) {
    char digits[WORDS_CENTS_BYTES];
    core_buf_put(line, digits, words_cents_text(cents, digits, sizeof digits));
    core_buf_put_str(line, core_str_from_cstr(" \xe2\x82\xac"));
}

static void waits_asked(view_products_waits_out out, const char *head, core_str_t what) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    waits_put_head(&line, out.end != NULL, head);
    core_buf_put_str(&line, what);
    waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_name(view_products_waits_out out, core_str_t name) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    waits_put_head(&line, out.end != NULL, "New name: ");
    core_buf_put_str(&line, name);
    if (out.till != NULL) waits_append_old_name(&line, out.till->name);
    waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_group(view_products_waits_out out, const char *head, const items_menu *menu, uint32_t group) {
    char storage[WAITS_GROUP_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    waits_put_head(&line, out.end != NULL, head);
    view_products_data_append_group(&line, menu, group);
    if (out.till != NULL) waits_append_old_groups(&line, menu, out.till);
    waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_price(view_products_waits_out out, const char *head, int32_t cents) {
    char storage[WAITS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    waits_put_head(&line, out.end != NULL, head);
    waits_append_price(&line, cents);
    if (out.till != NULL) {
        core_buf_put_str(&line, core_str_from_cstr(" (now "));
        waits_append_price(&line, out.till->price_cents);
        core_buf_put_char(&line, ')');
    }
    waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void waits_added(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    waits_asked(out, "New product", (core_str_t){NULL, 0});
    waits_group(out, "Group: ", menu, change->group);
    waits_price(out, "Price: ", change->price_cents);
    if (change->forbid != 0u) waits_asked(out, "Not on sale at first", (core_str_t){NULL, 0});
}

static void waits_changed(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    if ((change->mask & POS_FIELD_NAME) != 0u) waits_name(out, change->name);
    if ((change->mask & POS_FIELD_GROUP) != 0u) waits_group(out, "New group: ", menu, change->group);
    if ((change->mask & POS_FIELD_PRICE) != 0u) waits_price(out, "New price: ", change->price_cents);
    if ((change->mask & POS_FIELD_SALES) == 0u) return;
    waits_asked(out, change->forbid != 0u ? "Take it off sale" : "Put it on sale", (core_str_t){NULL, 0});
}

static const char *waits_retry_words(bool for_end, bool added) {
    if (added) return "Ask for it again or drop it";
    return for_end ? "Ask again or ask for the old value"
                   : "Ask for the change again, or ask for the old value to leave it as it is";
}

static void waits_refused(view_products_waits_out out, const char *words, const char *action, core_str_t reason) {
    if (words != NULL) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, core_str_from_cstr(words));
    if (out.end != NULL && action != NULL) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, core_str_from_cstr(action));
    if (reason.len > 0u) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, reason);
    if (out.end == NULL && action != NULL) waits_line(out, VIEW_PRODUCTS_SHAPE_WAITING_NOTE, core_str_from_cstr(action));
}

static void waits_state(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    items_category_info category;
    if (change->state == POS_STATE_FAILED) {
        waits_refused(out, "Refused by the till", waits_retry_words(out.end != NULL, change->kind == POS_CHANGE_ADD), change->reason);
        return;
    }
    if (out.end != NULL && change->state != POS_STATE_WAITING) {
        waits_refused(out, "Not understood", NULL, (core_str_t){NULL, 0});
        return;
    }
    if (!view_products_waits_for_category(change)) {
        waits_refused(out, out.end != NULL ? NULL : "Not in the till yet", NULL, (core_str_t){NULL, 0});
        return;
    }
    if (items_category_describe(menu, change->group, &category) && category.state == POS_STATE_FAILED) {
        waits_refused(out, "Its group was refused by the till", "Ask for the group again or choose another", category.reason);
        return;
    }
    waits_refused(out, "Waiting for its group", NULL, (core_str_t){NULL, 0});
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

static void waits_build_end(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    waits_state(out, menu, change);
    if (change->kind == POS_CHANGE_ADD) waits_added(out, menu, change);
    else waits_changed(out, menu, change);
}

static void waits_build_row(view_products_waits_out out, const items_menu *menu, const items_change_info *change) {
    if (change->kind == POS_CHANGE_ADD) waits_added(out, menu, change);
    else waits_changed(out, menu, change);
    waits_state(out, menu, change);
}

void view_products_waits_row(rows *builder, const items_menu *menu, uint32_t change_id) {
    items_change_info change;
    items_view till;
    view_products_end end = {0};
    const items_view *old = NULL;
    if (!items_change_get(menu, change_id, &change)) return;
    if (change.kind != POS_CHANGE_ADD && items_till_item(menu, change.key, &till)) old = &till;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_WAITING);
    view_products_data_put_id_open(builder, change.pos_id, change.key);
    view_products_data_put_change_name(builder, menu, &change);
    waits_build_end((view_products_waits_out){.builder = builder, .end = &end, .till = old}, menu, &change);
    if (old != NULL && (end.over || end.used > VIEW_PRODUCTS_END_LIMIT)) {
        end = (view_products_end){0};
        waits_build_end((view_products_waits_out){.builder = builder, .end = &end}, menu, &change);
    }
    view_products_end_emit(builder, VIEW_PRODUCTS_PAGE_KEY_END_WORDS, &end);
    waits_build_row((view_products_waits_out){.builder = builder, .till = old}, menu, &change);
}
