#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"

enum {
    VIEW_PRODUCTS_READ_ID_BYTES = 32
};

static bool view_products_read_ok(const view_products_read *read) {
    return read != NULL && read->menu != NULL && read->scratch != NULL;
}

static bool view_products_id_matches(uint32_t pos_id, uint32_t key, core_str_t after) {
    char storage[VIEW_PRODUCTS_READ_ID_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return false;
    view_products_data_format_id(&buffer, pos_id, key);
    return core_str_eq(core_buf_str(&buffer), after);
}

static size_t view_products_list_keys(const view_products_read *read) {
    items_query query = {.group = read->group, .include_retired = false, .search = {NULL, 0}};
    return items_list(read->menu, &query, read->scratch->keys, POS_ITEMS_CAP);
}

static void view_products_fill_list_read(rows *builder, const void *asked) {
    const view_products_read *read = asked;
    size_t count = view_products_list_keys(read);
    size_t first = read->before < count ? read->before : count;
    size_t shown = count - first < read->rows ? count - first : read->rows;
    for (size_t index = first; index < first + shown; index++) view_products_page_row(builder, read, read->scratch->keys[index]);
    rows_rest(builder, VIEW_PRODUCTS_SHAPE_PAGE, count - first - shown);
}

static void view_products_fill_changes_read(rows *builder, const void *asked) {
    const view_products_read *read = asked;
    size_t count = items_changes(read->menu, read->scratch->keys, POS_CHANGES_CAP);
    size_t first = read->before < count ? read->before : count;
    size_t shown = count - first < read->rows ? count - first : read->rows;
    for (size_t index = first; index < first + shown; index++) view_products_waits_row(builder, read->menu, read->scratch->keys[index]);
    rows_rest(builder, VIEW_PRODUCTS_SHAPE_WAITING, count - first - shown);
}

static void view_products_fill_one_read(rows *builder, const void *asked) {
    const view_products_read *read = asked;
    view_products_page_row(builder, read, read->product);
}

bool view_products_list_collect(const view_products_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_products_fill_list_read, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (bytes == NULL || place == NULL || !view_products_read_ok(read)) return false;
    if (read->rows == 0u || read->rows > ROWS_PAGE_ROWS) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

bool view_products_list_before(const view_products_read *read, core_str_t after, uint32_t *before) {
    items_view shown;
    size_t total;
    if (before == NULL) return false;
    *before = 0;
    if (!view_products_read_ok(read)) return false;
    total = view_products_list_keys(read);
    if (total > UINT32_MAX) total = UINT32_MAX;
    for (uint32_t index = 0; index + 1u < total; index++) {
        if (!items_item_view(read->menu, read->scratch->keys[index], &shown)) continue;
        if (!view_products_id_matches(shown.pos_id, shown.key, after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}

bool view_products_changes_collect(const view_products_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_products_fill_changes_read, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (bytes == NULL || place == NULL || !view_products_read_ok(read)) return false;
    if (!read->owner || read->rows == 0u || read->rows > ROWS_PAGE_ROWS) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

bool view_products_changes_before(const view_products_read *read, core_str_t after, uint32_t *before) {
    items_change_info change;
    size_t total;
    if (before == NULL) return false;
    *before = 0;
    if (!view_products_read_ok(read) || !read->owner) return false;
    total = items_changes(read->menu, read->scratch->keys, POS_CHANGES_CAP);
    if (total > UINT32_MAX) total = UINT32_MAX;
    for (uint32_t index = 0; index + 1u < total; index++) {
        if (!items_change_get(read->menu, read->scratch->keys[index], &change)) continue;
        if (!view_products_id_matches(change.pos_id, change.key, after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}

bool view_products_one_collect(const view_products_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = view_products_fill_one_read, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (bytes == NULL || place == NULL || !view_products_read_ok(read)) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

static bool view_products_parse_u32(core_str_t text, uint32_t limit, uint32_t *number) {
    uint32_t value = 0;
    if (text.ptr == NULL || text.len == 0u || text.ptr[0] == '0') return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint32_t digit;
        if (byte < '0' || byte > '9') return false;
        digit = (uint32_t)(byte - '0');
        if (digit > limit || value > (limit - digit) / 10u) return false;
        value = value * 10u + digit;
    }
    *number = value;
    return true;
}

typedef struct view_products_parsed_id {
    uint32_t number;
    bool local;
    uint8_t reserved[3];
} view_products_parsed_id;

static bool view_products_parse_id(core_str_t text, uint32_t plain_limit, uint32_t local_limit,
                                   view_products_parsed_id *parsed) {
    bool local = text.ptr != NULL && text.len >= 4u && memcmp(text.ptr, "new-", 4u) == 0;
    core_str_t rest = local ? (core_str_t){text.ptr + 4u, text.len - 4u} : text;
    if (!view_products_parse_u32(rest, local ? local_limit : plain_limit, &parsed->number)) return false;
    parsed->local = local;
    return true;
}

bool view_products_group_from_text(core_str_t text, uint32_t *group) {
    view_products_parsed_id parsed = {0};
    if (group == NULL) return false;
    *group = 0;
    if (!view_products_parse_id(text, POS_GROUP_LOCAL - 1u, UINT32_MAX - POS_GROUP_LOCAL, &parsed)) {
        return false;
    }
    *group = parsed.local ? POS_GROUP_LOCAL + parsed.number : parsed.number;
    return true;
}

bool view_products_product_from_text(const items_menu *menu, core_str_t text, uint32_t *product) {
    view_products_parsed_id parsed = {0};
    uint32_t key = 0;
    items_view shown;
    if (product == NULL) return false;
    *product = 0;
    if (menu == NULL || !view_products_parse_id(text, UINT32_MAX, UINT32_MAX, &parsed)) return false;
    if (parsed.local) {
        if (!items_item_view(menu, parsed.number, &shown) || shown.pos_id != 0u) return false;
        *product = parsed.number;
        return true;
    }
    key = items_key_of_pos_id(menu, parsed.number);
    if (key == 0u) return false;
    *product = key;
    return true;
}
