#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"

static void posts_posts_thunk_post_drafted(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_drafted(state, head, &event, tail);
}

static void posts_posts_thunk_post_stale(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_stale(state, head, &event);
}

static void posts_posts_thunk_post_approved(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_approved(state, head, &event);
}

static void posts_posts_thunk_post_scheduled(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_scheduled(state, head, &event);
}

static void posts_posts_thunk_post_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_rejected(state, head, &event, tail);
}

static void posts_posts_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_withdrawn(state, head, &event, tail);
}

static const ev_fold posts_posts_folds[] = {
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted), .entry = &editorial_post_drafted_entry,
     .fold = posts_posts_thunk_post_drafted},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale), .entry = &editorial_post_stale_entry,
     .fold = posts_posts_thunk_post_stale},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = posts_posts_thunk_post_approved},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = posts_posts_thunk_post_scheduled},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = posts_posts_thunk_post_rejected},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = posts_posts_thunk_post_withdrawn},
};

static const ev_selector posts_selectors[] = {
    {.name = "editorial.posts", .offset = 0, .bytes = sizeof(posts_state), .folds = posts_posts_folds,
     .fold_count = sizeof posts_posts_folds / sizeof posts_posts_folds[0]},
};

const ev_module posts_module = {
    .name = "editorial.posts",
    .selectors = posts_selectors,
    .selector_count = sizeof posts_selectors / sizeof posts_selectors[0],
    .state_bytes = sizeof(posts_state),
};
