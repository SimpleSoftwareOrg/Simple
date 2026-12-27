#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_order/src/run_order_glue.h"

static void run_order_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_asked event;
    memcpy(&event, payload, sizeof event);
    run_order_on_asked(view, head, &event, out);
}

static void run_order_thunk_start_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_start_asked event;
    memcpy(&event, payload, sizeof event);
    run_order_on_start_asked(view, head, &event, out);
}

static void run_order_thunk_project_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_project_asked event;
    memcpy(&event, payload, sizeof event);
    run_order_on_project_asked(view, head, &event, out);
}

static void run_order_thunk_again_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_again_asked event;
    memcpy(&event, payload, sizeof event);
    run_order_on_again_asked(view, head, &event, out);
}

static void run_order_thunk_agent_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_agent_read event;
    memcpy(&event, payload, sizeof event);
    run_order_on_agent_read(view, head, &event, out);
}

static void run_order_thunk_pull_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_pull_seen event;
    memcpy(&event, payload, sizeof event);
    run_order_on_pull_seen(view, head, &event, out);
}

static const ev_emit run_order_asked_emits[] = {
    {.kind = RUN_ANSWERED, .most = 1, .entry = &run_answered_entry},
    {.kind = RUN_PROJECT_SET, .most = 1, .entry = &run_project_set_entry},
    {.kind = RUN_LIMITS_SET, .most = 1, .entry = &run_limits_set_entry},
    {.kind = RUN_PLACE_SET, .most = 1, .entry = &run_place_set_entry},
    {.kind = RUN_BRIEF_WANTED, .most = 1, .entry = &run_brief_wanted_entry},
    {.kind = RUN_CONTAINER_STOP, .most = 1, .entry = &run_container_stop_entry},
    {.kind = RUN_PUBLISH_WANTED, .most = 1, .entry = &run_publish_wanted_entry},
    {.kind = RUN_DISCARD_WANTED, .most = 1, .entry = &run_discard_wanted_entry},
    {.kind = RUN_ISSUES_WANTED, .most = 1, .entry = &run_issues_wanted_entry},
};

static const ev_emit run_order_start_asked_emits[] = {
    {.kind = RUN_ANSWERED, .most = 1, .entry = &run_answered_entry},
    {.kind = RUN_PROJECT_SET, .most = 1, .entry = &run_project_set_entry},
    {.kind = RUN_LIMITS_SET, .most = 1, .entry = &run_limits_set_entry},
    {.kind = RUN_PLACE_SET, .most = 1, .entry = &run_place_set_entry},
    {.kind = RUN_BRIEF_WANTED, .most = 1, .entry = &run_brief_wanted_entry},
};

static const ev_emit run_order_again_asked_emits[] = {
    {.kind = RUN_ANSWERED, .most = 1, .entry = &run_answered_entry},
    {.kind = RUN_FOLLOWS, .most = 1, .entry = &run_follows_entry},
    {.kind = RUN_PROJECT_SET, .most = 1, .entry = &run_project_set_entry},
    {.kind = RUN_LIMITS_SET, .most = 1, .entry = &run_limits_set_entry},
    {.kind = RUN_PLACE_SET, .most = 1, .entry = &run_place_set_entry},
    {.kind = RUN_BRIEF_WANTED, .most = 1, .entry = &run_brief_wanted_entry},
};

static const ev_emit run_order_agent_read_emits[] = {
    {.kind = RUN_LIMITS_REACHED, .most = 1, .entry = &run_limits_reached_entry},
    {.kind = RUN_CONTAINER_STOP, .most = 1, .entry = &run_container_stop_entry},
};

static const ev_emit run_order_pull_seen_emits[] = {
    {.kind = RUN_DISCARD_WANTED, .most = 1, .entry = &run_discard_wanted_entry},
};

