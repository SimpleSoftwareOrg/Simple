#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"

enum {
    PRODUCT_WORD_BYTES = sizeof "product:" - 1,
    VIEW_PRODUCTS_DATA_GROUPS_BUF_BYTES = POS_ITEM_GROUPS * POS_NAME_BYTES + (POS_ITEM_GROUPS - 1) * 2 + 1
};

void view_products_data_format_id(core_buf_t *buffer, uint32_t pos_id, uint32_t key) {
    if (pos_id != 0u) {
        core_buf_put_u64(buffer, pos_id);
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr("new-"));
    core_buf_put_u64(buffer, key);
}

void view_products_data_format_group_id(core_buf_t *buffer, uint32_t group) {
    if (!items_group_is_local(group)) {
        core_buf_put_u64(buffer, group);
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr("new-"));
    core_buf_put_u64(buffer, group - POS_GROUP_LOCAL);
}

void view_products_data_put_id_open(rows *builder, uint32_t pos_id, uint32_t key) {
    char storage[32];
    core_buf_t buffer;
    core_str_t open_text;
    core_str_t id_text;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("product:"));
    view_products_data_format_id(&buffer, pos_id, key);
    open_text = core_buf_str(&buffer);
    id_text = (core_str_t){.ptr = open_text.ptr + PRODUCT_WORD_BYTES, .len = open_text.len - PRODUCT_WORD_BYTES};
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_ID, id_text);
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_OPEN, open_text);
}

static void view_products_data_put_id_and_open(rows *builder, core_buf_t *buffer, const items_view *shown) {
    core_str_t open_text;
    core_str_t id_text;
    core_buf_truncate(buffer, 0);
    core_buf_put_str(buffer, core_str_from_cstr("product:"));
    view_products_data_format_id(buffer, shown->pos_id, shown->key);
    open_text = core_buf_str(buffer);
    id_text = (core_str_t){.ptr = open_text.ptr + PRODUCT_WORD_BYTES, .len = open_text.len - PRODUCT_WORD_BYTES};
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_ID, id_text);
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_OPEN, open_text);
}

static void view_products_data_put_name(rows *builder, const items_view *shown) {
    if (shown->name.len == 0u) {
        rows_text(builder, VIEW_PRODUCTS_DATA_KEY_NAME, core_str_from_cstr("(no name)"));
        return;
    }
    view_products_put_user(builder, VIEW_PRODUCTS_DATA_KEY_NAME, shown->name);
}

void view_products_data_append_group(core_buf_t *buffer, const items_menu *menu, uint32_t group) {
    core_str_t name = items_group_name(menu, group);
    if (name.len != 0u) {
        core_buf_put_str(buffer, name);
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr("group "));
    view_products_data_format_group_id(buffer, group);
}

static uint8_t view_products_data_group_count(const items_view *shown) {
    if (shown->n_groups < POS_ITEM_GROUPS) return shown->n_groups;
    return POS_ITEM_GROUPS;
}

static void view_products_data_put_groups(rows *builder, core_buf_t *buffer, const items_menu *menu,
                                          const items_view *shown) {
    uint8_t count = view_products_data_group_count(shown);
    core_buf_truncate(buffer, 0);
    if (count == 0u) {
        core_buf_put_str(buffer, core_str_from_cstr("no category"));
    }
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0u) core_buf_put_str(buffer, core_str_from_cstr(", "));
        view_products_data_append_group(buffer, menu, shown->groups[index]);
    }
    view_products_put_user(builder, VIEW_PRODUCTS_DATA_KEY_GROUPS, core_buf_str(buffer));
}

static void view_products_data_put_group_id(rows *builder, core_buf_t *buffer, const items_view *shown) {
    if (view_products_data_group_count(shown) == 0u) return;
    core_buf_truncate(buffer, 0);
    view_products_data_format_group_id(buffer, shown->groups[0]);
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_GROUP_ID, core_buf_str(buffer));
}

typedef struct view_products_state_pair {
    const char *key;
    const char *words;
} view_products_state_pair;

static const view_products_state_pair view_products_sale_pairs[] = {
    [ITEMS_SALE_ON] = {"on_sale", "On sale"},
    [ITEMS_SALE_RETIRED] = {"not_on_sale", "Not on sale now"},
    [ITEMS_SALE_DELETED] = {"deleted", "Deleted at the till"},
    [ITEMS_SALE_GONE] = {"gone", "Gone from the till"},
};

