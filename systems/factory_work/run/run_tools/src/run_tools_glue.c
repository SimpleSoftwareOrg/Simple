#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

static void run_tools_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    run_tools_on_call_asked(view, head, &event, out);
}

static void run_tools_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_answered event;
    memcpy(&event, payload, sizeof event);
    run_tools_on_answered(view, head, &event, out);
}

static void run_tools_thunk_show_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_show_read event;
    memcpy(&event, payload, sizeof event);
    run_tools_on_show_read(view, head, &event, out);
}

static void run_tools_thunk_said_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_said_read event;
    memcpy(&event, payload, sizeof event);
    run_tools_on_said_read(view, head, &event, out);
}

static void run_tools_waits_thunk_call_asked(void *state, const ev_head *head, const unsigned char *payload) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_call_asked(state, head, &event);
}

static void run_tools_waits_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_asked event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_asked(state, head, &event);
}

static void run_tools_waits_thunk_start_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_start_asked event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_start_asked(state, head, &event);
}

static void run_tools_waits_thunk_project_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_project_asked event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_project_asked(state, head, &event);
}

static void run_tools_waits_thunk_again_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_again_asked event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_again_asked(state, head, &event);
}

static void run_tools_waits_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    run_answered event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_answered(state, head, &event);
}

static void run_tools_waits_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_tools_waits_on_started(state, head, &event);
}

static void run_tools_patch_thunk_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_tools_patch_on_ready(state, head, &event, tail);
}

static const ev_emit run_tools_call_asked_emits[] = {
    {.kind = RUN_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = RUN_ASKED, .most = 1, .entry = &run_asked_entry},
    {.kind = RUN_START_ASKED, .most = 1, .entry = &run_start_asked_entry},
    {.kind = RUN_PROJECT_ASKED, .most = 1, .entry = &run_project_asked_entry},
    {.kind = RUN_AGAIN_ASKED, .most = 1, .entry = &run_again_asked_entry},
    {.kind = RUN_SHOW_READ, .most = 1, .entry = &run_show_read_entry},
    {.kind = RUN_SAID_READ, .most = 1, .entry = &run_said_read_entry},
    {.kind = RUN_LIST_ASKED, .most = 1, .entry = &run_list_asked_entry},
};

