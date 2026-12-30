#include <stdint.h>

#include "systems/factory_work/run/run_ledger/src/run_ledger_apply.h"

static void stamp(run_ledger_book *book, uint64_t places, const ev_head *head) {
    if (run_ledger_places(book) != places) book->moved_us = head->time_us;
}

void run_ledger_book_on_answered(run_ledger_book *book, const ev_head *head, const run_answered *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_answered(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_follows(run_ledger_book *book, const ev_head *head, const run_follows *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_follows(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_limit(run_ledger_book *book, const ev_head *head, const run_limit *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_limit(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_limits_set(run_ledger_book *book, const ev_head *head, const run_limits_set *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_limits_set(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_place_set(run_ledger_book *book, const ev_head *head, const run_place_set *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_place_set(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_project_set(run_ledger_book *book, const ev_head *head, const run_project_set *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_project_set(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_limits_reached(run_ledger_book *book, const ev_head *head, const run_limits_reached *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_limits_reached(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_brief_wanted(run_ledger_book *book, const ev_head *head, const run_brief_wanted *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_brief_wanted(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_brief_titled(run_ledger_book *book, const ev_head *head, const run_brief_titled *event, ev_bytes title) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_brief_titled(book, head, event, title);
    stamp(book, places, head);
}

void run_ledger_book_on_clone_based(run_ledger_book *book, const ev_head *head, const run_clone_based *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_clone_based(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_proc_started(run_ledger_book *book, const ev_head *head, const proc_started *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_proc_started(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_brief_failed(run_ledger_book *book, const ev_head *head, const run_brief_failed *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_brief_failed(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_clone_failed(run_ledger_book *book, const ev_head *head, const run_clone_failed *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_clone_failed(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_refused(run_ledger_book *book, const ev_head *head, const run_refused *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_refused(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_agent_usage(run_ledger_book *book, const ev_head *head, const run_agent_usage *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_agent_usage(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_agent_ended(run_ledger_book *book, const ev_head *head, const run_agent_ended *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_agent_ended(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_patch_ready(run_ledger_book *book, const ev_head *head, const run_patch_ready *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_patch_ready(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_report_read(run_ledger_book *book, const ev_head *head, const run_report_read *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_report_read(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_patch_failed(run_ledger_book *book, const ev_head *head, const run_patch_failed *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_patch_failed(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_blob_close(run_ledger_book *book, const ev_head *head, const io_blob_close *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_blob_close(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_said(run_ledger_book *book, const ev_head *head, const run_said_ready *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_said(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_publish_wanted(run_ledger_book *book, const ev_head *head, const run_publish_wanted *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_publish_wanted(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_published(run_ledger_book *book, const ev_head *head, const run_published *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_published(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_publish_failed(run_ledger_book *book, const ev_head *head, const run_publish_failed *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_publish_failed(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_pull_seen(run_ledger_book *book, const ev_head *head, const run_pull_seen *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_pull_seen(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_pull_merge(run_ledger_book *book, const ev_head *head, const run_pull_merge *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_pull_merge(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_discard_wanted(run_ledger_book *book, const ev_head *head, const run_discard_wanted *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_discard_wanted(book, head, event);
    stamp(book, places, head);
}

void run_ledger_book_on_discarded(run_ledger_book *book, const ev_head *head, const run_discarded *event) {
    uint64_t places = run_ledger_places(book);
    run_ledger_apply_discarded(book, head, event);
    stamp(book, places, head);
}