static const view_products_state_pair view_products_sync_pairs[] = {
    [VIEW_PRODUCTS_SYNC_IN_THE_TILL] = {"in_the_till", "In the till"},
    [VIEW_PRODUCTS_SYNC_NOT_YET] = {"not_yet", "Not in the till yet"},
    [VIEW_PRODUCTS_SYNC_REFUSED] = {"refused", "Refused by the till"},
    [VIEW_PRODUCTS_SYNC_WAITS_FOR_CATEGORY] = {"waits_for_category", "Waiting for its category"},
    [VIEW_PRODUCTS_SYNC_CATEGORY_REFUSED] = {"category_refused", "Its category was refused"},
};

static const view_products_state_pair *view_products_data_sale_pair(uint8_t sale) {
    size_t count = sizeof view_products_sale_pairs / sizeof view_products_sale_pairs[0];
    if (sale >= count || view_products_sale_pairs[sale].key == NULL) {
        return &view_products_sale_pairs[ITEMS_SALE_ON];
    }
    return &view_products_sale_pairs[sale];
}

static const view_products_state_pair *view_products_data_sync_pair(uint8_t state) {
    size_t count = sizeof view_products_sync_pairs / sizeof view_products_sync_pairs[0];
    if (state >= count || view_products_sync_pairs[state].key == NULL) return NULL;
    return &view_products_sync_pairs[state];
}

static uint8_t view_products_data_sync_code(uint8_t sync) {
    if (sync == ITEMS_SYNC_ON_POS) return VIEW_PRODUCTS_SYNC_IN_THE_TILL;
    if (sync == ITEMS_SYNC_WAITING) return VIEW_PRODUCTS_SYNC_NOT_YET;
    if (sync == ITEMS_SYNC_FAILED) return VIEW_PRODUCTS_SYNC_REFUSED;
    return VIEW_PRODUCTS_SYNC_NONE;
}

void view_products_data_put_sync_pair(rows *builder, uint8_t sync_key, uint8_t words_key, uint8_t state) {
    const view_products_state_pair *pair = view_products_data_sync_pair(state);
    if (pair == NULL) return;
    rows_text(builder, sync_key, core_str_from_cstr(pair->key));
    rows_text(builder, words_key, core_str_from_cstr(pair->words));
}

void view_products_data_put_sync(rows *builder, const items_view *shown) {
    uint8_t state = view_products_data_sync_code(shown->sync);
    if (state == VIEW_PRODUCTS_SYNC_NONE) return;
    view_products_data_put_sync_pair(builder, VIEW_PRODUCTS_DATA_KEY_SYNC, VIEW_PRODUCTS_DATA_KEY_SYNC_WORDS, state);
    if (shown->sync != ITEMS_SYNC_FAILED) return;
    if (shown->reason.len == 0u) {
        rows_text(builder, VIEW_PRODUCTS_DATA_KEY_WHY, core_str_from_cstr("no reason given"));
        return;
    }
    view_products_put_user(builder, VIEW_PRODUCTS_DATA_KEY_WHY, shown->reason);
}

void view_products_data_put_product_base(rows *builder, const items_menu *menu, const items_view *shown) {
    char storage[VIEW_PRODUCTS_DATA_GROUPS_BUF_BYTES];
    core_buf_t buffer;
    const view_products_state_pair *sale_pair = view_products_data_sale_pair(shown->sale);
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    view_products_data_put_id_and_open(builder, &buffer, shown);
    view_products_data_put_name(builder, shown);
    rows_cents(builder, VIEW_PRODUCTS_DATA_KEY_PRICE, shown->price_cents);
    view_products_data_put_groups(builder, &buffer, menu, shown);
    view_products_data_put_group_id(builder, &buffer, shown);
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_SALE, core_str_from_cstr(sale_pair->key));
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_SALE_WORDS, core_str_from_cstr(sale_pair->words));
}

static void view_products_data_product_row(rows *builder, const items_menu *menu, uint32_t key) {
    items_view shown;
    if (!items_item_view(menu, key, &shown)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_PRODUCT);
    view_products_data_put_product_base(builder, menu, &shown);
    view_products_data_put_sync(builder, &shown);
}

void view_products_data_list(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    const pos_answered_products *answered = held->answered;
    items_query query = {.group = answered->group, .include_retired = answered->include_retired != 0u, .search = held->text};
    size_t count = items_list(held->menu, &query, held->scratch->keys, POS_ITEMS_CAP);
    for (size_t index = answered->offset; index < count; index++) {
        view_products_data_product_row(builder, held->menu, held->scratch->keys[index]);
    }
}
