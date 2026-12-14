#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static void icash_seen_rows_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_go(state, head, &event);
}

static void icash_seen_rows_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    icash_pull_again event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_pull_again(state, head, &event);
}

static void icash_seen_rows_thunk_put_item(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_item event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_put_item(state, head, &event);
}

static void icash_seen_rows_thunk_put_item_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_name event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_put_item_name(state, head, &event);
}

static void icash_seen_rows_thunk_pull_complete(void *state, const ev_head *head, const unsigned char *payload) {
    pos_pull_complete event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_pull_complete(state, head, &event);
}

static void icash_seen_rows_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_rt_started(state, head, &event);
}

static const ev_fold icash_seen_rows_folds[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = icash_seen_rows_thunk_go},
    {.kind = ICASH_PULL_AGAIN, .least = sizeof(icash_pull_again), .entry = &icash_pull_again_entry,
     .fold = icash_seen_rows_thunk_pull_again},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM, .least = sizeof(pos_put_item), .entry = &pos_put_item_entry,
     .fold = icash_seen_rows_thunk_put_item},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, .least = sizeof(pos_put_name), .entry = &pos_put_item_name_entry,
     .fold = icash_seen_rows_thunk_put_item_name},
    {.kind = OUTSIDE_FOREIGN_POS_PULL_COMPLETE, .least = sizeof(pos_pull_complete), .entry = &pos_pull_complete_entry,
     .fold = icash_seen_rows_thunk_pull_complete},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = icash_seen_rows_thunk_rt_started},
};

static const ev_selector icash_seen_selectors[] = {
    {.name = "icash.seen", .offset = offsetof(icash_seen_state, rows), .bytes = sizeof(icash_seen_rows),
     .folds = icash_seen_rows_folds, .fold_count = sizeof icash_seen_rows_folds / sizeof icash_seen_rows_folds[0]},
};

const ev_module icash_seen_module = {
    .name = "icash.seen",
    .selectors = icash_seen_selectors,
    .selector_count = sizeof icash_seen_selectors / sizeof icash_seen_selectors[0],
    .state_bytes = sizeof(icash_seen_state),
};
