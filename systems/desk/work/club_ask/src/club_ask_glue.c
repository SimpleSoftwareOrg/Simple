#include <string.h>

#include "systems/desk/work/club_ask/src/club_ask_internal.h"

static void club_ask_thunk_question(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_yes_wanted event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_question(view, head, &event, out);
}

static void club_ask_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_go(view, head, &event, out);
}

static void club_ask_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered_headers event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_answered(view, head, &event, out);
}

static void club_ask_thunk_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_done(view, head, &event, out);
}

static void club_ask_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_tick(view, head, &event, out);
}

static void club_ask_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    club_ask_on_started(view, head, &event, out);
}

static void club_ask_state_thunk_config(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_config_set event;
    memcpy(&event, payload, sizeof event);
    const ev_bytes tail = {.bytes = payload + sizeof event, .len = head->len - WORK_CLUB_CONFIG_SET_BYTES};
    club_ask_state_on_config(state, &event, tail);
}

static void club_ask_state_thunk_job(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_job_content event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_job(state, &event);
}

static void club_ask_state_thunk_terms(void *state, const ev_head *head, const unsigned char *payload) {
    work_club_terms event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_terms(state, &event);
}

static void club_ask_state_thunk_question(void *state, const ev_head *head, const unsigned char *payload) {
    work_yes_wanted event;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_question(state, head, &event);
}

static void club_ask_state_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_want(state, &event);
}

static void club_ask_state_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_go(state, head, &event);
}

static void club_ask_state_thunk_answer(void *state, const ev_head *head, const unsigned char *payload) {
    work_yes_answered event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_answer(state, &event);
}

static void club_ask_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_run_ended(state, &event);
}

static void club_ask_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_tick(state, &event);
}

static void club_ask_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    club_ask_state_on_wake(state, &event);
}

static void club_ask_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    club_ask_state_on_started(state);
}

static const ev_entry *const club_ask_slots[] = {
    &clock_tick_entry, &clock_wake_entry, &outcall_want_entry, &outcall_go_entry,
    &outcall_result_entry, &outcall_done_entry, &outcall_request_headers_entry, &outcall_answered_headers_entry,
};

static const ev_emit club_ask_question_emits[] = {
    {.kind = WORK_CLUB_ANSWER, .most = 1, .entry = &work_club_answer_entry},
    {.kind = CLUB_ASK_SLOT_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = CLUB_ASK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit club_ask_go_emits[] = {
    {.kind = CLUB_ASK_SLOT_REQUEST, .most = 1, .entry = &outcall_request_headers_entry},
    {.kind = CLUB_ASK_SLOT_RESULT, .most = 1, .entry = &outcall_result_entry},
};
static const ev_emit club_ask_answered_emits[] = {
    {.kind = CLUB_ASK_SLOT_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = WORK_CLUB_ANSWER, .most = 1, .entry = &work_club_answer_entry},
};
static const ev_emit club_ask_tick_emits[] = {
    {.kind = WORK_CLUB_ANSWER, .most = 1, .entry = &work_club_answer_entry},
    {.kind = CLUB_ASK_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit club_ask_no_emits[] = {{.kind = WORK_CLUB_ANSWER, .most = 1, .entry = &work_club_answer_entry}};

static const ev_handler club_ask_handlers[] = {
    {.kind = WORK_CLUB_QUESTION, .least = sizeof(work_yes_wanted), .entry = &work_club_question_entry,
     .handle = club_ask_thunk_question, .emits = club_ask_question_emits, .emit_count = 3},
    {.kind = CLUB_ASK_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = club_ask_thunk_go, .emits = club_ask_go_emits, .emit_count = 2},
    {.kind = CLUB_ASK_SLOT_ANSWERED, .least = sizeof(outcall_answered_headers), .entry = &outcall_answered_headers_entry,
     .handle = club_ask_thunk_answered, .emits = club_ask_answered_emits, .emit_count = 2},
    {.kind = CLUB_ASK_SLOT_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = club_ask_thunk_done, .emits = club_ask_no_emits, .emit_count = 1},
    {.kind = CLUB_ASK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = club_ask_thunk_tick, .emits = club_ask_tick_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = club_ask_thunk_started, .emits = club_ask_no_emits, .emit_count = 1},
};

static const ev_fold club_ask_state_folds[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .least = sizeof(work_club_config_set), .entry = &work_club_config_set_entry, .fold = club_ask_state_thunk_config},
    {.kind = WORK_CLUB_JOB_CONTENT, .least = sizeof(work_club_job_content), .entry = &work_club_job_content_entry, .fold = club_ask_state_thunk_job},
    {.kind = WORK_CLUB_TERMS, .least = sizeof(work_club_terms), .entry = &work_club_terms_entry, .fold = club_ask_state_thunk_terms},
    {.kind = WORK_CLUB_QUESTION, .least = sizeof(work_yes_wanted), .entry = &work_club_question_entry, .fold = club_ask_state_thunk_question},
    {.kind = CLUB_ASK_SLOT_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry, .fold = club_ask_state_thunk_want},
    {.kind = CLUB_ASK_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = club_ask_state_thunk_go},
    {.kind = WORK_CLUB_ANSWER, .least = sizeof(work_yes_answered), .entry = &work_club_answer_entry, .fold = club_ask_state_thunk_answer},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry, .fold = club_ask_state_thunk_run_ended},
    {.kind = CLUB_ASK_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = club_ask_state_thunk_tick},
    {.kind = CLUB_ASK_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = club_ask_state_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = club_ask_state_thunk_started},
};

static const ev_selector club_ask_selectors[] = {
    {.name = "work.club_ask", .offset = 0, .bytes = sizeof(club_ask_state),
     .folds = club_ask_state_folds, .fold_count = sizeof club_ask_state_folds / sizeof club_ask_state_folds[0]},
};

static const ev_read club_ask_reads[] = {{.selector = "work.club_ask", .bytes = sizeof(club_ask_state)}};

const ev_module club_ask_module = {
    .name = "work.club_ask",
    .handlers = club_ask_handlers,
    .handler_count = sizeof club_ask_handlers / sizeof club_ask_handlers[0],
    .reads = club_ask_reads,
    .read_count = 1,
    .selectors = club_ask_selectors,
    .selector_count = 1,
    .slots = club_ask_slots,
    .slot_count = sizeof club_ask_slots / sizeof club_ask_slots[0],
    .state_bytes = sizeof(club_ask_state),
    .scratch_bytes = CLUB_ASK_SCRATCH_BYTES,
};

const club_ask_state *club_ask_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(club_ask_state));
}

bool club_ask_emit(ev_out *out, uint16_t kind, ev_bytes fixed, ev_bytes tail) {
    unsigned char *payload = ev_reserve(out, kind, fixed.len + tail.len);
    if (payload == NULL) return false;
    memcpy(payload, fixed.bytes, fixed.len);
    if (tail.len > 0u) memcpy(payload + fixed.len, tail.bytes, tail.len);
    ev_commit(out);
    return true;
}
