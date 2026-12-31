#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_free/src/mix_free_part.h"

static void mix_free_book_thunk_free_set(void *state, const ev_head *head, const unsigned char *payload) {
    mix_free_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mix_free_book_on_free_set(state, head, &event, tail);
}

static const ev_fold mix_free_book_folds[] = {
    {.kind = MIX_FREE_SET, .least = sizeof(mix_free_set), .entry = &mix_free_set_entry, .fold = mix_free_book_thunk_free_set},
};

static const ev_selector mix_free_selectors[] = {
    {.name = "mix.free", .offset = offsetof(mix_free_state, book), .bytes = sizeof(mix_free_book),
     .folds = mix_free_book_folds, .fold_count = sizeof mix_free_book_folds / sizeof mix_free_book_folds[0]},
};

const ev_module mix_free_module = {
    .name = "mix.free",
    .selectors = mix_free_selectors,
    .selector_count = sizeof mix_free_selectors / sizeof mix_free_selectors[0],
    .state_bytes = sizeof(mix_free_state),
};
