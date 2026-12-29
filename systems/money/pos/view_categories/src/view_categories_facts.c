#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static void facts_word(rows *builder, uint8_t key, const char *word) {
    rows_text(builder, key, core_str_from_cstr(word));
}

static void facts_name(rows *builder, uint8_t key, core_str_t name) {
    if (name.len > 0u) view_categories_put_user(builder, key, name);
}

static void facts_said(rows *builder, items_said said) {
    facts_name(builder, VIEW_CATEGORIES_FACT_TILL_WORDS, said.till);
    if (said.till.len > 0u) rows_unsigned_data(builder, VIEW_CATEGORIES_FACT_TILL_WORDS_CUT, said.cut);
    facts_name(builder, VIEW_CATEGORIES_FACT_SERVER_WORDS, said.own);
}

static const char *facts_waits(const items_category_info *info) {
    if (items_group_is_local(info->group)) return "new";
    bool named = info->sync == ITEMS_SYNC_WAITING && (info->mask & POS_CATEGORY_FIELD_NAME) != 0;
    return named ? "change" : "none";
}

static const char *facts_state(uint8_t state) {
    if (state == POS_STATE_WAITING) return "waiting";
    return state == POS_STATE_FAILED ? "refused" : "unclear";
}

void view_categories_facts_group(rows *builder, const items_category_info *info) {
    view_categories_data_put_id(builder, info->group);
    view_categories_data_put_open(builder, VIEW_CATEGORIES_FACT_TO_GROUP, info->group);
    facts_name(builder, VIEW_CATEGORIES_FACT_NAME, info->name);
    rows_unsigned(builder, VIEW_CATEGORIES_FACT_ON_SALE_COUNT, info->on_sale);
    facts_word(builder, VIEW_CATEGORIES_FACT_WAITS, facts_waits(info));
}

void view_categories_facts_waiting(rows *builder, const items_category_info *info, const items_category_wish *wish, const core_str_t *old_name) {
    bool added = info->kind == POS_CHANGE_ADD;
    view_categories_data_put_id(builder, info->group);
    view_categories_data_put_open(builder, VIEW_CATEGORIES_FACT_TO_GROUP, info->group);
    facts_name(builder, VIEW_CATEGORIES_FACT_NAME, info->name);
    facts_word(builder, VIEW_CATEGORIES_FACT_KIND, added ? "new" : "change");
    facts_word(builder, VIEW_CATEGORIES_FACT_STATE, facts_state(info->state));
    facts_said(builder, items_said_of(info->state, info->reason));
    if (!added && (info->mask & POS_CATEGORY_FIELD_NAME) != 0) facts_name(builder, VIEW_CATEGORIES_FACT_NEW_NAME, wish->name);
    if (old_name != NULL) facts_name(builder, VIEW_CATEGORIES_FACT_OLD_NAME, *old_name);
    rows_unsigned(builder, VIEW_CATEGORIES_FACT_IN_TILL, old_name != NULL);
    if ((info->mask & POS_CATEGORY_FIELD_ORDER) == 0) return;
    rows_unsigned(builder, VIEW_CATEGORIES_FACT_NEW_PLACE_NUMBER, wish->order > 0 ? (uint64_t)wish->order : 0u);
}
