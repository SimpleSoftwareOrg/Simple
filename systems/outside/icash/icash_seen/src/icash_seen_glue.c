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

static void icash_seen_rows_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_result(state, head, &event);
}

static void icash_seen_rows_thunk_put_group(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_put_group(state, head, &event);
}

static void icash_seen_rows_thunk_group_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_group_name(state, head, &event);
}

static void icash_seen_rows_thunk_category(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_category event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_category(state, head, &event);
}

static void icash_seen_rows_thunk_groups_end(void *state, const ev_head *head, const unsigned char *payload) {
    pos_categories_complete event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_groups_end(state, head, &event);
}

static void icash_seen_rows_thunk_item_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_item_set event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_item_set(state, head, &event);
}

static void icash_seen_rows_thunk_applied(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_applied event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_applied(state, head, &event);
}

static void icash_seen_rows_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_run_wanted(state, head, &event);
}

static void icash_seen_rows_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_seen_rows_on_rt_started(state, head, &event);
}

static const ev_entry *const icash_seen_slots[] = {&sync_run_wanted_entry};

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
    {.kind = ICASH_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = icash_seen_rows_thunk_result},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_GROUP, .least = sizeof(pos_group), .entry = &pos_put_group_entry,
     .fold = icash_seen_rows_thunk_put_group},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, .least = sizeof(pos_group), .entry = &pos_put_category_name_entry,
     .fold = icash_seen_rows_thunk_group_name},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY, .least = sizeof(pos_put_category), .entry = &pos_put_category_entry,
     .fold = icash_seen_rows_thunk_category},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, .least = sizeof(pos_categories_complete), .entry = &pos_categories_complete_entry,
     .fold = icash_seen_rows_thunk_groups_end},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_SET, .least = sizeof(pos_item_set), .entry = &pos_item_set_entry,
     .fold = icash_seen_rows_thunk_item_set},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied), .entry = &pos_change_applied_entry,
     .fold = icash_seen_rows_thunk_applied},
    {.kind = ICASH_SEEN_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .fold = icash_seen_rows_thunk_run_wanted},
};

static const ev_selector icash_seen_selectors[] = {
    {.name = "icash.seen", .offset = offsetof(icash_seen_state, rows), .bytes = sizeof(icash_seen_rows),
     .folds = icash_seen_rows_folds, .fold_count = sizeof icash_seen_rows_folds / sizeof icash_seen_rows_folds[0]},
};

const ev_module icash_seen_module = {
    .name = "icash.seen",
    .selectors = icash_seen_selectors,
    .selector_count = sizeof icash_seen_selectors / sizeof icash_seen_selectors[0],
    .slots = icash_seen_slots,
    .slot_count = sizeof icash_seen_slots / sizeof icash_seen_slots[0],
    .state_bytes = sizeof(icash_seen_state),
};
