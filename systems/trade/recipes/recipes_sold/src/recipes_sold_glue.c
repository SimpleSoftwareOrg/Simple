#include <stddef.h>
#include <string.h>

#include "systems/trade/recipes/recipes_sold/src/recipes_sold_part.h"

static void recipes_sold_sold_thunk_night_sold(void *state, const ev_head *head, const unsigned char *payload) {
    mix_night_sold event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recipes_sold_sold_on_night_sold(state, head, &event, tail);
}

static const ev_entry *const recipes_sold_slots[] = {&mix_night_sold_entry};

static const ev_fold recipes_sold_sold_folds[] = {
    {.kind = RECIPES_SOLD_SLOT_NIGHT_SOLD, .least = sizeof(mix_night_sold), .entry = &mix_night_sold_entry,
     .fold = recipes_sold_sold_thunk_night_sold},
};

static const ev_selector recipes_sold_selectors[] = {
    {.name = "recipes.sold", .offset = offsetof(recipes_sold_state, book), .bytes = sizeof(recipes_sold_book),
     .folds = recipes_sold_sold_folds, .fold_count = sizeof recipes_sold_sold_folds / sizeof recipes_sold_sold_folds[0]},
};

const ev_module recipes_sold_module = {
    .name = "recipes.sold",
    .selectors = recipes_sold_selectors,
    .selector_count = sizeof recipes_sold_selectors / sizeof recipes_sold_selectors[0],
    .slots = recipes_sold_slots,
    .slot_count = sizeof recipes_sold_slots / sizeof recipes_sold_slots[0],
    .state_bytes = sizeof(recipes_sold_state),
};
