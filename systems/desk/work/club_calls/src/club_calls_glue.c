#include <stddef.h>
#include <string.h>

#include "systems/desk/work/club_calls/src/club_calls_internal.h"

static void club_calls_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_tick(view, head, &event, out);
}
static void club_calls_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_started(view, head, &event, out);
}
static void club_calls_thunk_config_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_club_config_set event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_config_set(view, head, &event, out);
}
static void club_calls_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_go(view, head, &event, out);
}
static void club_calls_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered_headers event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_answered(view, head, &event, out);
}
static void club_calls_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_done(view, head, &event, out);
}
static void club_calls_thunk_run_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_run_ended(view, head, &event, out);
}
static void club_calls_thunk_content_failed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_content_failed event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_content_failed(view, head, &event, out);
}
static void club_calls_thunk_site_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_site_start_refused event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_site_refused(view, head, &event, out);
}
static void club_calls_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_rejected event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_rejected(view, head, &event, out);
}
static void club_calls_thunk_unlocked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_unlocked(view, head, &event, out);
}
static void club_calls_thunk_monitor_up(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_monitor_up event;
    memcpy(&event, payload, sizeof event);
    club_calls_on_monitor_up(view, head, &event, out);
}

static void club_calls_state_thunk_config_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_config_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    club_calls_state_on_config_set(state, head, &event, tail);
}
static void club_calls_state_thunk_hours_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_site_hours_set event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_hours_set(state, head, &event);
}
static void club_calls_state_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_locked(state, head, &event);
}
static void club_calls_state_thunk_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_unlocked(state, head, &event);
}
static void club_calls_state_thunk_monitor_up(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_up event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_monitor_up(state, head, &event);
}
static void club_calls_state_thunk_monitor_down(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_down event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_monitor_down(state, head, &event);
}
static void club_calls_state_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_want(state, head, &event);
}
static void club_calls_state_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_go(state, head, &event);
}
static void club_calls_state_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_result(state, head, &event);
}
static void club_calls_state_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_done(state, head, &event);
}
static void club_calls_state_thunk_job_claimed(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_job_claimed event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    club_calls_state_on_job_claimed(state, head, &event, tail);
}
static void club_calls_state_thunk_job_content(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_job_content event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    club_calls_state_on_job_content(state, head, &event, tail);
}
static void club_calls_state_thunk_fail_detail(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_fail_detail event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_fail_detail(state, head, &event);
}
static void club_calls_state_thunk_claim_done(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_claim_done event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_claim_done(state, head, &event);
}
static void club_calls_state_thunk_report_queued(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_report_queued event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    club_calls_state_on_report_queued(state, head, &event, tail);
}
static void club_calls_state_thunk_report_done(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_report_done event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_report_done(state, head, &event);
}
static void club_calls_state_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_wanted event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_run_wanted(state, head, &event);
}
static void club_calls_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_run_started(state, head, &event);
}
static void club_calls_state_thunk_gate_opened(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_opened event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_gate_opened(state, head, &event);
}
static void club_calls_state_thunk_rb_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_started event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_rb_started(state, head, &event);
}
static void club_calls_state_thunk_rb_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_ended event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    club_calls_state_on_rb_ended(state, head, &event, tail);
}
static void club_calls_state_thunk_frame(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_frame(state, head, &event);
}
static void club_calls_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_run_ended(state, head, &event);
}
static void club_calls_state_thunk_site_refused(void *state, const ev_head *head, const unsigned char *payload) {
    work_site_start_refused event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_site_refused(state, head, &event);
}
static void club_calls_state_thunk_stop_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_stop_wanted event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_stop_wanted(state, head, &event);
}
static void club_calls_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_tick(state, head, &event);
}
static void club_calls_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_wake(state, head, &event);
}
static void club_calls_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    club_calls_state_on_started(state, head, &event);
}

static const ev_entry *const club_calls_slots[] = {
    &clock_tick_entry, &clock_wake_entry, &outcall_want_entry, &outcall_go_entry, &outcall_result_entry,
    &outcall_done_entry, &outcall_request_headers_entry, &outcall_answered_headers_entry, &guest_console_unlocked_entry,
    &guest_monitor_up_entry, &guest_monitor_down_entry};
