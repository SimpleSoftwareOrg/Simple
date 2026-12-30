#include <string.h>

#include "systems/front/notify/watchbook/src/watchbook_internal.h"

static void watchbook_book_thunk_watch_began(void *state, const ev_head *head, const unsigned char *payload) {
    notify_watch event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    watchbook_book_on_watch_began(state, head, &event, tail);
}

static void watchbook_book_thunk_watch_over(void *state, const ev_head *head, const unsigned char *payload) {
    notify_watch event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    watchbook_book_on_watch_over(state, head, &event, tail);
}

static const ev_fold watchbook_book_folds[] = {
    {.kind = NOTIFY_WATCH_BEGAN, .least = sizeof(notify_watch), .entry = &notify_watch_began_entry, .fold = watchbook_book_thunk_watch_began},
    {.kind = NOTIFY_WATCH_OVER, .least = sizeof(notify_watch), .entry = &notify_watch_over_entry, .fold = watchbook_book_thunk_watch_over},
};

static const ev_selector watchbook_selectors[] = {
    {.name = "notify.watch", .offset = 0, .bytes = sizeof(watchbook_state), .folds = watchbook_book_folds,
     .fold_count = sizeof watchbook_book_folds / sizeof watchbook_book_folds[0]},
};

const ev_module watchbook_module = {
    .name = "notify.watchbook",
    .selectors = watchbook_selectors,
    .selector_count = sizeof watchbook_selectors / sizeof watchbook_selectors[0],
    .state_bytes = sizeof(watchbook_state),
};