static const ev_handler run_order_handlers[] = {
    {.kind = RUN_ASKED, .least = sizeof(run_asked), .entry = &run_asked_entry,
     .handle = run_order_thunk_asked, .emits = run_order_asked_emits,
     .emit_count = sizeof run_order_asked_emits / sizeof run_order_asked_emits[0]},
    {.kind = RUN_START_ASKED, .least = sizeof(run_start_asked), .entry = &run_start_asked_entry,
     .handle = run_order_thunk_start_asked, .emits = run_order_start_asked_emits,
     .emit_count = sizeof run_order_start_asked_emits / sizeof run_order_start_asked_emits[0]},
    {.kind = RUN_PROJECT_ASKED, .least = sizeof(run_project_asked), .entry = &run_project_asked_entry,
     .handle = run_order_thunk_project_asked, .emits = run_order_start_asked_emits,
     .emit_count = sizeof run_order_start_asked_emits / sizeof run_order_start_asked_emits[0]},
    {.kind = RUN_AGAIN_ASKED, .least = sizeof(run_again_asked), .entry = &run_again_asked_entry,
     .handle = run_order_thunk_again_asked, .emits = run_order_again_asked_emits,
     .emit_count = sizeof run_order_again_asked_emits / sizeof run_order_again_asked_emits[0]},
    {.kind = RUN_AGENT_READ, .least = sizeof(run_agent_read), .entry = &run_agent_read_entry,
     .handle = run_order_thunk_agent_read, .emits = run_order_agent_read_emits,
     .emit_count = sizeof run_order_agent_read_emits / sizeof run_order_agent_read_emits[0]},
    {.kind = RUN_PULL_SEEN, .least = sizeof(run_pull_seen), .entry = &run_pull_seen_entry,
     .handle = run_order_thunk_pull_seen, .emits = run_order_pull_seen_emits,
     .emit_count = sizeof run_order_pull_seen_emits / sizeof run_order_pull_seen_emits[0]},
};

static const ev_read run_order_reads[] = {
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
    {.selector = "run.issues", .bytes = sizeof(run_issues_book)},
    {.selector = "run.screen", .bytes = sizeof(run_view)},
    {.selector = "factory.projects", .bytes = sizeof(project_book)},
};

const ev_module run_order_module = {
    .name = "run.order",
    .handlers = run_order_handlers,
    .handler_count = sizeof run_order_handlers / sizeof run_order_handlers[0],
    .reads = run_order_reads,
    .read_count = sizeof run_order_reads / sizeof run_order_reads[0],
};

const run_ledger_book *run_order_read_ledger(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_ledger_book));
}

const run_issues_book *run_order_read_issues(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_issues_book));
}

const run_view *run_order_read_screen(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(run_view));
}

const project_book *run_order_read_projects(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(project_book));
}

bool run_order_emit_answered(ev_out *out, const run_answered *event) {
    unsigned char *payload = ev_reserve(out, RUN_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_order_emit_follows(ev_out *out, const run_follows *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_FOLLOWS, RUN_FOLLOWS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_order_emit_limits(ev_out *out, const run_limits_set *event) {
    unsigned char *payload = ev_reserve(out, RUN_LIMITS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_place(ev_out *out, const run_place_set *event) {
    unsigned char *payload = ev_reserve(out, RUN_PLACE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_project(ev_out *out, const run_project_set *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROJECT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_reached(ev_out *out, const run_limits_reached *event) {
    unsigned char *payload = ev_reserve(out, RUN_LIMITS_REACHED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_brief(ev_out *out, const run_brief_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_stop(ev_out *out, const run_container_stop *event) {
    unsigned char *payload = ev_reserve(out, RUN_CONTAINER_STOP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_order_emit_publish(ev_out *out, const run_publish_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_PUBLISH_WANTED, RUN_PUBLISH_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_order_emit_discard(ev_out *out, const run_discard_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_DISCARD_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_order_emit_issues(ev_out *out, const run_issues_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_ISSUES_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
