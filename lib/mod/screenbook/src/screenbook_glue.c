#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/screenbook/src/screenbook_glue.h"

static void screenbook_book_thunk_tried(void *state, const ev_head *head, const unsigned char *payload) {
    screenbook_tried event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screenbook_book_on_tried(state, head, &event, tail);
}

static void screenbook_book_thunk_kept(void *state, const ev_head *head, const unsigned char *payload) {
    screenbook_kept event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screenbook_book_on_kept(state, head, &event, tail);
}

static void screenbook_book_thunk_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    screenbook_dropped event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    screenbook_book_on_dropped(state, head, &event, tail);
}

static const ev_entry *const screenbook_slots[] = {&screenbook_tried_entry, &screenbook_kept_entry, &screenbook_dropped_entry};

static const ev_fold screenbook_book_folds[] = {
    {.kind = SCREENBOOK_SLOT_TRIED, .least = sizeof(screenbook_tried), .entry = &screenbook_tried_entry,
     .fold = screenbook_book_thunk_tried},
    {.kind = SCREENBOOK_SLOT_KEPT, .least = sizeof(screenbook_kept), .entry = &screenbook_kept_entry,
     .fold = screenbook_book_thunk_kept},
    {.kind = SCREENBOOK_SLOT_DROPPED, .least = sizeof(screenbook_dropped), .entry = &screenbook_dropped_entry,
     .fold = screenbook_book_thunk_dropped},
};

static const ev_selector screenbook_selectors[] = {
    {.name = "screenbook.book", .offset = offsetof(screenbook_state, book), .bytes = sizeof(screenbook_book),
     .folds = screenbook_book_folds, .fold_count = sizeof screenbook_book_folds / sizeof screenbook_book_folds[0]},
};

const ev_module screenbook_module = {
    .name = "screenbook.keep",
    .selectors = screenbook_selectors,
    .selector_count = sizeof screenbook_selectors / sizeof screenbook_selectors[0],
    .slots = screenbook_slots,
    .slot_count = sizeof screenbook_slots / sizeof screenbook_slots[0],
    .state_bytes = sizeof(screenbook_state),
};
