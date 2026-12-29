#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

enum { CATEGORIES_READ_ID_BYTES = 16 };

static const rows_field page_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_CATEGORY_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "group"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_CATEGORY_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Category"},
    {.name = "on_sale", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_CATEGORY_KEY_ON_SALE,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale"},
    {.name = "words", .shape = VIEW_CATEGORIES_SHAPE_PAGE_NOTE, .key = VIEW_CATEGORIES_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "end_words", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_PAGE_KEY_END_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
};

static const rows_list page_lists[] = {{.name = "notes", .shape = VIEW_CATEGORIES_SHAPE_PAGE_NOTE, .parent = VIEW_CATEGORIES_SHAPE_PAGE}};

const rows_table view_categories_page_table = {.columns = page_columns,
                                               .lists = page_lists,
                                               .shape = VIEW_CATEGORIES_SHAPE_PAGE,
                                               .column_count = sizeof page_columns / sizeof page_columns[0],
                                               .list_count = sizeof page_lists / sizeof page_lists[0]};

static bool read_ok(const view_categories_read *read) {
    return read != NULL && read->menu != NULL && read->scratch != NULL;
}

static bool read_sells(const items_menu *menu, uint32_t group) {
    items_category_info info;
    return items_category_describe(menu, group, &info) && info.on_sale > 0;
}

static size_t read_ordered(const view_categories_read *read, size_t count) {
    uint32_t *groups = read->scratch->keys;
    size_t sold = 0;
    size_t idle = 0;
    for (size_t index = 0; index < count; index++) {
        uint32_t group = groups[index];
        bool sells = read_sells(read->menu, group);
        groups[sells ? sold : POS_GROUPS_CAP + idle] = group;
        sold += sells ? 1 : 0;
        idle += sells ? 0 : 1;
    }
    if (read->sold_only) return sold;
    for (size_t index = 0; index < idle; index++) groups[sold + index] = groups[POS_GROUPS_CAP + index];
    return count;
}

static size_t read_selected(const view_categories_read *read) {
    size_t count = view_categories_listed(read->menu, read->scratch->keys);
    if (read->group == 0) return read_ordered(read, count);
    for (size_t index = 0; index < count; index++) {
        if (read->scratch->keys[index] != read->group) continue;
        read->scratch->keys[0] = read->group;
        return 1;
    }
    return 0;
}

static const char *read_note(const items_category_info *info) {
    if (items_group_is_local(info->group)) return "Not in the till yet";
    if (info->sync == ITEMS_SYNC_WAITING && (info->mask & POS_CATEGORY_FIELD_NAME) != 0) return "Change not in the till yet";
    return NULL;
}

static void view_categories_read_put_end(rows *builder, const items_category_info *info, const char *note) {
    char storage[32];
    core_buf_t buffer;
    if (note != NULL) {
        rows_text(builder, VIEW_CATEGORIES_PAGE_KEY_END_WORDS, core_str_from_cstr(note));
        return;
    }
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    core_buf_put_u64(&buffer, info->on_sale);
    core_buf_put_str(&buffer, core_str_from_cstr(" on sale"));
    rows_text(builder, VIEW_CATEGORIES_PAGE_KEY_END_WORDS, core_buf_str(&buffer));
}

static void read_row(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    if (!items_category_describe(menu, group, &info)) return;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_PAGE);
    view_categories_data_put_head(builder, &info);
    const char *note = read_note(&info);
    view_categories_read_put_end(builder, &info, note);
    if (note == NULL) return;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_PAGE_NOTE);
    rows_text(builder, VIEW_CATEGORIES_PAGE_KEY_WORDS, core_str_from_cstr(note));
}

static void read_fill(rows *builder, const void *asked) {
    const view_categories_read *read = asked;
    size_t count = read_selected(read);
    size_t first = read->before < count ? read->before : count;
    size_t shown = count - first < read->rows ? count - first : read->rows;
    for (size_t index = first; index < first + shown; index++) read_row(builder, read->menu, read->scratch->keys[index]);
    rows_rest(builder, VIEW_CATEGORIES_SHAPE_PAGE, count - first - shown);
}

bool view_categories_list_collect(const view_categories_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = read_fill, .subject = read};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !read_ok(read) || read->rows == 0 || read->rows > ROWS_PAGE_ROWS) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

bool view_categories_id_is(uint32_t group, core_str_t text) {
    char storage[CATEGORIES_READ_ID_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return false;
    view_categories_data_append_id(&buffer, group);
    return core_str_eq(core_buf_str(&buffer), text);
}

bool view_categories_list_before(const view_categories_read *read, core_str_t after, uint32_t *before) {
    if (before == NULL) return false;
    *before = 0;
    if (!read_ok(read)) return false;
    size_t count = read_selected(read);
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!view_categories_id_is(read->scratch->keys[index], after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}
