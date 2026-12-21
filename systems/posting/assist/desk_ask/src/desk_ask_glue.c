#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static void desk_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event; memcpy(&event, payload, sizeof event); desk_ask_on_call_asked(view, head, &event, out);
}
static void desk_ask_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); desk_ask_on_clock_tick(view, head, &event, out);
}
static void desk_ask_state_thunk_desk_caller_set(void *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_caller_set event; memcpy(&event, payload, sizeof event); desk_ask_state_on_desk_caller_set(state, head, &event);
}
static void desk_ask_state_thunk_desk_site_set(void *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_site_set event; memcpy(&event, payload, sizeof event); desk_ask_state_on_desk_site_set(state, head, &event);
}
static void desk_ask_state_thunk_desk_lease_minutes_set(void *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_lease_minutes_set event; memcpy(&event, payload, sizeof event); desk_ask_state_on_desk_lease_minutes_set(state, head, &event);
}
static void desk_ask_state_thunk_job_claimed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_claimed event; memcpy(&event, payload, sizeof event); desk_ask_state_on_job_claimed(state, head, &event);
}
static void desk_ask_state_thunk_lease_renewed(void *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_renewed event; memcpy(&event, payload, sizeof event); desk_ask_state_on_lease_renewed(state, head, &event);
}
static void desk_ask_state_thunk_lease_expired(void *state, const ev_head *head, const unsigned char *payload) {
    assist_lease_expired event; memcpy(&event, payload, sizeof event); desk_ask_state_on_lease_expired(state, head, &event);
}
static void desk_ask_state_thunk_job_reported(void *state, const ev_head *head, const unsigned char *payload) {
    assist_job_reported event; memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_ask_state_on_job_reported(state, head, &event, tail);
}
static void desk_ask_state_thunk_desk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_audited event; memcpy(&event, payload, sizeof event); desk_ask_state_on_desk_audited(state, head, &event);
}
static void desk_ask_state_thunk_desk_blob_audited(void *state, const ev_head *head, const unsigned char *payload) {
    assist_desk_blob_audited event; memcpy(&event, payload, sizeof event);
    desk_ask_state_on_desk_blob_audited(state, head, &event);
}
static void desk_ask_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); desk_ask_state_on_clock_tick(state, head, &event);
}
static void desk_ask_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); desk_ask_state_on_clock_wake(state, head, &event);
}

