#include <stddef.h>
#include <string.h>

#include "systems/trade/supply/supply_nights/src/supply_nights_part.h"

static void supply_nights_book_thunk_drained(void *state, const ev_head *head, const unsigned char *payload) {
    recipes_night_drained event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    supply_nights_book_on_drained(state, head, &event, tail);
}

static const ev_entry *const supply_nights_slots[] = {&recipes_night_drained_entry};

static const ev_fold supply_nights_book_folds[] = {
    {.kind = SUPPLY_NIGHTS_SLOT_DRAINED, .least = sizeof(recipes_night_drained), .entry = &recipes_night_drained_entry,
     .fold = supply_nights_book_thunk_drained},
};

static const ev_selector supply_nights_selectors[] = {
    {.name = "supply.nights", .offset = offsetof(supply_nights_state, book), .bytes = sizeof(supply_nights_book),
     .folds = supply_nights_book_folds, .fold_count = sizeof supply_nights_book_folds / sizeof supply_nights_book_folds[0]},
};

const ev_module supply_nights_module = {
    .name = "supply.nights",
    .selectors = supply_nights_selectors,
    .selector_count = sizeof supply_nights_selectors / sizeof supply_nights_selectors[0],
    .slots = supply_nights_slots,
    .slot_count = sizeof supply_nights_slots / sizeof supply_nights_slots[0],
    .state_bytes = sizeof(supply_nights_state),
};
