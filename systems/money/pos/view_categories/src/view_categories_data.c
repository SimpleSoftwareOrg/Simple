#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/money/pos/view_categories/src/view_categories_glue.h"

enum { VIEW_CATEGORIES_ID_BYTES = 16, VIEW_CATEGORIES_OPEN_BYTES = 24 };

void view_categories_data_append_id(core_buf_t *buffer, uint32_t group) {
    if (!items_group_is_local(group)) {
        core_buf_put_u64(buffer, group);
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr("new-"));
    core_buf_put_u64(buffer, group - POS_GROUP_LOCAL);
}

void view_categories_data_put_id(rows *builder, uint32_t group) {
    char storage[VIEW_CATEGORIES_ID_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    view_categories_data_append_id(&buffer, group);
    rows_text(builder, VIEW_CATEGORIES_CATEGORY_KEY_ID, core_buf_str(&buffer));
}

void view_categories_data_put_open(rows *builder, uint8_t key, uint32_t group) {
    char storage[VIEW_CATEGORIES_OPEN_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("group:"));
    view_categories_data_append_id(&buffer, group);
    rows_text(builder, key, core_buf_str(&buffer));
}

static void view_categories_data_put_name(rows *builder, core_str_t name) {
    if (name.len == 0u) {
        rows_text(builder, VIEW_CATEGORIES_CATEGORY_KEY_NAME, core_str_from_cstr("(no name)"));
        return;
    }
    view_categories_put_user(builder, VIEW_CATEGORIES_CATEGORY_KEY_NAME, name);
}

typedef struct view_categories_state_pair {
    const char *key;
    const char *words;
} view_categories_state_pair;

static const view_categories_state_pair view_categories_sync_pairs[] = {
    [ITEMS_SYNC_ON_POS] = {"in_the_till", "In the till"},
    [ITEMS_SYNC_WAITING] = {"not_yet", "Not in the till yet"},
    [ITEMS_SYNC_FAILED] = {"refused", "Refused by the till"},
};

static const view_categories_state_pair *view_categories_data_sync_pair(uint8_t sync) {
    size_t count = sizeof view_categories_sync_pairs / sizeof view_categories_sync_pairs[0];
    if (sync >= count || view_categories_sync_pairs[sync].key == NULL) return NULL;
    return &view_categories_sync_pairs[sync];
}

static void view_categories_data_put_why(rows *builder, core_str_t reason) {
    if (reason.len == 0u) {
        rows_text(builder, VIEW_CATEGORIES_CATEGORY_KEY_WHY, core_str_from_cstr("no reason given"));
        return;
    }
    view_categories_put_user(builder, VIEW_CATEGORIES_CATEGORY_KEY_WHY, reason);
}

static void view_categories_data_put_sync(rows *builder, const items_category_info *info) {
    const view_categories_state_pair *pair = view_categories_data_sync_pair(info->sync);
    if (pair != NULL) {
        rows_text(builder, VIEW_CATEGORIES_CATEGORY_KEY_SYNC, core_str_from_cstr(pair->key));
        rows_text(builder, VIEW_CATEGORIES_CATEGORY_KEY_SYNC_WORDS, core_str_from_cstr(pair->words));
    }
    if (info->sync == ITEMS_SYNC_FAILED) view_categories_data_put_why(builder, info->reason);
}

static void view_categories_data_put_link(rows *builder, const items_category_info *info) {
    view_categories_data_put_id(builder, info->group);
    view_categories_data_put_open(builder, VIEW_CATEGORIES_CATEGORY_KEY_OPEN, info->group);
    view_categories_data_put_name(builder, info->name);
}

static void view_categories_data_put_head(rows *builder, const items_category_info *info) {
    view_categories_data_put_link(builder, info);
    rows_unsigned(builder, VIEW_CATEGORIES_CATEGORY_KEY_ON_SALE, info->on_sale);
}

static void view_categories_data_put_category(rows *builder, const items_category_info *info) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_CATEGORY);
    view_categories_data_put_head(builder, info);
    rows_unsigned(builder, VIEW_CATEGORIES_CATEGORY_KEY_RETIRED, info->retired);
    if (info->order_known) rows_signed(builder, VIEW_CATEGORIES_CATEGORY_KEY_ORDER, info->order);
    view_categories_data_put_sync(builder, info);
}

void view_categories_data_list(rows *builder, const void *subject) {
    const view_categories_subject *held = subject;
    size_t count = view_categories_listed(held->menu, held->scratch->keys);
    items_category_info info;
    for (size_t index = 0; index < count; index++) {
        if (!items_category_describe(held->menu, held->scratch->keys[index], &info)) continue;
        view_categories_data_put_category(builder, &info);
    }
}
