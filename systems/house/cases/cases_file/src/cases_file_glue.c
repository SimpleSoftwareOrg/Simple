#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

static void cases_file_people_thunk_person_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_person_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_people_on_person_set(state, head, &event, tail);
}

static void cases_file_people_thunk_person_role(void *state, const ev_head *head, const unsigned char *payload) {
    cases_person_role event;
    memcpy(&event, payload, sizeof event);
    cases_file_people_on_person_role(state, head, &event);
}

static void cases_file_people_thunk_related(void *state, const ev_head *head, const unsigned char *payload) {
    cases_related event;
    memcpy(&event, payload, sizeof event);
    cases_file_people_on_related(state, head, &event);
}

static void cases_file_people_thunk_erased(void *state, const ev_head *head, const unsigned char *payload) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_people_on_erased(state, head, &event, tail);
}

static void cases_file_entries_thunk_entry_added(void *state, const ev_head *head, const unsigned char *payload) {
    cases_entry_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_entries_on_entry_added(state, head, &event, tail);
}

static void cases_file_actions_thunk_action_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_action_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_actions_on_action_set(state, head, &event, tail);
}

static void cases_file_actions_thunk_action_done(void *state, const ev_head *head, const unsigned char *payload) {
    cases_action_done event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_actions_on_action_done(state, head, &event, tail);
}

static void cases_file_actions_thunk_outcome_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_outcome_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_file_actions_on_outcome_set(state, head, &event, tail);
}

static const ev_fold cases_file_people_folds[] = {
    {.kind = CASES_PERSON_SET, .least = sizeof(cases_person_set), .entry = &cases_person_set_entry,
     .fold = cases_file_people_thunk_person_set},
    {.kind = CASES_PERSON_ROLE, .least = sizeof(cases_person_role), .entry = &cases_person_role_entry,
     .fold = cases_file_people_thunk_person_role},
    {.kind = CASES_RELATED, .least = sizeof(cases_related), .entry = &cases_related_entry, .fold = cases_file_people_thunk_related},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .fold = cases_file_people_thunk_erased},
};

static const ev_fold cases_file_entries_folds[] = {
    {.kind = CASES_ENTRY_ADDED, .least = sizeof(cases_entry_added), .entry = &cases_entry_added_entry,
     .fold = cases_file_entries_thunk_entry_added},
};

static const ev_fold cases_file_actions_folds[] = {
    {.kind = CASES_ACTION_SET, .least = sizeof(cases_action_set), .entry = &cases_action_set_entry,
     .fold = cases_file_actions_thunk_action_set},
    {.kind = CASES_ACTION_DONE, .least = sizeof(cases_action_done), .entry = &cases_action_done_entry,
     .fold = cases_file_actions_thunk_action_done},
    {.kind = CASES_OUTCOME_SET, .least = sizeof(cases_outcome_set), .entry = &cases_outcome_set_entry,
     .fold = cases_file_actions_thunk_outcome_set},
};

static const ev_selector cases_file_selectors[] = {
    {.name = "cases.people", .offset = offsetof(cases_file_state, people), .bytes = sizeof(cases_people),
     .folds = cases_file_people_folds, .fold_count = sizeof cases_file_people_folds / sizeof cases_file_people_folds[0]},
    {.name = "cases.entries", .offset = offsetof(cases_file_state, entries), .bytes = sizeof(cases_entries),
     .folds = cases_file_entries_folds, .fold_count = sizeof cases_file_entries_folds / sizeof cases_file_entries_folds[0]},
    {.name = "cases.actions", .offset = offsetof(cases_file_state, actions), .bytes = sizeof(cases_actions),
     .folds = cases_file_actions_folds, .fold_count = sizeof cases_file_actions_folds / sizeof cases_file_actions_folds[0]},
};

const ev_module cases_file_module = {
    .name = "cases.file",
    .selectors = cases_file_selectors,
    .selector_count = sizeof cases_file_selectors / sizeof cases_file_selectors[0],
    .state_bytes = sizeof(cases_file_state),
};
