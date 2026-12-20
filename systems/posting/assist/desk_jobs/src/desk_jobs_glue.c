#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

static void desk_jobs_thunk_pub_due(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); desk_jobs_on_pub_due(view, head, &event, out);
}
static void desk_jobs_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); desk_jobs_on_clock_tick(view, head, &event, out);
}
static void desk_jobs_jobs_thunk_job_opened(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_opened event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_job_opened(state, head, &event);
}
static void desk_jobs_jobs_thunk_job_claimed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_claimed event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_job_claimed(state, head, &event);
}
static void desk_jobs_jobs_thunk_lease_expired(void *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_expired event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_lease_expired(state, head, &event);
}
static void desk_jobs_jobs_thunk_job_reported(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_reported event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_jobs_jobs_on_job_reported(state, head, &event, tail);
}
static void desk_jobs_jobs_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    assist_rejected event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_rejected(state, head, &event);
}
static void desk_jobs_jobs_thunk_playbook_set(void *state, const ev_head *head, const unsigned char *payload) {
    assist_playbook_set event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_jobs_jobs_on_playbook_set(state, head, &event, tail);
}
static void desk_jobs_jobs_thunk_pub_due(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_due event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_pub_due(state, head, &event);
}
static void desk_jobs_jobs_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_clock_tick(state, head, &event);
}
static void desk_jobs_jobs_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); desk_jobs_jobs_on_clock_wake(state, head, &event);
}

static const ev_entry *const desk_jobs_slots[] = {&editorial_pub_due_entry};
static const ev_emit desk_jobs_wake_emits[] = {
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit desk_jobs_tick_emits[] = {
    {.kind = ASSIST_JOB_OPENED, .most = 1, .entry = &assist_job_opened_entry},
    {.kind = ASSIST_REJECTED, .most = 1, .entry = &assist_rejected_entry},
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_handler desk_jobs_handlers[] = {
    {.kind = DESK_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry,
     .handle = desk_jobs_thunk_pub_due, .emits = desk_jobs_wake_emits, .emit_count = 1},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = desk_jobs_thunk_clock_tick, .emits = desk_jobs_tick_emits, .emit_count = 3},
};
static const ev_read desk_jobs_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "assist.desk_jobs", .bytes = sizeof(desk_jobs_state)},
};
static const ev_fold desk_jobs_jobs_folds[] = {
    {.kind = ASSIST_JOB_OPENED, .least = sizeof(assist_job_opened), .entry = &assist_job_opened_entry, .fold = desk_jobs_jobs_thunk_job_opened},
    {.kind = ASSIST_JOB_CLAIMED, .least = sizeof(assist_job_claimed), .entry = &assist_job_claimed_entry, .fold = desk_jobs_jobs_thunk_job_claimed},
    {.kind = ASSIST_LEASE_EXPIRED, .least = sizeof(assist_lease_expired), .entry = &assist_lease_expired_entry, .fold = desk_jobs_jobs_thunk_lease_expired},
    {.kind = ASSIST_JOB_REPORTED, .least = sizeof(assist_job_reported), .entry = &assist_job_reported_entry, .fold = desk_jobs_jobs_thunk_job_reported},
    {.kind = ASSIST_REJECTED, .least = sizeof(assist_rejected), .entry = &assist_rejected_entry, .fold = desk_jobs_jobs_thunk_rejected},
    {.kind = ASSIST_PLAYBOOK_SET, .least = sizeof(assist_playbook_set), .entry = &assist_playbook_set_entry, .fold = desk_jobs_jobs_thunk_playbook_set},
    {.kind = DESK_SLOT_PUB_DUE, .least = sizeof(editorial_pub_due), .entry = &editorial_pub_due_entry, .fold = desk_jobs_jobs_thunk_pub_due},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = desk_jobs_jobs_thunk_clock_tick},
    {.kind = ASSIST_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = desk_jobs_jobs_thunk_clock_wake},
};
static const ev_selector desk_jobs_selectors[] = {
    {.name = "assist.desk_jobs", .offset = 0, .bytes = sizeof(desk_jobs_state), .folds = desk_jobs_jobs_folds, .fold_count = 9},
};
const ev_module desk_jobs_module = {
    .name = "assist.desk_jobs", .handlers = desk_jobs_handlers, .handler_count = 2,
    .reads = desk_jobs_reads, .read_count = 2, .selectors = desk_jobs_selectors, .selector_count = 1,
    .slots = desk_jobs_slots, .slot_count = 1,
    .state_bytes = sizeof(desk_jobs_state), .scratch_bytes = sizeof(desk_jobs_outcome),
};

const posting_content_state *desk_jobs_read_content(const ev_view *view) { return ev_view_state(view, 0, sizeof(posting_content_state)); }
const desk_jobs_state *desk_jobs_read_state(const ev_view *view) { return ev_view_state(view, 1, sizeof(desk_jobs_state)); }
bool desk_jobs_emit_opened(ev_out *out, const assist_job_opened *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_JOB_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool desk_jobs_emit_rejected(ev_out *out, const assist_rejected *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
