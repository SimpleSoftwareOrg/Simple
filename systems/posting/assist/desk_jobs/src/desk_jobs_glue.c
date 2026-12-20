#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

static void desk_jobs_jobs_thunk_job_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_opened event;
    memcpy(&event, payload, sizeof event);
    desk_jobs_jobs_on_job_opened(state, head, &event);
}

static void desk_jobs_jobs_thunk_job_claimed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_claimed event;
    memcpy(&event, payload, sizeof event);
    desk_jobs_jobs_on_job_claimed(state, head, &event);
}

static void desk_jobs_jobs_thunk_lease_expired(void *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_expired event;
    memcpy(&event, payload, sizeof event);
    desk_jobs_jobs_on_lease_expired(state, head, &event);
}

static void desk_jobs_jobs_thunk_job_reported(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_reported event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_jobs_jobs_on_job_reported(state, head, &event, tail);
}

static void desk_jobs_jobs_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    assist_rejected event;
    memcpy(&event, payload, sizeof event);
    desk_jobs_jobs_on_rejected(state, head, &event);
}

static void desk_jobs_jobs_thunk_playbook_set(void *state, const ev_head *head, const unsigned char *payload) {
    assist_playbook_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_jobs_jobs_on_playbook_set(state, head, &event, tail);
}

static const ev_fold desk_jobs_jobs_folds[] = {
    {.kind = ASSIST_JOB_OPENED, .least = sizeof(assist_job_opened), .entry = &assist_job_opened_entry,
     .fold = desk_jobs_jobs_thunk_job_opened},
    {.kind = ASSIST_JOB_CLAIMED, .least = sizeof(assist_job_claimed), .entry = &assist_job_claimed_entry,
     .fold = desk_jobs_jobs_thunk_job_claimed},
    {.kind = ASSIST_LEASE_EXPIRED, .least = sizeof(assist_lease_expired), .entry = &assist_lease_expired_entry,
     .fold = desk_jobs_jobs_thunk_lease_expired},
    {.kind = ASSIST_JOB_REPORTED, .least = sizeof(assist_job_reported), .entry = &assist_job_reported_entry,
     .fold = desk_jobs_jobs_thunk_job_reported},
    {.kind = ASSIST_REJECTED, .least = sizeof(assist_rejected), .entry = &assist_rejected_entry,
     .fold = desk_jobs_jobs_thunk_rejected},
    {.kind = ASSIST_PLAYBOOK_SET, .least = sizeof(assist_playbook_set), .entry = &assist_playbook_set_entry,
     .fold = desk_jobs_jobs_thunk_playbook_set},
};

static const ev_selector desk_jobs_selectors[] = {
    {.name = "assist.desk_jobs", .offset = 0, .bytes = sizeof(desk_jobs_state), .folds = desk_jobs_jobs_folds,
     .fold_count = sizeof desk_jobs_jobs_folds / sizeof desk_jobs_jobs_folds[0]},
};

const ev_module desk_jobs_module = {
    .name = "assist.desk_jobs",
    .selectors = desk_jobs_selectors,
    .selector_count = sizeof desk_jobs_selectors / sizeof desk_jobs_selectors[0],
    .state_bytes = sizeof(desk_jobs_state),
};
