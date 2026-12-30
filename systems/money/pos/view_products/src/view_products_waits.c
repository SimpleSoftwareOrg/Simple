#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static const rows_field waits_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING,
     .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "The number of the product"},
    {.name = "to_product", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_OPEN, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product", .fact = "The page of the product"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_PAGE_KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Name", .fact = "Its name; not known when it has none"},
    {.name = "kind", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_KIND, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Kind", .states = "new change",
     .fact = "Whether the product itself is new, or something about it was changed"},
    {.name = "state", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_STATE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "State", .states = "waiting refused unclear group_waits group_refused",
     .fact = "What became of the change at the till; the group states mean that its new group is not there yet"},
    {.name = "till_words", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_TILL_WORDS, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Answer of the till", .fact = "What the till answered; not known when it said nothing"},
    {.name = "till_words_cut", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_TILL_WORDS_CUT,
     .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Answer cut", .fact = "Whether the till said more than is kept; not known when it said nothing"},
    {.name = "server_words", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_SERVER_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "What went wrong", .fact = "What this server found out itself, in its own words; not known when it is nothing"},
    {.name = "in_till", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_IN_TILL, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "In the till", .fact = "Whether the till has the product already"},
    {.name = "new_name", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_NEW_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "New name", .fact = "The name asked for; not known when no other name was asked for"},
    {.name = "old_name", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_OLD_NAME, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Name in the till", .fact = "The name the till has now; not known when it has none"},
    {.name = "group_asked", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_GROUP_ASKED, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Group asked for", .fact = "Whether a group was asked for"},
    {.name = "new_group", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_NEW_GROUP, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "New group", .fact = "The name of the group asked for; not known when it has none"},
    {.name = "new_group_number", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_NEW_GROUP_NUMBER,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Number of the new group",
     .fact = "The number the till gave that group; not known while the till does not have it"},
    {.name = "old_group", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_OLD_GROUP, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Group in the till", .fact = "The name of the first group it stands in now; not known when that has none"},
    {.name = "old_group_number", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_OLD_GROUP_NUMBER,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Number of the old group", .fact = "The number of the first group it stands in now"},
    {.name = "old_groups_count", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_OLD_GROUPS_COUNT,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Groups in the till", .fact = "In how many groups it stands in the till"},
    {.name = "new_price_cents", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_NEW_PRICE, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "New price", .fact = "The price asked for; not known when no price was asked for"},
    {.name = "old_price_cents", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_OLD_PRICE, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Price in the till", .fact = "The price the till has now; not known when the till does not have the product"},
    {.name = "new_sale", .shape = VIEW_PRODUCTS_SHAPE_WAITING, .key = VIEW_PRODUCTS_FACT_NEW_SALE, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS,
     .class = ROWS_CLASS_OPEN, .label = "Sale asked for", .states = "on off",
     .fact = "Whether it was asked to be put on sale or taken off; not known when neither was"},
};

const rows_table view_products_waiting_table = {.columns = waits_columns,
                                                .shape = VIEW_PRODUCTS_SHAPE_WAITING,
                                                .column_count = sizeof waits_columns / sizeof waits_columns[0]};

static void waits_word(rows *builder, uint8_t key, const char *word) {
    rows_text(builder, key, core_str_from_cstr(word));
}

static void waits_text(rows *builder, uint8_t key, core_str_t text) {
    if (text.len > 0u) view_products_put_user(builder, key, text);
}

static void waits_said(rows *builder, items_said said) {
    waits_text(builder, VIEW_PRODUCTS_FACT_TILL_WORDS, said.till);
    if (said.till.len > 0u) rows_unsigned_data(builder, VIEW_PRODUCTS_FACT_TILL_WORDS_CUT, said.cut);
    waits_text(builder, VIEW_PRODUCTS_FACT_SERVER_WORDS, said.own);
}

static core_str_t waits_state(rows *builder, const items_menu *menu, const items_change_info *change) {
    items_category_info category;
    const char *state = change->state == POS_STATE_WAITING ? "waiting" : "unclear";
    core_str_t answer = {NULL, 0};
    if (change->state == POS_STATE_FAILED) {
        state = "refused";
        answer = change->reason;
    } else if (change->state == POS_STATE_WAITING && view_products_waits_for_category(change)) {
        bool refused = items_category_describe(menu, change->group, &category) && category.state == POS_STATE_FAILED;
        state = refused ? "group_refused" : "group_waits";
        if (refused) answer = category.reason;
    }
    waits_word(builder, VIEW_PRODUCTS_FACT_STATE, state);
    return answer;
}

static void waits_new_group(rows *builder, const items_menu *menu, uint32_t group) {
    rows_unsigned(builder, VIEW_PRODUCTS_FACT_GROUP_ASKED, 1);
    waits_text(builder, VIEW_PRODUCTS_FACT_NEW_GROUP, items_group_name(menu, group));
    if (!items_group_is_local(group)) rows_unsigned(builder, VIEW_PRODUCTS_FACT_NEW_GROUP_NUMBER, group);
}

static void waits_asked(rows *builder, const items_menu *menu, const items_change_info *change) {
    bool added = change->kind == POS_CHANGE_ADD;
    if (!added && (change->mask & POS_FIELD_NAME) != 0u) waits_text(builder, VIEW_PRODUCTS_FACT_NEW_NAME, change->name);
    if (added || (change->mask & POS_FIELD_GROUP) != 0u) waits_new_group(builder, menu, change->group);
    else rows_unsigned(builder, VIEW_PRODUCTS_FACT_GROUP_ASKED, 0);
    if (added || (change->mask & POS_FIELD_PRICE) != 0u) rows_cents(builder, VIEW_PRODUCTS_FACT_NEW_PRICE, change->price_cents);
    if (added ? change->forbid != 0u : (change->mask & POS_FIELD_SALES) != 0u) {
        waits_word(builder, VIEW_PRODUCTS_FACT_NEW_SALE, change->forbid != 0u ? "off" : "on");
    }
}

static void waits_old(rows *builder, const items_menu *menu, const items_view *till) {
    core_str_t name;
    waits_text(builder, VIEW_PRODUCTS_FACT_OLD_NAME, till->name);
    if (till->n_groups > 0u && items_till_group_name(menu, till->groups[0], &name)) waits_text(builder, VIEW_PRODUCTS_FACT_OLD_GROUP, name);
    if (till->n_groups > 0u) rows_unsigned(builder, VIEW_PRODUCTS_FACT_OLD_GROUP_NUMBER, till->groups[0]);
    rows_unsigned(builder, VIEW_PRODUCTS_FACT_OLD_GROUPS_COUNT, till->n_groups);
    rows_cents(builder, VIEW_PRODUCTS_FACT_OLD_PRICE, till->price_cents);
}

void view_products_waits_row(rows *builder, const items_menu *menu, uint32_t change_id) {
    items_change_info change;
    items_view till;
    if (!items_change_get(menu, change_id, &change)) return;
    bool in_till = change.kind != POS_CHANGE_ADD && items_till_item(menu, change.key, &till);
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_WAITING);
    view_products_data_put_id_open(builder, change.pos_id, change.key);
    waits_text(builder, VIEW_PRODUCTS_PAGE_KEY_NAME, view_products_data_change_name(menu, &change));
    waits_word(builder, VIEW_PRODUCTS_FACT_KIND, change.kind == POS_CHANGE_ADD ? "new" : "change");
    waits_said(builder, items_said_of(POS_STATE_FAILED, waits_state(builder, menu, &change)));
    rows_unsigned(builder, VIEW_PRODUCTS_FACT_IN_TILL, in_till);
    waits_asked(builder, menu, &change);
    if (in_till) waits_old(builder, menu, &till);
}
