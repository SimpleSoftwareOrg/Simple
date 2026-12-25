#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"

enum {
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
    id_text = (core_str_t){.ptr = open_text.ptr + 8u, .len = open_text.len - 8u};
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
    id_text = (core_str_t){.ptr = open_text.ptr + 8u, .len = open_text.len - 8u};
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

static const char *view_products_data_sale_word(uint8_t sale) {
    if (sale == ITEMS_SALE_RETIRED) return "not on sale now";
    if (sale == ITEMS_SALE_DELETED) return "deleted at the till";
    if (sale == ITEMS_SALE_GONE) return "gone from the till";
    return "on sale";
}

static const char *view_products_data_sync_word(uint8_t sync) {
    if (sync == ITEMS_SYNC_ON_POS) return "in the till";
    if (sync == ITEMS_SYNC_WAITING) return "not in the till yet";
    if (sync == ITEMS_SYNC_FAILED) return "refused by the till";
    return NULL;
}

void view_products_data_put_sync(rows *builder, const items_view *shown) {
    const char *sync_word = view_products_data_sync_word(shown->sync);
    if (sync_word == NULL) return;
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_SYNC, core_str_from_cstr(sync_word));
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
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    view_products_data_put_id_and_open(builder, &buffer, shown);
    view_products_data_put_name(builder, shown);
    rows_cents(builder, VIEW_PRODUCTS_DATA_KEY_PRICE, shown->price_cents);
    view_products_data_put_groups(builder, &buffer, menu, shown);
    view_products_data_put_group_id(builder, &buffer, shown);
    rows_text(builder, VIEW_PRODUCTS_DATA_KEY_SALE, core_str_from_cstr(view_products_data_sale_word(shown->sale)));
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