static const ev_emit club_calls_tick_emits[] = {
    {.kind = CLUB_SLOT_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = CLUB_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit club_calls_wake_emits[] = {{.kind = CLUB_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit club_calls_go_emits[] = {
    {.kind = CLUB_SLOT_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_headers_entry},
    {.kind = CLUB_SLOT_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry}};
static const ev_emit club_calls_answered_emits[] = {
    {.kind = WORK_CLUB_JOB_CLAIMED, .most = 1, .entry = &work_club_job_claimed_entry},
    {.kind = WORK_CLUB_JOB_CONTENT, .most = 1, .entry = &work_club_job_content_entry},
    {.kind = CLUB_SLOT_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry}};
static const ev_emit club_calls_done_emits[] = {
    {.kind = WORK_CLUB_CLAIM_DONE, .most = 1, .entry = &work_club_claim_done_entry},
    {.kind = WORK_CLUB_JOB_CONTENT, .most = 1, .entry = &work_club_job_content_entry},
    {.kind = WORK_RUN_WANTED, .most = 1, .entry = &work_run_wanted_entry},
    {.kind = WORK_CLUB_REPORT_QUEUED, .most = 1, .entry = &work_club_report_queued_entry},
    {.kind = WORK_CLUB_REPORT_DONE, .most = 1, .entry = &work_club_report_done_entry},
    {.kind = WORK_RUN_STOP_WANTED, .most = 1, .entry = &work_run_stop_wanted_entry},
    {.kind = CLUB_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit club_calls_report_emits[] = {
    {.kind = WORK_CLUB_REPORT_QUEUED, .most = 1, .entry = &work_club_report_queued_entry},
    {.kind = CLUB_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_handler club_calls_handlers[] = {
    {.kind = CLUB_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = club_calls_thunk_tick, .emits = club_calls_tick_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = club_calls_thunk_started, .emits = club_calls_wake_emits, .emit_count = 1},
    {.kind = WORK_CLUB_CONFIG_SET, .least = sizeof(work_club_config_set), .entry = &work_club_config_set_entry,
     .handle = club_calls_thunk_config_set, .emits = club_calls_wake_emits, .emit_count = 1},
    {.kind = CLUB_SLOT_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = club_calls_thunk_go, .emits = club_calls_go_emits, .emit_count = 2},
    {.kind = CLUB_SLOT_OUTCALL_ANSWERED, .least = sizeof(outcall_answered_headers), .entry = &outcall_answered_headers_entry,
     .handle = club_calls_thunk_answered, .emits = club_calls_answered_emits, .emit_count = 3},
    {.kind = CLUB_SLOT_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = club_calls_thunk_done, .emits = club_calls_done_emits, .emit_count = 7},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry,
     .handle = club_calls_thunk_run_ended, .emits = club_calls_report_emits, .emit_count = 2},
    {.kind = WORK_CONTENT_FAILED, .least = sizeof(work_content_failed), .entry = &work_content_failed_entry,
     .handle = club_calls_thunk_content_failed, .emits = club_calls_report_emits, .emit_count = 2},
    {.kind = WORK_SITE_START_REFUSED, .least = sizeof(work_site_start_refused), .entry = &work_site_start_refused_entry,
     .handle = club_calls_thunk_site_refused, .emits = club_calls_report_emits, .emit_count = 2},
    {.kind = WORK_REJECTED, .least = sizeof(work_rejected), .entry = &work_rejected_entry,
     .handle = club_calls_thunk_rejected, .emits = club_calls_report_emits, .emit_count = 2},
    {.kind = CLUB_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .handle = club_calls_thunk_unlocked, .emits = club_calls_wake_emits, .emit_count = 1},
    {.kind = CLUB_SLOT_MONITOR_UP, .least = sizeof(guest_monitor_up), .entry = &guest_monitor_up_entry,
     .handle = club_calls_thunk_monitor_up, .emits = club_calls_wake_emits, .emit_count = 1}};
static const ev_fold club_calls_state_folds[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .least = sizeof(work_club_config_set), .entry = &work_club_config_set_entry, .fold = club_calls_state_thunk_config_set},
    {.kind = WORK_SITE_HOURS_SET, .least = sizeof(work_site_hours_set), .entry = &work_site_hours_set_entry, .fold = club_calls_state_thunk_hours_set},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .fold = club_calls_state_thunk_locked},
    {.kind = CLUB_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .fold = club_calls_state_thunk_unlocked},
    {.kind = CLUB_SLOT_MONITOR_UP, .least = sizeof(guest_monitor_up), .entry = &guest_monitor_up_entry, .fold = club_calls_state_thunk_monitor_up},
    {.kind = CLUB_SLOT_MONITOR_DOWN, .least = sizeof(guest_monitor_down), .entry = &guest_monitor_down_entry, .fold = club_calls_state_thunk_monitor_down},
    {.kind = CLUB_SLOT_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry, .fold = club_calls_state_thunk_want},
    {.kind = CLUB_SLOT_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = club_calls_state_thunk_go},
    {.kind = CLUB_SLOT_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry, .fold = club_calls_state_thunk_result},
    {.kind = CLUB_SLOT_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry, .fold = club_calls_state_thunk_done},
    {.kind = WORK_CLUB_JOB_CLAIMED, .least = sizeof(work_club_job_claimed), .entry = &work_club_job_claimed_entry, .fold = club_calls_state_thunk_job_claimed},
    {.kind = WORK_CLUB_JOB_CONTENT, .least = sizeof(work_club_job_content), .entry = &work_club_job_content_entry, .fold = club_calls_state_thunk_job_content},
    {.kind = WORK_CLUB_FAIL_DETAIL, .least = sizeof(work_club_fail_detail), .entry = &work_club_fail_detail_entry, .fold = club_calls_state_thunk_fail_detail},
    {.kind = WORK_CLUB_CLAIM_DONE, .least = sizeof(work_club_claim_done), .entry = &work_club_claim_done_entry, .fold = club_calls_state_thunk_claim_done},
    {.kind = WORK_CLUB_REPORT_QUEUED, .least = sizeof(work_club_report_queued), .entry = &work_club_report_queued_entry,
     .fold = club_calls_state_thunk_report_queued},
    {.kind = WORK_CLUB_REPORT_DONE, .least = sizeof(work_club_report_done), .entry = &work_club_report_done_entry, .fold = club_calls_state_thunk_report_done},
    {.kind = WORK_RUN_WANTED, .least = sizeof(work_run_wanted), .entry = &work_run_wanted_entry, .fold = club_calls_state_thunk_run_wanted},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started), .entry = &work_run_started_entry, .fold = club_calls_state_thunk_run_started},
    {.kind = WORK_GATE_OPENED, .least = sizeof(work_gate_opened), .entry = &work_gate_opened_entry, .fold = club_calls_state_thunk_gate_opened},
    {.kind = WORK_READBACK_STARTED, .least = sizeof(work_readback_started), .entry = &work_readback_started_entry, .fold = club_calls_state_thunk_rb_started},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended), .entry = &work_readback_ended_entry, .fold = club_calls_state_thunk_rb_ended},
    {.kind = WORK_GUEST_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame), .entry = &work_guest_screen_frame_entry, .fold = club_calls_state_thunk_frame},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry, .fold = club_calls_state_thunk_run_ended},
    {.kind = WORK_SITE_START_REFUSED, .least = sizeof(work_site_start_refused), .entry = &work_site_start_refused_entry,
     .fold = club_calls_state_thunk_site_refused},
    {.kind = WORK_RUN_STOP_WANTED, .least = sizeof(work_run_stop_wanted), .entry = &work_run_stop_wanted_entry, .fold = club_calls_state_thunk_stop_wanted},
    {.kind = CLUB_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = club_calls_state_thunk_tick},
    {.kind = CLUB_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = club_calls_state_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = club_calls_state_thunk_started}};

