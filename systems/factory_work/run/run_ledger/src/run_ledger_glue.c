#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_ledger/src/run_ledger_glue.h"

static void run_ledger_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    run_answered event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_answered(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_limits_set(void *state, const ev_head *head, const unsigned char *payload) {
    run_limits_set event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_limits_set(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_limits_reached(void *state, const ev_head *head, const unsigned char *payload) {
    run_limits_reached event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_limits_reached(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_brief_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_wanted event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_brief_wanted(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_brief_titled(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_titled event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_brief_titled(state, head, &event, tail);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_clone_based(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_based event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_clone_based(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_proc_started(void *state, const ev_head *head, const unsigned char *payload) {
    proc_started event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_proc_started(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_brief_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_failed event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_brief_failed(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_clone_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_failed event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_clone_failed(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_refused(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_agent_usage(void *state, const ev_head *head, const unsigned char *payload) {
    run_agent_usage event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_agent_usage(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_agent_ended(void *state, const ev_head *head, const unsigned char *payload) {
    run_agent_ended event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_agent_ended(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_patch_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_patch_ready(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_report_read(void *state, const ev_head *head, const unsigned char *payload) {
    run_report_read event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_report_read(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_patch_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_failed event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_patch_failed(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_publish_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_publish_wanted event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_publish_wanted(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_published(void *state, const ev_head *head, const unsigned char *payload) {
    run_published event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_published(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_publish_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_publish_failed event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_publish_failed(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_pull_seen(void *state, const ev_head *head, const unsigned char *payload) {
    run_pull_seen event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_pull_seen(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_pull_merge(void *state, const ev_head *head, const unsigned char *payload) {
    run_pull_merge event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_pull_merge(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_discard_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_discard_wanted event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_discard_wanted(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_discarded(void *state, const ev_head *head, const unsigned char *payload) {
    run_discarded event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_discarded(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_limit(void *state, const ev_head *head, const unsigned char *payload) {
    run_limit event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_limit(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_blob_close(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_close event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_blob_close(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static void run_ledger_book_thunk_said(void *state, const ev_head *head, const unsigned char *payload) {
    run_said_ready event;
    memcpy(&event, payload, sizeof event);
    uint64_t places = run_ledger_places(state);
    run_ledger_book_on_said(state, head, &event);
    run_ledger_stamp(state, places, head);
}

static const ev_fold run_ledger_book_folds[] = {
    {.kind = RUN_LIMIT, .least = sizeof(run_limit), .entry = &run_limit_entry, .fold = run_ledger_book_thunk_limit},
    {.kind = RUN_ANSWERED, .least = sizeof(run_answered), .entry = &run_answered_entry,
     .fold = run_ledger_book_thunk_answered},
    {.kind = RUN_LIMITS_SET, .least = sizeof(run_limits_set), .entry = &run_limits_set_entry,
     .fold = run_ledger_book_thunk_limits_set},
    {.kind = RUN_LIMITS_REACHED, .least = sizeof(run_limits_reached), .entry = &run_limits_reached_entry,
     .fold = run_ledger_book_thunk_limits_reached},
    {.kind = RUN_BRIEF_WANTED, .least = sizeof(run_brief_wanted), .entry = &run_brief_wanted_entry,
     .fold = run_ledger_book_thunk_brief_wanted},
    {.kind = RUN_BRIEF_TITLED, .least = sizeof(run_brief_titled), .entry = &run_brief_titled_entry,
     .fold = run_ledger_book_thunk_brief_titled},
    {.kind = RUN_CLONE_BASED, .least = sizeof(run_clone_based), .entry = &run_clone_based_entry,
     .fold = run_ledger_book_thunk_clone_based},
    {.kind = RUN_PROC_STARTED, .least = sizeof(proc_started), .entry = &proc_started_entry,
     .fold = run_ledger_book_thunk_proc_started},
    {.kind = RUN_BRIEF_FAILED, .least = sizeof(run_brief_failed), .entry = &run_brief_failed_entry,
     .fold = run_ledger_book_thunk_brief_failed},
    {.kind = RUN_CLONE_FAILED, .least = sizeof(run_clone_failed), .entry = &run_clone_failed_entry,
     .fold = run_ledger_book_thunk_clone_failed},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_ledger_book_thunk_refused},
    {.kind = RUN_AGENT_USAGE, .least = sizeof(run_agent_usage), .entry = &run_agent_usage_entry,
     .fold = run_ledger_book_thunk_agent_usage},
    {.kind = RUN_AGENT_ENDED, .least = sizeof(run_agent_ended), .entry = &run_agent_ended_entry,
     .fold = run_ledger_book_thunk_agent_ended},
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry,
     .fold = run_ledger_book_thunk_patch_ready},
    {.kind = RUN_REPORT_READ, .least = sizeof(run_report_read), .entry = &run_report_read_entry,
     .fold = run_ledger_book_thunk_report_read},
    {.kind = RUN_PATCH_FAILED, .least = sizeof(run_patch_failed), .entry = &run_patch_failed_entry,
     .fold = run_ledger_book_thunk_patch_failed},
    {.kind = RUN_IO_BLOB_CLOSE, .least = sizeof(io_blob_close), .entry = &io_blob_close_entry,
     .fold = run_ledger_book_thunk_blob_close},
    {.kind = RUN_SAID_READY, .least = sizeof(run_said_ready), .entry = &run_said_ready_entry,
     .fold = run_ledger_book_thunk_said},
    {.kind = RUN_PUBLISH_WANTED, .least = sizeof(run_publish_wanted), .entry = &run_publish_wanted_entry,
     .fold = run_ledger_book_thunk_publish_wanted},
    {.kind = RUN_PUBLISHED, .least = sizeof(run_published), .entry = &run_published_entry,
     .fold = run_ledger_book_thunk_published},
    {.kind = RUN_PUBLISH_FAILED, .least = sizeof(run_publish_failed), .entry = &run_publish_failed_entry,
     .fold = run_ledger_book_thunk_publish_failed},
    {.kind = RUN_PULL_SEEN, .least = sizeof(run_pull_seen), .entry = &run_pull_seen_entry,
     .fold = run_ledger_book_thunk_pull_seen},
    {.kind = RUN_PULL_MERGE, .least = sizeof(run_pull_merge), .entry = &run_pull_merge_entry,
     .fold = run_ledger_book_thunk_pull_merge},
    {.kind = RUN_DISCARD_WANTED, .least = sizeof(run_discard_wanted), .entry = &run_discard_wanted_entry,
     .fold = run_ledger_book_thunk_discard_wanted},
    {.kind = RUN_DISCARDED, .least = sizeof(run_discarded), .entry = &run_discarded_entry,
     .fold = run_ledger_book_thunk_discarded},
};

static const ev_selector run_ledger_selectors[] = {
    {.name = "run.ledger", .offset = offsetof(run_ledger_state, book), .bytes = sizeof(run_ledger_book),
     .folds = run_ledger_book_folds, .fold_count = sizeof run_ledger_book_folds / sizeof run_ledger_book_folds[0]},
};

const ev_module run_ledger_module = {
    .name = "run.ledger",
    .selectors = run_ledger_selectors,
    .selector_count = sizeof run_ledger_selectors / sizeof run_ledger_selectors[0],
    .state_bytes = sizeof(run_ledger_state),
};