static const ev_emit run_tools_answered_emits[] = {
    {.kind = RUN_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit run_tools_show_read_emits[] = {
    {.kind = RUN_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler run_tools_handlers[] = {
    {.kind = RUN_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = run_tools_thunk_call_asked, .emits = run_tools_call_asked_emits,
     .emit_count = sizeof run_tools_call_asked_emits / sizeof run_tools_call_asked_emits[0]},
    {.kind = RUN_ANSWERED, .least = sizeof(run_answered), .entry = &run_answered_entry,
     .handle = run_tools_thunk_answered, .emits = run_tools_answered_emits,
     .emit_count = sizeof run_tools_answered_emits / sizeof run_tools_answered_emits[0]},
    {.kind = RUN_SHOW_READ, .least = sizeof(run_show_read), .entry = &run_show_read_entry,
     .handle = run_tools_thunk_show_read, .emits = run_tools_show_read_emits,
     .emit_count = sizeof run_tools_show_read_emits / sizeof run_tools_show_read_emits[0]},
    {.kind = RUN_SAID_READ, .least = sizeof(run_said_read), .entry = &run_said_read_entry,
     .handle = run_tools_thunk_said_read, .emits = run_tools_show_read_emits,
     .emit_count = sizeof run_tools_show_read_emits / sizeof run_tools_show_read_emits[0]},
};

static const ev_fold run_tools_waits_folds[] = {
    {.kind = RUN_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .fold = run_tools_waits_thunk_call_asked},
    {.kind = RUN_ASKED, .least = sizeof(run_asked), .entry = &run_asked_entry, .fold = run_tools_waits_thunk_asked},
    {.kind = RUN_START_ASKED, .least = sizeof(run_start_asked), .entry = &run_start_asked_entry,
     .fold = run_tools_waits_thunk_start_asked},
    {.kind = RUN_PROJECT_ASKED, .least = sizeof(run_project_asked), .entry = &run_project_asked_entry,
     .fold = run_tools_waits_thunk_project_asked},
    {.kind = RUN_AGAIN_ASKED, .least = sizeof(run_again_asked), .entry = &run_again_asked_entry,
     .fold = run_tools_waits_thunk_again_asked},
    {.kind = RUN_ANSWERED, .least = sizeof(run_answered), .entry = &run_answered_entry,
     .fold = run_tools_waits_thunk_answered},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_tools_waits_thunk_started},
};

static const ev_fold run_tools_patch_folds[] = {
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry,
     .fold = run_tools_patch_thunk_ready},
};

static const ev_selector run_tools_selectors[] = {
    {.name = "run.tool.waits", .offset = offsetof(run_tools_state, waits), .bytes = sizeof(run_tools_waits),
     .folds = run_tools_waits_folds, .fold_count = sizeof run_tools_waits_folds / sizeof run_tools_waits_folds[0]},
    {.name = "run.tool.patch", .offset = offsetof(run_tools_state, patch), .bytes = sizeof(run_tools_patch),
     .folds = run_tools_patch_folds, .fold_count = sizeof run_tools_patch_folds / sizeof run_tools_patch_folds[0]},
};

static const ev_read run_tools_reads[] = {
    {.selector = "run.tool.waits", .bytes = sizeof(run_tools_waits)},
    {.selector = "run.tool.patch", .bytes = sizeof(run_tools_patch)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
    {.selector = "run.issues", .bytes = sizeof(run_issues_book)},
    {.selector = "run.screen", .bytes = sizeof(run_view)},
    {.selector = "run.disk", .bytes = sizeof(run_disk_state)},
    {.selector = "factory.projects", .bytes = sizeof(project_book)},
    {.selector = "run.lists", .bytes = sizeof(run_lists_table)},
};

const ev_module run_tools_module = {
    .name = "run.tools",
    .handlers = run_tools_handlers,
    .handler_count = sizeof run_tools_handlers / sizeof run_tools_handlers[0],
    .reads = run_tools_reads,
    .read_count = sizeof run_tools_reads / sizeof run_tools_reads[0],
    .selectors = run_tools_selectors,
    .selector_count = sizeof run_tools_selectors / sizeof run_tools_selectors[0],
    .state_bytes = sizeof(run_tools_state),
    .scratch_bytes = sizeof(run_tools_scratch),
};

const run_tools_waits *run_tools_read_waits(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_tools_waits));
}

const run_tools_patch *run_tools_read_patch(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_tools_patch));
}

const run_ledger_book *run_tools_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(run_ledger_book));
}

const run_issues_book *run_tools_read_issues(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(run_issues_book));
}

const run_view *run_tools_read_screen(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(run_view));
}

const run_disk_state *run_tools_read_disk(const ev_view *view) {
    return ev_view_state(view, 5, sizeof(run_disk_state));
}

const project_book *run_tools_read_projects(const ev_view *view) {
    return ev_view_state(view, 6, sizeof(project_book));
}

const run_lists_table *run_tools_read_lists(const ev_view *view) {
    return ev_view_state(view, 7, sizeof(run_lists_table));
}

unsigned char *run_tools_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_tools_emit_asked(ev_out *out, const run_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_tools_emit_list_asked(ev_out *out, const run_list_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_LIST_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_tools_emit_start(ev_out *out, const run_start_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_START_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_tools_emit_project(ev_out *out, const run_project_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROJECT_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_tools_emit_again(ev_out *out, const run_again_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_AGAIN_ASKED, RUN_AGAIN_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_tools_emit_show(ev_out *out, const run_show_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_SHOW_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_tools_emit_said(ev_out *out, const run_said_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_SAID_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
