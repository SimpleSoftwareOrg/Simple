#include "systems/trade/recipes/recipes_keep/tests/recipes_keep_kit.h"

#include <string.h>

enum { PART_BYTES = sizeof(recipes_part), HEAD_BYTES = sizeof(recipes_recipe_set) };

static recipes_keep_state kit_state;
static unsigned char kit_payload[sizeof(recipes_recipe_set) + (RECIPES_PARTS_MAX + 1) * sizeof(recipes_part)];
static trade_drain_output kit_output;

recipes_book *keep_reset(void) {
    memset(&kit_state, 0, sizeof kit_state);
    return &kit_state.book;
}

void keep_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &recipes_keep_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) fold->fold(&kit_state, &head, payload);
    }
}

void keep_item(uint32_t pos_id, uint8_t group_count, const uint32_t *groups, uint8_t status) {
    pos_put_item event = {.pos_id = pos_id, .n_groups = group_count, .status = status};
    for (uint32_t index = 0; index < group_count && index < RECIPES_KEEP_GROUPS; index++) event.groups[index] = groups[index];
    keep_fold(TRADE_FOREIGN_POS_PUT_ITEM, &event, sizeof event);
}

static void full_text(char *into, const char *from, size_t bytes) {
    size_t length = strlen(from) + 1u;
    memcpy(into, from, length < bytes ? length : bytes);
}

void keep_name(uint32_t pos_id, const char *name) {
    pos_put_name event = {.pos_id = pos_id};
    memset(event.name, 'x', sizeof event.name);
    full_text(event.name, name, sizeof event.name);
    keep_fold(TRADE_FOREIGN_POS_PUT_ITEM_NAME, &event, sizeof event);
}

void keep_category(uint32_t group, const char *name) {
    pos_group event = {.group = group};
    full_text(event.name, name, sizeof event.name);
    keep_fold(TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, &event, sizeof event);
}

void keep_size(uint32_t stock, uint8_t unit, int32_t size_milli) {
    recipes_size_set event = {.stock = stock, .unit = unit, .size_milli = size_milli};
    keep_fold(RECIPES_SIZE_SET, &event, sizeof event);
}

void keep_recipe_bytes(uint32_t product, uint8_t count, const recipes_part *parts, uint32_t tail_bytes) {
    recipes_recipe_set head = {.product = product, .count = count};
    memset(kit_payload, 0, sizeof kit_payload);
    memcpy(kit_payload, &head, sizeof head);
    if (tail_bytes > 0u) memcpy(kit_payload + sizeof head, parts, tail_bytes);
    keep_fold(RECIPES_RECIPE_SET, kit_payload, HEAD_BYTES + tail_bytes);
}

void keep_recipe(uint32_t product, uint8_t count, const recipes_part *parts) {
    uint32_t bytes = count;
    keep_recipe_bytes(product, count, parts, bytes * PART_BYTES);
}

void keep_drop(uint32_t product) {
    recipes_recipe_dropped event = {.product = product};
    keep_fold(RECIPES_RECIPE_DROPPED, &event, sizeof event);
}

void keep_article(const char *code, uint8_t unit, int32_t pack_milli, uint32_t stock) {
    const ev_selector *selector = &recipes_keep_module.selectors[0];
    supply_article_set event = {.unit = unit, .pack_milli = pack_milli, .stock = stock};
    memcpy(event.eik, "175000001", sizeof "175000001");
    full_text(event.code, code, sizeof event.code);
    keep_fold(selector->folds[selector->fold_count - 1u].kind, &event, sizeof event);
}

void keep_named_article(const char *code, uint32_t stock, const char *name) {
    const ev_selector *selector = &recipes_keep_module.selectors[0];
    supply_article_set event = {.unit = SUPPLY_UNIT_PIECE, .pack_milli = 1000, .stock = stock, .eik = "175000001"};
    full_text(event.code, code, sizeof event.code);
    full_text(event.name, name, sizeof event.name);
    keep_fold(selector->folds[selector->fold_count - 1u].kind, &event, sizeof event);
}

bool keep_linked(const recipes_book *book) {
    if (book->link_count > RECIPES_KEEP_LINKS) return false;
    for (uint32_t index = 0; index < book->link_count; index++) {
        if (book->links[index].stock == 0u || book->links[index].pack_milli <= 0) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (memcmp(book->links[index].eik, book->links[earlier].eik, SUPPLY_EIK_BYTES + SUPPLY_CODE_BYTES) == 0) return false;
        }
    }
    return true;
}

static bool keys_rise(const void *base, uint32_t count, uint32_t stride) {
    uint32_t earlier = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t key = 0;
        memcpy(&key, (const unsigned char *)base + (size_t)index * stride, sizeof key);
        if (key == 0u || (index > 0u && key <= earlier)) return false;
        earlier = key;
    }
    return true;
}

bool keep_sorted(const recipes_book *book) {
    if (book->recipe_count > RECIPES_KEEP_RECIPES || book->size_count > RECIPES_KEEP_SIZES) return false;
    if (book->item_count > RECIPES_KEEP_ITEMS || book->category_count > RECIPES_KEEP_CATEGORIES) return false;
    if (!keys_rise(book->recipes, book->recipe_count, sizeof book->recipes[0])) return false;
    if (!keys_rise(book->sizes, book->size_count, sizeof book->sizes[0])) return false;
    if (!keys_rise(book->items, book->item_count, sizeof book->items[0])) return false;
    return keys_rise(book->categories, book->category_count, sizeof book->categories[0]);
}

bool keep_drainable(const recipes_book *book) {
    trade_drain_input input = {.recipes = book->recipes, .recipe_count = book->recipe_count, .sizes = book->sizes,
                               .size_count = book->size_count};
    return trade_drain_run(&input, &kit_output) == TRADE_DRAIN_OK;
}
