#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

enum { GROUPS_LINE_BYTES = POS_NAME_BYTES + 32 };

static const rows_field groups_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "group"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "words", .shape = VIEW_CATEGORIES_SHAPE_WAITING_ASKED, .key = VIEW_CATEGORIES_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked for"},
    {.name = "words", .shape = VIEW_CATEGORIES_SHAPE_WAITING_NOTE, .key = VIEW_CATEGORIES_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Till"},
};

static const rows_list groups_lists[] = {
    {.name = "asked", .shape = VIEW_CATEGORIES_SHAPE_WAITING_ASKED, .parent = VIEW_CATEGORIES_SHAPE_WAITING},
    {.name = "notes", .shape = VIEW_CATEGORIES_SHAPE_WAITING_NOTE, .parent = VIEW_CATEGORIES_SHAPE_WAITING},
};

const rows_table view_categories_waiting_table = {.columns = groups_columns,
                                                  .lists = groups_lists,
                                                  .shape = VIEW_CATEGORIES_SHAPE_WAITING,
                                                  .column_count = sizeof groups_columns / sizeof groups_columns[0],
                                                  .list_count = sizeof groups_lists / sizeof groups_lists[0]};

static bool groups_ok(const view_categories_read *read) {
    return read != NULL && read->menu != NULL && read->scratch != NULL && read->owner;
}

static size_t groups_waiting(const view_categories_read *read) {
    uint32_t *groups = read->scratch->keys;
    size_t count = view_categories_listed(read->menu, groups);
    size_t kept = 0;
    items_category_wish wish;
    for (size_t index = 0; index < count; index++) {
        if (!items_category_wished(read->menu, groups[index], &wish)) continue;
        groups[kept] = groups[index];
        kept++;
    }
    return kept;
}

static void groups_line(rows *builder, uint16_t shape, core_str_t words) {
    rows_begin(builder, shape);
    view_categories_put_user(builder, VIEW_CATEGORIES_PAGE_KEY_WORDS, words);
}

static void groups_named(rows *builder, core_str_t name) {
    char storage[GROUPS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr("New name: "));
    core_buf_put_str(&line, name);
    groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void groups_placed(rows *builder, int32_t order) {
    char storage[GROUPS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr("Place in the till: "));
    core_buf_put_u64(&line, order > 0 ? (uint64_t)order : 0u);
    groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_buf_str(&line));
}

static void groups_asked(rows *builder, const items_category_info *info, const items_category_wish *wish) {
    bool added = info->kind == POS_CHANGE_ADD;
    if (added) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_str_from_cstr("New group"));
    if (!added && (info->mask & POS_CATEGORY_FIELD_NAME) != 0) groups_named(builder, wish->name);
    if ((info->mask & POS_CATEGORY_FIELD_ORDER) != 0) groups_placed(builder, wish->order);
}

static void groups_state(rows *builder, const items_category_info *info) {
    const char *words = info->state == POS_STATE_FAILED ? "Refused by the till" : "Not in the till yet";
    groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, core_str_from_cstr(words));
    if (info->reason.len > 0) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, info->reason);
}

static void groups_row(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    items_category_wish wish;
    if (!items_category_describe(menu, group, &info) || !items_category_wished(menu, group, &wish)) return;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_WAITING);
    view_categories_data_put_link(builder, &info);
    groups_asked(builder, &info, &wish);
    groups_state(builder, &info);
}

static void groups_fill(rows *builder, const void *asked) {
    const view_categories_read *read = asked;
    size_t count = groups_waiting(read);
    size_t first = read->before < count ? read->before : count;
    size_t shown = count - first < read->rows ? count - first : read->rows;
    for (size_t index = first; index < first + shown; index++) groups_row(builder, read->menu, read->scratch->keys[index]);
    rows_rest(builder, VIEW_CATEGORIES_SHAPE_WAITING, count - first - shown);
}

bool view_categories_waiting_collect(const view_categories_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = groups_fill, .subject = read};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !groups_ok(read) || read->rows == 0 || read->rows > ROWS_PAGE_ROWS) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

bool view_categories_waiting_before(const view_categories_read *read, core_str_t after, uint32_t *before) {
    if (before == NULL) return false;
    *before = 0;
    if (!groups_ok(read)) return false;
    size_t count = groups_waiting(read);
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!view_categories_id_is(read->scratch->keys[index], after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}
