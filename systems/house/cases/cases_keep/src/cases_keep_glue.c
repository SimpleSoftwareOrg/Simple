#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_keep/src/cases_keep_glue.h"

static void cases_keep_book_thunk_case_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_case_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_keep_book_on_case_set(state, head, &event, tail);
}

static void cases_keep_book_thunk_access_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_access_set event;
    memcpy(&event, payload, sizeof event);
    cases_keep_book_on_access_set(state, head, &event);
}

static void cases_keep_book_thunk_erased(void *state, const ev_head *head, const unsigned char *payload) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_keep_book_on_erased(state, head, &event, tail);
}

static void cases_keep_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    cases_keep_book_on_started(state, head, &event);
}

static void cases_keep_book_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    cases_keep_book_on_email_set(state, head, &event);
}

static void cases_keep_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    cases_keep_book_on_removed(state, head, &event);
}

static void cases_keep_text_thunk_case_set(void *state, const ev_head *head, const unsigned char *payload) {
    cases_case_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_keep_text_on_case_set(state, head, &event, tail);
}

static void cases_keep_text_thunk_erased(void *state, const ev_head *head, const unsigned char *payload) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_keep_text_on_erased(state, head, &event, tail);
}

static const ev_fold cases_keep_book_folds[] = {
    {.kind = CASES_CASE_SET, .least = sizeof(cases_case_set), .entry = &cases_case_set_entry, .fold = cases_keep_book_thunk_case_set},
    {.kind = CASES_ACCESS_SET, .least = sizeof(cases_access_set), .entry = &cases_access_set_entry,
     .fold = cases_keep_book_thunk_access_set},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .fold = cases_keep_book_thunk_erased},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = cases_keep_book_thunk_started},
    {.kind = HOUSE_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = cases_keep_book_thunk_email_set},
    {.kind = HOUSE_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = cases_keep_book_thunk_removed},
};

static const ev_fold cases_keep_text_folds[] = {
    {.kind = CASES_CASE_SET, .least = sizeof(cases_case_set), .entry = &cases_case_set_entry, .fold = cases_keep_text_thunk_case_set},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .fold = cases_keep_text_thunk_erased},
};

static const ev_selector cases_keep_selectors[] = {
    {.name = "cases.book", .offset = offsetof(cases_keep_state, book), .bytes = sizeof(cases_book),
     .folds = cases_keep_book_folds, .fold_count = sizeof cases_keep_book_folds / sizeof cases_keep_book_folds[0]},
    {.name = "cases.text", .offset = offsetof(cases_keep_state, text), .bytes = sizeof(cases_text),
     .folds = cases_keep_text_folds, .fold_count = sizeof cases_keep_text_folds / sizeof cases_keep_text_folds[0]},
};

const ev_module cases_keep_module = {
    .name = "cases.keep",
    .selectors = cases_keep_selectors,
    .selector_count = sizeof cases_keep_selectors / sizeof cases_keep_selectors[0],
    .state_bytes = sizeof(cases_keep_state),
};
