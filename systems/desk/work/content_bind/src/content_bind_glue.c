#include <stddef.h>
#include <string.h>

#include "systems/desk/work/content_bind/src/cbind_internal.h"

static void content_bind_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); content_bind_on_tick(view, head, &event, out);
}
static void content_bind_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event); content_bind_on_started(view, head, &event, out);
}
static void content_bind_thunk_job_content(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_club_job_content event; memcpy(&event, payload, sizeof event); content_bind_on_job_content(view, head, &event, out);
}
static void content_bind_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event; memcpy(&event, payload, sizeof event); content_bind_on_go(view, head, &event, out);
}
static void content_bind_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered_headers event; memcpy(&event, payload, sizeof event); content_bind_on_answered(view, head, &event, out);
}
static void content_bind_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event; memcpy(&event, payload, sizeof event); content_bind_on_done(view, head, &event, out);
}
static void content_bind_thunk_media_staged(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_media_staged event; memcpy(&event, payload, sizeof event); content_bind_on_media_staged(view, head, &event, out);
}
static void content_bind_thunk_unlocked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_console_unlocked event; memcpy(&event, payload, sizeof event); content_bind_on_unlocked(view, head, &event, out);
}
static void content_bind_thunk_monitor_up(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_monitor_up event; memcpy(&event, payload, sizeof event); content_bind_on_monitor_up(view, head, &event, out);
}

static void content_bind_state_thunk_config_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_config_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    content_bind_state_on_config_set(state, head, &event, tail);
}
static void content_bind_state_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_console_locked event; memcpy(&event, payload, sizeof event); content_bind_state_on_locked(state, head, &event);
}
static void content_bind_state_thunk_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event; memcpy(&event, payload, sizeof event); content_bind_state_on_unlocked(state, head, &event);
}
static void content_bind_state_thunk_monitor_up(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_up event; memcpy(&event, payload, sizeof event); content_bind_state_on_monitor_up(state, head, &event);
}
static void content_bind_state_thunk_monitor_down(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_down event; memcpy(&event, payload, sizeof event); content_bind_state_on_monitor_down(state, head, &event);
}
static void content_bind_state_thunk_job_content(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_job_content event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    content_bind_state_on_job_content(state, head, &event, tail);
}
static void content_bind_state_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered_headers event; memcpy(&event, payload, sizeof event); content_bind_state_on_answered(state, head, &event);
}
static void content_bind_state_thunk_answered_old(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered event; memcpy(&event, payload, sizeof event);
    content_bind_state_on_answered_old(state, head, &event);
}
static void content_bind_state_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event; memcpy(&event, payload, sizeof event); content_bind_state_on_want(state, head, &event);
}
static void content_bind_state_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event; memcpy(&event, payload, sizeof event); content_bind_state_on_go(state, head, &event);
}
static void content_bind_state_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event; memcpy(&event, payload, sizeof event); content_bind_state_on_result(state, head, &event);
}
static void content_bind_state_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event; memcpy(&event, payload, sizeof event); content_bind_state_on_done(state, head, &event);
}
static void content_bind_state_thunk_content_failed(void *state, const ev_head *head, const unsigned char *payload) {
    work_content_failed event; memcpy(&event, payload, sizeof event); content_bind_state_on_content_failed(state, head, &event);
}
static void content_bind_state_thunk_stage_want(void *state, const ev_head *head, const unsigned char *payload) {
    work_media_stage_wanted event; memcpy(&event, payload, sizeof event); content_bind_state_on_stage_want(state, head, &event);
}
static void content_bind_state_thunk_media_staged(void *state, const ev_head *head, const unsigned char *payload) {
    work_media_staged event; memcpy(&event, payload, sizeof event); content_bind_state_on_media_staged(state, head, &event);
}
static void content_bind_state_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_wanted event; memcpy(&event, payload, sizeof event); content_bind_state_on_run_wanted(state, head, &event);
}
static void content_bind_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); content_bind_state_on_wake(state, head, &event);
}
static void content_bind_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event); content_bind_state_on_started(state, head, &event);
}

