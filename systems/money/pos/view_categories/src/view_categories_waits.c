#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static const rows_field groups_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number",
     .fact = "The number of the group"},
    {.name = "to_group", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_TO_GROUP, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "group", .fact = "The page of the group"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Group", .fact = "Its name; not known when it has none"},
    {.name = "kind", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_KIND, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Kind", .states = "new change", .fact = "Whether the group itself is new, or something about it was changed"},
    {.name = "state", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_STATE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "State",
     .states = "waiting refused unclear", .fact = "Whether the change waits for the till, was refused by it, or has a state nobody knows"},
    {.name = "till_words", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_TILL_WORDS, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Answer of the till", .fact = "What the till answered; not known when it said nothing"},
    {.name = "till_words_cut", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_TILL_WORDS_CUT,
     .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Answer cut", .fact = "Whether the till said more than is kept; not known when it said nothing"},
    {.name = "server_words", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_SERVER_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "What went wrong", .fact = "What this server found out itself, in its own words; not known when it is nothing"},
    {.name = "new_name", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_NEW_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "New name", .fact = "The name asked for; not known when no other name was asked for"},
    {.name = "old_name", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_OLD_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Name in the till", .fact = "The name the till has now; not known when it has none"},
    {.name = "in_till", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_IN_TILL, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "In the till", .fact = "Whether the till has the group already"},
    {.name = "new_place_number", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_FACT_NEW_PLACE_NUMBER,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "New place", .fact = "The place in the till asked for; not known when no other place was asked for"},
};

const rows_table view_categories_waiting_table = {.columns = groups_columns,
                                                  .shape = VIEW_CATEGORIES_SHAPE_WAITING,
                                                  .column_count = sizeof groups_columns / sizeof groups_columns[0]};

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

static void groups_row(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    items_category_wish wish;
    core_str_t old_name;
    const core_str_t *old = NULL;
    if (!items_category_describe(menu, group, &info) || !items_category_wished(menu, group, &wish)) return;
    if (info.kind != POS_CHANGE_ADD && items_till_group_name(menu, group, &old_name)) old = &old_name;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_WAITING);
    view_categories_facts_waiting(builder, &info, &wish, old);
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
