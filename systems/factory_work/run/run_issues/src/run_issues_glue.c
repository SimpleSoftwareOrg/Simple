#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_issues/src/run_issues_glue.h"

static void run_issues_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_boot(view, head, &event, out);
}

static void run_issues_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    run_issues_wanted event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_wanted(view, head, &event, out);
}

static void run_issues_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_stored(view, head, &event, out);
}

static void run_issues_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_exited(view, head, &event, out);
}

static void run_issues_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_killed(view, head, &event, out);
}

static void run_issues_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_timed_out(view, head, &event, out);
}

static void run_issues_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_unknown(view, head, &event, out);
}

static void run_issues_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_start_refused(view, head, &event, out);
}

static void run_issues_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_refused(view, head, &event, out);
}

static void run_issues_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_lost(view, head, &event, out);
}

static void run_issues_thunk_lists(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_list_asked event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_lists(view, head, &event, out);
}

static void run_issues_thunk_check(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_list_check event;
    memcpy(&event, payload, sizeof event);
    run_issues_on_check(view, head, &event, out);
}

static void run_issues_book_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_issues_wanted event;
    memcpy(&event, payload, sizeof event);
    run_issues_book_on_wanted(state, head, &event);
}

static void run_issues_book_thunk_listed(void *state, const ev_head *head, const unsigned char *payload) {
    run_issues_listed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_issues_book_on_listed(state, head, &event, tail);
}

static void run_issues_book_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_issues_failed event;
    memcpy(&event, payload, sizeof event);
    run_issues_book_on_failed(state, head, &event);
}

static void run_issues_book_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_issues_book_on_exited(state, head, &event);
}

static void run_issues_lists_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_list_asked event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_asked(state, head, &event);
}

static void run_issues_lists_thunk_issues(void *state, const ev_head *head, const unsigned char *payload) {
    run_project_issues event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_issues_lists_on_issues(state, head, &event, tail);
}

static void run_issues_lists_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_stored(state, head, &event);
}

static void run_issues_lists_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_exited(state, head, &event);
}

static void run_issues_lists_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_killed(state, head, &event);
}

static void run_issues_lists_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_timed_out(state, head, &event);
}

static void run_issues_lists_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_unknown(state, head, &event);
}

static void run_issues_lists_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_start_refused(state, head, &event);
}

static void run_issues_lists_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_refused(state, head, &event);
}

static void run_issues_lists_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_issues_lists_on_lost(state, head, &event);
}

static const ev_emit run_issues_check_emits[] = {
    {.kind = RUN_PROJECT_ISSUES, .most = 1, .entry = &run_project_issues_entry},
};

static const ev_emit run_issues_boot_emits[] = {
    {.kind = RUN_ISSUES_WANTED, .most = 1, .entry = &run_issues_wanted_entry},
};

static const ev_emit run_issues_wanted_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_issues_stored_emits[] = {
    {.kind = RUN_ISSUES_LISTED, .most = 1, .entry = &run_issues_listed_entry},
};

static const ev_emit run_issues_exited_emits[] = {
    {.kind = RUN_ISSUES_LISTED, .most = 1, .entry = &run_issues_listed_entry},
    {.kind = RUN_ISSUES_FAILED, .most = 1, .entry = &run_issues_failed_entry},
    {.kind = RUN_PROJECT_ISSUES, .most = 1, .entry = &run_project_issues_entry},
    {.kind = RUN_LIST_CHECK, .most = 1, .entry = &run_list_check_entry},
};

static const ev_emit run_issues_end_emits[] = {
    {.kind = RUN_ISSUES_FAILED, .most = 1, .entry = &run_issues_failed_entry},
    {.kind = RUN_PROJECT_ISSUES, .most = 1, .entry = &run_project_issues_entry},
};

