#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_audit/src/cases_audit_glue.h"

static void cases_audit_book_thunk_viewed(void *state, const ev_head *head, const unsigned char *payload) {
    cases_viewed event;
    memcpy(&event, payload, sizeof event);
    cases_audit_book_on_viewed(state, head, &event);
}

static void cases_audit_book_thunk_media_seen(void *state, const ev_head *head, const unsigned char *payload) {
    cases_media_seen event;
    memcpy(&event, payload, sizeof event);
    cases_audit_book_on_media_seen(state, head, &event);
}

static void cases_audit_book_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    cases_audit_book_on_step_refused(state, head, &event);
}

static const ev_fold cases_audit_book_folds[] = {
    {.kind = CASES_VIEWED, .least = sizeof(cases_viewed), .entry = &cases_viewed_entry, .fold = cases_audit_book_thunk_viewed},
    {.kind = CASES_MEDIA_SEEN, .least = sizeof(cases_media_seen), .entry = &cases_media_seen_entry,
     .fold = cases_audit_book_thunk_media_seen},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = cases_audit_book_thunk_step_refused},
};

static const ev_selector cases_audit_selectors[] = {
    {.name = "cases.audit", .offset = offsetof(cases_audit_state, book), .bytes = sizeof(cases_audit_book),
     .folds = cases_audit_book_folds, .fold_count = sizeof cases_audit_book_folds / sizeof cases_audit_book_folds[0]},
};

const ev_module cases_audit_module = {
    .name = "cases.audit",
    .selectors = cases_audit_selectors,
    .selector_count = sizeof cases_audit_selectors / sizeof cases_audit_selectors[0],
    .state_bytes = sizeof(cases_audit_state),
};
