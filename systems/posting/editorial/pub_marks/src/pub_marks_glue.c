#include <string.h>

#include "systems/posting/editorial/pub_marks/src/pub_marks_internal.h"

static void pub_marks_book_thunk_gone(void *state, const ev_head *head, const unsigned char *payload) {
    channels_gone event;
    memcpy(&event, payload, sizeof event);
    pub_marks_book_on_gone(state, head, &event);
}

static void pub_marks_book_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    pub_marks_book_on_pub_live(state, head, &event);
}

static const ev_fold pub_marks_book_folds[] = {
    {.kind = CHANNELS_GONE, .least = sizeof(channels_gone),
     .entry = &channels_gone_entry, .fold = pub_marks_book_thunk_gone},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = pub_marks_book_thunk_pub_live},
};

static const ev_selector pub_marks_selectors[] = {
    {.name = "editorial.pub_marks", .offset = 0, .bytes = sizeof(pub_marks_state),
     .folds = pub_marks_book_folds,
     .fold_count = sizeof pub_marks_book_folds / sizeof pub_marks_book_folds[0]},
};

const ev_module pub_marks_module = {
    .name = "editorial.pub_marks",
    .selectors = pub_marks_selectors,
    .selector_count = sizeof pub_marks_selectors / sizeof pub_marks_selectors[0],
    .state_bytes = sizeof(pub_marks_state),
};
