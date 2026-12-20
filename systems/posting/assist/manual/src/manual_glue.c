#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

static void manual_manual_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_opened event;
    memcpy(&event, payload, sizeof event);
    manual_manual_on_opened(state, head, &event);
}

static void manual_manual_thunk_link_recorded(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_link_recorded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    manual_manual_on_link_recorded(state, head, &event, tail);
}

static void manual_manual_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_closed event;
    memcpy(&event, payload, sizeof event);
    manual_manual_on_closed(state, head, &event);
}

static void manual_manual_thunk_alerted(void *state, const ev_head *head, const unsigned char *payload) {
    assist_manual_alerted event;
    memcpy(&event, payload, sizeof event);
    manual_manual_on_alerted(state, head, &event);
}

static const ev_fold manual_manual_folds[] = {
    {.kind = ASSIST_MANUAL_OPENED, .least = sizeof(assist_manual_opened), .entry = &assist_manual_opened_entry,
     .fold = manual_manual_thunk_opened},
    {.kind = ASSIST_MANUAL_LINK_RECORDED, .least = sizeof(assist_manual_link_recorded),
     .entry = &assist_manual_link_recorded_entry, .fold = manual_manual_thunk_link_recorded},
    {.kind = ASSIST_MANUAL_CLOSED, .least = sizeof(assist_manual_closed), .entry = &assist_manual_closed_entry,
     .fold = manual_manual_thunk_closed},
    {.kind = ASSIST_MANUAL_ALERTED, .least = sizeof(assist_manual_alerted), .entry = &assist_manual_alerted_entry,
     .fold = manual_manual_thunk_alerted},
};

static const ev_selector manual_selectors[] = {
    {.name = "assist.manual", .offset = 0, .bytes = sizeof(manual_state), .folds = manual_manual_folds,
     .fold_count = sizeof manual_manual_folds / sizeof manual_manual_folds[0]},
};

const ev_module manual_module = {
    .name = "assist.manual",
    .selectors = manual_selectors,
    .selector_count = sizeof manual_selectors / sizeof manual_selectors[0],
    .state_bytes = sizeof(manual_state),
};