static const ev_emit desk_ask_call_asked_emits[] = {
    {.kind = ASSIST_JOB_CLAIMED, .most = 1, .entry = &assist_job_claimed_entry},
    {.kind = ASSIST_LEASE_RENEWED, .most = 1, .entry = &assist_lease_renewed_entry},
    {.kind = ASSIST_LEASE_EXPIRED, .most = 1, .entry = &assist_lease_expired_entry},
    {.kind = ASSIST_JOB_REPORTED, .most = 1, .entry = &assist_job_reported_entry},
    {.kind = ASSIST_DESK_AUDITED, .most = 1, .entry = &assist_desk_audited_entry},
    {.kind = ASSIST_DESK_BLOB_AUDITED, .most = 1, .entry = &assist_desk_blob_audited_entry},
    {.kind = ASSIST_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit desk_ask_clock_tick_emits[] = {
    {.kind = ASSIST_LEASE_EXPIRED, .most = 1, .entry = &assist_lease_expired_entry},
    {.kind = ASSIST_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_handler desk_ask_handlers[] = {
    {.kind = ASSIST_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = desk_ask_thunk_call_asked, .emits = desk_ask_call_asked_emits, .emit_count = 8},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = desk_ask_thunk_clock_tick, .emits = desk_ask_clock_tick_emits, .emit_count = 2},
};
static const ev_read desk_ask_reads[] = {
    {.selector = "assist.desk_ask", .bytes = sizeof(desk_ask_state)},
    {.selector = "assist.desk_jobs", .bytes = sizeof(desk_jobs_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};
static const ev_fold desk_ask_state_folds[] = {
    {.kind = ASSIST_DESK_CALLER_SET, .least = sizeof(assist_desk_caller_set),
     .entry = &assist_desk_caller_set_entry, .fold = desk_ask_state_thunk_desk_caller_set},
    {.kind = ASSIST_DESK_SITE_SET, .least = sizeof(assist_desk_site_set),
     .entry = &assist_desk_site_set_entry, .fold = desk_ask_state_thunk_desk_site_set},
    {.kind = ASSIST_DESK_LEASE_MINUTES_SET, .least = sizeof(assist_desk_lease_minutes_set),
     .entry = &assist_desk_lease_minutes_set_entry, .fold = desk_ask_state_thunk_desk_lease_minutes_set},
    {.kind = ASSIST_JOB_CLAIMED, .least = sizeof(assist_job_claimed),
     .entry = &assist_job_claimed_entry, .fold = desk_ask_state_thunk_job_claimed},
    {.kind = ASSIST_LEASE_RENEWED, .least = sizeof(assist_lease_renewed),
     .entry = &assist_lease_renewed_entry, .fold = desk_ask_state_thunk_lease_renewed},
    {.kind = ASSIST_LEASE_EXPIRED, .least = sizeof(assist_lease_expired),
     .entry = &assist_lease_expired_entry, .fold = desk_ask_state_thunk_lease_expired},
    {.kind = ASSIST_JOB_REPORTED, .least = sizeof(assist_job_reported),
     .entry = &assist_job_reported_entry, .fold = desk_ask_state_thunk_job_reported},
    {.kind = ASSIST_DESK_AUDITED, .least = sizeof(assist_desk_audited),
     .entry = &assist_desk_audited_entry, .fold = desk_ask_state_thunk_desk_audited},
    {.kind = ASSIST_DESK_BLOB_AUDITED, .least = sizeof(assist_desk_blob_audited),
     .entry = &assist_desk_blob_audited_entry, .fold = desk_ask_state_thunk_desk_blob_audited},
    {.kind = ASSIST_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = desk_ask_state_thunk_clock_tick},
    {.kind = ASSIST_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = desk_ask_state_thunk_clock_wake},
};
static const ev_selector desk_ask_selectors[] = {
    {.name = "assist.desk_ask", .offset = 0, .bytes = sizeof(desk_ask_state),
     .folds = desk_ask_state_folds, .fold_count = 11},
};
const ev_module desk_ask_module = {
    .name = "assist.desk_ask", .handlers = desk_ask_handlers, .handler_count = 2,
    .reads = desk_ask_reads, .read_count = 3, .selectors = desk_ask_selectors, .selector_count = 1,
    .state_bytes = sizeof(desk_ask_state), .scratch_bytes = sizeof(desk_ask_scratch),
};

const desk_ask_state *desk_ask_read_state(const ev_view *view) { return ev_view_state(view, 0, sizeof(desk_ask_state)); }
const desk_jobs_state *desk_ask_read_jobs(const ev_view *view) { return ev_view_state(view, 1, sizeof(desk_jobs_state)); }
const posting_content_state *desk_ask_read_content(const ev_view *view) { return ev_view_state(view, 2, sizeof(posting_content_state)); }

bool desk_ask_emit_job_claimed(ev_out *out, const assist_job_claimed *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_JOB_CLAIMED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool desk_ask_emit_lease_renewed(ev_out *out, const assist_lease_renewed *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_LEASE_RENEWED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool desk_ask_emit_lease_expired(ev_out *out, const assist_lease_expired *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_LEASE_EXPIRED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *desk_ask_emit_job_reported(ev_out *out, const assist_job_reported *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_JOB_REPORTED, ASSIST_JOB_REPORTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool desk_ask_emit_desk_audited(ev_out *out, const assist_desk_audited *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_DESK_AUDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool desk_ask_emit_desk_blob_audited(ev_out *out, const assist_desk_blob_audited *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_DESK_BLOB_AUDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *desk_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
