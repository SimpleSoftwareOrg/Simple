#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

enum { CATEGORIES_READ_ID_BYTES = 16 };

static const rows_field page_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number",
     .fact = "The number of the group"},
    {.name = "to_group", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_FACT_TO_GROUP, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "group", .fact = "The page of the group"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_FACT_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Group", .fact = "Its name; not known when it has none"},
    {.name = "on_sale_count", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_FACT_ON_SALE_COUNT,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "On sale", .fact = "How many products of the group are on sale"},
    {.name = "waits", .shape = VIEW_CATEGORIES_SHAPE_PAGE, .key = VIEW_CATEGORIES_FACT_WAITS, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Waits",
     .states = "none new change", .fact = "What the till does not have yet: nothing, the whole group, or a new name"},
};

const rows_table view_categories_page_table = {.columns = page_columns,
                                               .shape = VIEW_CATEGORIES_SHAPE_PAGE,
                                               .column_count = sizeof page_columns / sizeof page_columns[0]};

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

static void read_row(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    if (!items_category_describe(menu, group, &info)) return;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_PAGE);
    view_categories_facts_group(builder, &info);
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