static const ev_selector club_calls_selectors[] = {
    {.name = "work.club_calls", .offset = 0, .bytes = sizeof(club_calls_state),
     .folds = club_calls_state_folds, .fold_count = sizeof club_calls_state_folds / sizeof club_calls_state_folds[0]},
};
static const ev_read club_calls_reads[] = {{.selector = "work.club_calls", .bytes = sizeof(club_calls_state)}};
const ev_module club_calls_module = {
    .name = "work.club_calls", .handlers = club_calls_handlers, .handler_count = 12, .reads = club_calls_reads, .read_count = 1,
    .selectors = club_calls_selectors, .selector_count = 1, .slots = club_calls_slots, .slot_count = 11,
    .state_bytes = sizeof(club_calls_state), .scratch_bytes = CLUB_SCRATCH_BYTES,
};

const club_calls_state *club_calls_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(club_calls_state));
}
bool club_calls_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, CLUB_SLOT_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
unsigned char *club_calls_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CLUB_SLOT_OUTCALL_REQUEST, OUTCALL_REQUEST_HEADERS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
bool club_calls_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CLUB_SLOT_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
bool club_calls_emit_run_wanted(ev_out *out, const work_run_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
bool club_calls_emit_stop_wanted(ev_out *out, const work_run_stop_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_STOP_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
unsigned char *club_calls_emit_job_claimed(ev_out *out, const work_club_job_claimed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_JOB_CLAIMED, WORK_CLUB_JOB_CLAIMED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
unsigned char *club_calls_emit_job_content(ev_out *out, const work_club_job_content *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_JOB_CONTENT, WORK_CLUB_JOB_CONTENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
unsigned char *club_calls_emit_report_queued(ev_out *out, const work_club_report_queued *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_REPORT_QUEUED, WORK_CLUB_REPORT_QUEUED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
bool club_calls_emit_report_done(ev_out *out, const work_club_report_done *event) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_REPORT_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
bool club_calls_emit_claim_done(ev_out *out, const work_club_claim_done *event) {
    unsigned char *payload = ev_reserve(out, WORK_CLUB_CLAIM_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
