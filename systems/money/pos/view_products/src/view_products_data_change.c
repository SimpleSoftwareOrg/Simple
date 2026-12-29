#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"

enum {
    VIEW_PRODUCTS_ASKED_BUF_BYTES = 257
};

_Static_assert(VIEW_PRODUCTS_CHANGE_KEY_ID == VIEW_PRODUCTS_DATA_KEY_ID, "id key matches");
_Static_assert(VIEW_PRODUCTS_CHANGE_KEY_OPEN == VIEW_PRODUCTS_DATA_KEY_OPEN, "open key matches");

typedef struct view_products_sync_keys {
    uint8_t sync_key;
    uint8_t sync_words_key;
    uint8_t why_key;
} view_products_sync_keys;

static void view_products_data_put_why(rows *builder, uint8_t key, core_str_t reason) {
    if (reason.len == 0u) {
        rows_text(builder, key, core_str_from_cstr("no reason given"));
        return;
    }
    view_products_put_user(builder, key, reason);
}

static void view_products_data_put_category_sync(rows *builder, const items_menu *menu, uint32_t group,
                                                 view_products_sync_keys keys) {
    items_category_info category;
    bool failed = items_category_describe(menu, group, &category) && category.state == POS_STATE_FAILED;
    if (!failed) {
        view_products_data_put_sync_pair(builder, keys.sync_key, keys.sync_words_key, VIEW_PRODUCTS_SYNC_WAITS_FOR_CATEGORY);
        return;
    }
    view_products_data_put_sync_pair(builder, keys.sync_key, keys.sync_words_key, VIEW_PRODUCTS_SYNC_CATEGORY_REFUSED);
    view_products_data_put_why(builder, keys.why_key, category.reason);
}

static void view_products_data_put_change_sync(rows *builder, const items_menu *menu, const items_change_info *change,
                                               view_products_sync_keys keys) {
    if (change->state == POS_STATE_FAILED) {
        view_products_data_put_sync_pair(builder, keys.sync_key, keys.sync_words_key, VIEW_PRODUCTS_SYNC_REFUSED);
        view_products_data_put_why(builder, keys.why_key, change->reason);
        return;
    }
    if (view_products_waits_for_category(change)) {
        view_products_data_put_category_sync(builder, menu, change->group, keys);
        return;
    }
    view_products_data_put_sync_pair(builder, keys.sync_key, keys.sync_words_key, VIEW_PRODUCTS_SYNC_NOT_YET);
}

static void view_products_data_put_asked(rows *builder, uint8_t key, const items_menu *menu,
                                         const items_change_info *change) {
    char storage[VIEW_PRODUCTS_ASKED_BUF_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    if (view_products_asked_words(menu, change, &buffer) == 0u) return;
    view_products_put_user(builder, key, core_buf_str(&buffer));
}

static const char *view_products_data_kind_word(const items_change_info *change) {
    if (change->kind == POS_CHANGE_ADD) return "new product";
    if (change->mask == POS_FIELD_SALES) {
        return change->forbid != 0u ? "take off sale" : "put back on sale";
    }
    return "change";
}

core_str_t view_products_data_change_name(const items_menu *menu, const items_change_info *change) {
    items_view shown;
    if (items_item_view(menu, change->key, &shown) && shown.name.len > 0u) return shown.name;
    return change->name;
}

static void view_products_data_put_change_name(rows *builder, const items_menu *menu, const items_change_info *change) {
    core_str_t name = view_products_data_change_name(menu, change);
    if (name.len == 0u) {
        rows_text(builder, VIEW_PRODUCTS_CHANGE_KEY_NAME, core_str_from_cstr("(no name)"));
        return;
    }
    view_products_put_user(builder, VIEW_PRODUCTS_CHANGE_KEY_NAME, name);
}

static void view_products_data_change_row(rows *builder, const items_menu *menu, uint32_t change_id) {
    items_change_info change;
    view_products_sync_keys keys = {
        .sync_key = VIEW_PRODUCTS_CHANGE_KEY_SYNC,
        .sync_words_key = VIEW_PRODUCTS_CHANGE_KEY_SYNC_WORDS,
        .why_key = VIEW_PRODUCTS_CHANGE_KEY_WHY,
    };
    if (!items_change_get(menu, change_id, &change)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_CHANGE);
    view_products_data_put_id_open(builder, change.pos_id, change.key);
    view_products_data_put_change_name(builder, menu, &change);
    rows_text(builder, VIEW_PRODUCTS_CHANGE_KEY_KIND, core_str_from_cstr(view_products_data_kind_word(&change)));
    view_products_data_put_asked(builder, VIEW_PRODUCTS_CHANGE_KEY_ASKED, menu, &change);
    view_products_data_put_change_sync(builder, menu, &change, keys);
}

static size_t view_products_data_put_changes(rows *builder, const view_products_range *range) {
    size_t first = range->before < range->count ? range->before : range->count;
    size_t shown = range->count - first < range->rows ? range->count - first : range->rows;
    for (size_t index = first; index < first + shown; index++) view_products_data_change_row(builder, range->menu, range->ids[index]);
    return range->count - first - shown;
}

void view_products_data_changes(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    view_products_range range = {.menu = held->menu, .ids = held->scratch->keys, .before = held->answered->offset, .rows = POS_CHANGES_CAP};
    range.count = items_changes(held->menu, held->scratch->keys, POS_CHANGES_CAP);
    (void)view_products_data_put_changes(builder, &range);
}

__attribute__((noinline)) static bool view_products_data_put_asked_change(rows *builder, const view_products_subject *held) {
    items_change_info change;
    view_products_sync_keys keys = {
        .sync_key = VIEW_PRODUCTS_DATA_KEY_SYNC,
        .sync_words_key = VIEW_PRODUCTS_DATA_KEY_SYNC_WORDS,
        .why_key = VIEW_PRODUCTS_DATA_KEY_WHY,
    };
    if (!items_change_of(held->menu, held->answered->key, &change)) return false;
    view_products_data_put_change_sync(builder, held->menu, &change, keys);
    view_products_data_put_asked(builder, VIEW_PRODUCTS_DATA_KEY_ASKED, held->menu, &change);
    return true;
}

void view_products_data_one(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    items_view shown;
    if (!items_item_view(held->menu, held->answered->key, &shown)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_ONE);
    view_products_data_put_product_base(builder, held->menu, &shown);
    if (view_products_data_put_asked_change(builder, held)) return;
    view_products_data_put_sync(builder, &shown);
}