static const ev_handler run_issues_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_issues_thunk_boot, .emits = run_issues_boot_emits,
     .emit_count = sizeof run_issues_boot_emits / sizeof run_issues_boot_emits[0]},
    {.kind = RUN_ISSUES_WANTED, .least = sizeof(run_issues_wanted), .entry = &run_issues_wanted_entry,
     .handle = run_issues_thunk_wanted, .emits = run_issues_wanted_emits,
     .emit_count = sizeof run_issues_wanted_emits / sizeof run_issues_wanted_emits[0]},
    {.kind = RUN_LIST_ASKED, .least = sizeof(run_list_asked), .entry = &run_list_asked_entry,
     .handle = run_issues_thunk_lists, .emits = run_issues_wanted_emits,
     .emit_count = sizeof run_issues_wanted_emits / sizeof run_issues_wanted_emits[0]},
    {.kind = RUN_LIST_CHECK, .least = sizeof(run_list_check), .entry = &run_list_check_entry,
     .handle = run_issues_thunk_check, .emits = run_issues_check_emits,
     .emit_count = sizeof run_issues_check_emits / sizeof run_issues_check_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_issues_thunk_stored, .emits = run_issues_stored_emits,
     .emit_count = sizeof run_issues_stored_emits / sizeof run_issues_stored_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_issues_thunk_exited, .emits = run_issues_exited_emits,
     .emit_count = sizeof run_issues_exited_emits / sizeof run_issues_exited_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_issues_thunk_killed, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_issues_thunk_timed_out, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_issues_thunk_unknown, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_issues_thunk_start_refused, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_issues_thunk_refused, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_issues_thunk_lost, .emits = run_issues_end_emits,
     .emit_count = sizeof run_issues_end_emits / sizeof run_issues_end_emits[0]},
};

static const ev_fold run_issues_book_folds[] = {
    {.kind = RUN_ISSUES_WANTED, .least = sizeof(run_issues_wanted), .entry = &run_issues_wanted_entry,
     .fold = run_issues_book_thunk_wanted},
    {.kind = RUN_ISSUES_LISTED, .least = sizeof(run_issues_listed), .entry = &run_issues_listed_entry,
     .fold = run_issues_book_thunk_listed},
    {.kind = RUN_ISSUES_FAILED, .least = sizeof(run_issues_failed), .entry = &run_issues_failed_entry,
     .fold = run_issues_book_thunk_failed},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_issues_book_thunk_exited},
};

static const ev_fold run_issues_lists_folds[] = {
    {.kind = RUN_LIST_ASKED, .least = sizeof(run_list_asked), .entry = &run_list_asked_entry,
     .fold = run_issues_lists_thunk_asked},
    {.kind = RUN_PROJECT_ISSUES, .least = sizeof(run_project_issues), .entry = &run_project_issues_entry,
     .fold = run_issues_lists_thunk_issues},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_issues_lists_thunk_stored},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_issues_lists_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_issues_lists_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_issues_lists_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_issues_lists_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_issues_lists_thunk_start_refused},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_issues_lists_thunk_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_issues_lists_thunk_lost},
};

static const ev_selector run_issues_selectors[] = {
    {.name = "run.issues", .offset = offsetof(run_issues_state, book), .bytes = sizeof(run_issues_book),
     .folds = run_issues_book_folds, .fold_count = sizeof run_issues_book_folds / sizeof run_issues_book_folds[0]},
    {.name = "run.lists", .offset = offsetof(run_issues_state, lists), .bytes = sizeof(run_lists_table),
     .folds = run_issues_lists_folds, .fold_count = sizeof run_issues_lists_folds / sizeof run_issues_lists_folds[0]},
};

static const ev_read run_issues_reads[] = {
    {.selector = "run.issues", .bytes = sizeof(run_issues_book)},
    {.selector = "run.lists", .bytes = sizeof(run_lists_table)},
};

const ev_module run_issues_module = {
    .name = "run.issues",
    .handlers = run_issues_handlers,
    .handler_count = sizeof run_issues_handlers / sizeof run_issues_handlers[0],
    .reads = run_issues_reads,
    .read_count = sizeof run_issues_reads / sizeof run_issues_reads[0],
    .selectors = run_issues_selectors,
    .selector_count = sizeof run_issues_selectors / sizeof run_issues_selectors[0],
    .state_bytes = sizeof(run_issues_state),
    .scratch_bytes = sizeof(run_issues_room),
};

const run_issues_book *run_issues_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_issues_book));
}

const run_lists_table *run_issues_read_lists(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_lists_table));
}

unsigned char *run_issues_emit_project(ev_out *out, const run_project_issues *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_PROJECT_ISSUES, RUN_PROJECT_ISSUES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_issues_emit_want(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_issues_emit_listed(ev_out *out, const run_issues_listed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_ISSUES_LISTED, RUN_ISSUES_LISTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_issues_emit_check(ev_out *out, const run_list_check *event) {
    unsigned char *payload = ev_reserve(out, RUN_LIST_CHECK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_issues_emit_failed(ev_out *out, const run_issues_failed *event) {
    unsigned char *payload = ev_reserve(out, RUN_ISSUES_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_issues_emit_ask(ev_out *out, const run_issues_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_ISSUES_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