static const ev_entry *const content_bind_slots[] = {
    &clock_tick_entry, &clock_wake_entry, &outcall_want_entry, &outcall_go_entry,
    &outcall_result_entry, &outcall_done_entry, &outcall_request_headers_entry,
    &outcall_answered_headers_entry, &guest_console_unlocked_entry, &guest_monitor_up_entry, &guest_monitor_down_entry,
};
static const ev_emit content_bind_tick_emits[] = {
    {.kind = CBIND_SLOT_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = CBIND_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit content_bind_wake_emits[] = {{.kind = CBIND_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit content_bind_job_emits[] = {
    {.kind = WORK_CLUB_FAIL_DETAIL, .most = 1, .entry = &work_club_fail_detail_entry},
    {.kind = WORK_CONTENT_FAILED, .most = 1, .entry = &work_content_failed_entry},
    {.kind = CBIND_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit content_bind_go_emits[] = {
    {.kind = CBIND_SLOT_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_headers_entry},
    {.kind = CBIND_SLOT_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};
static const ev_emit content_bind_answered_emits[] = {
    {.kind = WORK_CONTENT_BOUND, .most = 1, .entry = &work_content_bound_entry},
    {.kind = CBIND_SLOT_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};
static const ev_emit content_bind_done_emits[] = {
    {.kind = WORK_CLUB_FAIL_DETAIL, .most = 1, .entry = &work_club_fail_detail_entry},
    {.kind = WORK_CONTENT_FAILED, .most = 1, .entry = &work_content_failed_entry},
    {.kind = WORK_MEDIA_STAGE_WANTED, .most = 1, .entry = &work_media_stage_wanted_entry},
    {.kind = WORK_RUN_WANTED, .most = 1, .entry = &work_run_wanted_entry},
    {.kind = CBIND_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit content_bind_staged_emits[] = {
    {.kind = WORK_CLUB_FAIL_DETAIL, .most = 1, .entry = &work_club_fail_detail_entry},
    {.kind = WORK_CONTENT_FAILED, .most = 1, .entry = &work_content_failed_entry},
    {.kind = WORK_RUN_WANTED, .most = 1, .entry = &work_run_wanted_entry},
};

static const ev_handler content_bind_handlers[] = {
    {.kind = CBIND_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = content_bind_thunk_tick, .emits = content_bind_tick_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = content_bind_thunk_started, .emits = content_bind_wake_emits, .emit_count = 1},
    {.kind = WORK_CLUB_JOB_CONTENT, .least = sizeof(work_club_job_content), .entry = &work_club_job_content_entry,
     .handle = content_bind_thunk_job_content, .emits = content_bind_job_emits, .emit_count = 3},
    {.kind = CBIND_SLOT_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = content_bind_thunk_go, .emits = content_bind_go_emits, .emit_count = 2},
    {.kind = CBIND_SLOT_OUTCALL_ANSWERED, .least = sizeof(outcall_answered_headers), .entry = &outcall_answered_headers_entry,
     .handle = content_bind_thunk_answered, .emits = content_bind_answered_emits, .emit_count = 2},
    {.kind = CBIND_SLOT_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = content_bind_thunk_done, .emits = content_bind_done_emits, .emit_count = 5},
    {.kind = WORK_MEDIA_STAGED, .least = sizeof(work_media_staged), .entry = &work_media_staged_entry,
     .handle = content_bind_thunk_media_staged, .emits = content_bind_staged_emits, .emit_count = 3},
    {.kind = CBIND_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .handle = content_bind_thunk_unlocked, .emits = content_bind_wake_emits, .emit_count = 1},
    {.kind = CBIND_SLOT_MONITOR_UP, .least = sizeof(guest_monitor_up), .entry = &guest_monitor_up_entry,
     .handle = content_bind_thunk_monitor_up, .emits = content_bind_wake_emits, .emit_count = 1},
};

static const ev_fold content_bind_state_folds[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .least = sizeof(work_club_config_set), .entry = &work_club_config_set_entry,
     .fold = content_bind_state_thunk_config_set},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked),
     .entry = &work_guest_console_locked_entry, .fold = content_bind_state_thunk_locked},
    {.kind = CBIND_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = content_bind_state_thunk_unlocked},
    {.kind = CBIND_SLOT_MONITOR_UP, .least = sizeof(guest_monitor_up), .entry = &guest_monitor_up_entry,
     .fold = content_bind_state_thunk_monitor_up},
    {.kind = CBIND_SLOT_MONITOR_DOWN, .least = sizeof(guest_monitor_down), .entry = &guest_monitor_down_entry,
     .fold = content_bind_state_thunk_monitor_down},
    {.kind = WORK_CLUB_JOB_CONTENT, .least = sizeof(work_club_job_content), .entry = &work_club_job_content_entry,
     .fold = content_bind_state_thunk_job_content},
    {.kind = CBIND_SLOT_OUTCALL_ANSWERED, .least = sizeof(outcall_answered_headers), .entry = &outcall_answered_headers_entry,
     .fold = content_bind_state_thunk_answered},
    {.kind = WORK_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = content_bind_state_thunk_answered_old},
    {.kind = CBIND_SLOT_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = content_bind_state_thunk_want},
    {.kind = CBIND_SLOT_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = content_bind_state_thunk_go},
    {.kind = CBIND_SLOT_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = content_bind_state_thunk_result},
    {.kind = CBIND_SLOT_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = content_bind_state_thunk_done},
    {.kind = WORK_CONTENT_FAILED, .least = sizeof(work_content_failed), .entry = &work_content_failed_entry,
     .fold = content_bind_state_thunk_content_failed},
    {.kind = WORK_MEDIA_STAGE_WANTED, .least = sizeof(work_media_stage_wanted), .entry = &work_media_stage_wanted_entry,
     .fold = content_bind_state_thunk_stage_want},
    {.kind = WORK_MEDIA_STAGED, .least = sizeof(work_media_staged), .entry = &work_media_staged_entry,
     .fold = content_bind_state_thunk_media_staged},
    {.kind = WORK_RUN_WANTED, .least = sizeof(work_run_wanted), .entry = &work_run_wanted_entry,
     .fold = content_bind_state_thunk_run_wanted},
    {.kind = CBIND_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = content_bind_state_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = content_bind_state_thunk_started},
};

static const ev_selector content_bind_selectors[] = {
    {.name = "work.content_bind", .offset = 0, .bytes = sizeof(content_bind_state),
     .folds = content_bind_state_folds, .fold_count = sizeof content_bind_state_folds / sizeof content_bind_state_folds[0]},
};
static const ev_read content_bind_reads[] = {{.selector = "work.content_bind", .bytes = sizeof(content_bind_state)}};

const ev_module content_bind_module = {
    .name = "work.content_bind", .handlers = content_bind_handlers, .handler_count = 9,
    .reads = content_bind_reads, .read_count = 1, .selectors = content_bind_selectors, .selector_count = 1,
    .slots = content_bind_slots, .slot_count = 11, .state_bytes = sizeof(content_bind_state), .scratch_bytes = CBIND_SCRATCH_BYTES,
};

const content_bind_state *content_bind_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(content_bind_state));
}
bool content_bind_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CBIND_SLOT_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *content_bind_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CBIND_SLOT_OUTCALL_REQUEST, OUTCALL_REQUEST_HEADERS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool content_bind_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CBIND_SLOT_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool content_bind_emit_fail_detail(ev_out *out, const work_club_fail_detail *event) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_FAIL_DETAIL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool content_bind_emit_content_failed(ev_out *out, const work_content_failed *event) {
    unsigned char *payload = ev_reserve(out, WORK_CONTENT_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *content_bind_emit_content_bound(ev_out *out, const work_content_bound *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_CONTENT_BOUND, WORK_CONTENT_BOUND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
unsigned char *content_bind_emit_media_stage(ev_out *out, const work_media_stage_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_MEDIA_STAGE_WANTED, WORK_MEDIA_STAGE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool content_bind_emit_run_wanted(ev_out *out, const work_run_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
