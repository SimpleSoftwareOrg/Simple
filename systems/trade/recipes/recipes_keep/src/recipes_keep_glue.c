#include <stddef.h>
#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static void recipes_keep_book_thunk_recipe_set(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_recipe_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recipes_keep_book_on_recipe_set(state, head, &event, tail);
}

static void recipes_keep_book_thunk_recipe_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_recipe_dropped event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_recipe_dropped(state, head, &event);
}

static void recipes_keep_book_thunk_size_set(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_size_set event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_size_set(state, head, &event);
}

static void recipes_keep_book_thunk_put_item(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_item event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_put_item(state, head, &event);
}

static void recipes_keep_book_thunk_put_item_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_name event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_put_item_name(state, head, &event);
}

static void recipes_keep_book_thunk_category_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_category_name(state, head, &event);
}

static void recipes_keep_book_thunk_article_set(void *state, const ev_head *head, const unsigned char *payload) {
    supply_article_set event;
    memcpy(&event, payload, sizeof event);
    recipes_keep_book_on_article_set(state, head, &event);
}

static const ev_entry *const recipes_keep_slots[] = {&supply_article_set_entry};

static const ev_fold recipes_keep_book_folds[] = {
    {.kind = RECIPES_RECIPE_SET, .least = sizeof(recipes_recipe_set), .entry = &recipes_recipe_set_entry,
     .fold = recipes_keep_book_thunk_recipe_set},
    {.kind = RECIPES_RECIPE_DROPPED, .least = sizeof(recipes_recipe_dropped), .entry = &recipes_recipe_dropped_entry,
     .fold = recipes_keep_book_thunk_recipe_dropped},
    {.kind = RECIPES_SIZE_SET, .least = sizeof(recipes_size_set), .entry = &recipes_size_set_entry, .fold = recipes_keep_book_thunk_size_set},
    {.kind = TRADE_FOREIGN_POS_PUT_ITEM, .least = sizeof(pos_put_item), .entry = &pos_put_item_entry, .fold = recipes_keep_book_thunk_put_item},
    {.kind = TRADE_FOREIGN_POS_PUT_ITEM_NAME, .least = sizeof(pos_put_name), .entry = &pos_put_item_name_entry,
     .fold = recipes_keep_book_thunk_put_item_name},
    {.kind = TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, .least = sizeof(pos_group), .entry = &pos_put_category_name_entry,
     .fold = recipes_keep_book_thunk_category_name},
    {.kind = RECIPES_KEEP_SLOT_ARTICLE, .least = sizeof(supply_article_set), .entry = &supply_article_set_entry,
     .fold = recipes_keep_book_thunk_article_set},
};

static const ev_selector recipes_keep_selectors[] = {
    {.name = "recipes.book", .offset = offsetof(recipes_keep_state, book), .bytes = sizeof(recipes_book),
     .folds = recipes_keep_book_folds, .fold_count = sizeof recipes_keep_book_folds / sizeof recipes_keep_book_folds[0]},
};

const ev_module recipes_keep_module = {
    .name = "recipes.keep",
    .selectors = recipes_keep_selectors,
    .selector_count = sizeof recipes_keep_selectors / sizeof recipes_keep_selectors[0],
    .slots = recipes_keep_slots,
    .slot_count = sizeof recipes_keep_slots / sizeof recipes_keep_slots[0],
    .state_bytes = sizeof(recipes_keep_state),
};
