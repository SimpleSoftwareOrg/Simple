#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_ledger/src/run_ledger_apply.h"
#include "systems/factory_work/run/steps/steps.h"

static run_ledger_row *row_of(run_ledger_book *book, uint64_t run_id) {
    uint32_t index = run_ledger_index(book, run_id);
    if (index >= RUN_LEDGER_ROWS) return NULL;
    return &book->rows[index];
}

static run_ledger_row *row_in(run_ledger_book *book, uint64_t run_id, uint8_t phase) {
    run_ledger_row *row = row_of(book, run_id);
    if (row == NULL || row->phase != phase) return NULL;
    return row;
}

static run_ledger_row *row_with_pull(run_ledger_book *book, uint64_t run_id, uint32_t pull) {
    run_ledger_row *row = row_of(book, run_id);
    if (row == NULL || row->pull == 0u || row->pull != pull) return NULL;
    return row;
}

static bool is_over(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_READY || row->phase == RUN_PHASE_PUBLISHED || row->phase == RUN_PHASE_FAILED ||
           row->phase == RUN_PHASE_DISCARDED;
}

static uint32_t evict_index(const run_ledger_book *book) {
    uint32_t held = RUN_LEDGER_ROWS;
    for (uint32_t index = 0; index < book->used && index < RUN_LEDGER_ROWS; index++) {
        const run_ledger_row *row = &book->rows[index];
        if (!is_over(row)) continue;
        if (run_ledger_find(book, row->parent) == NULL) return index;
        if (held == RUN_LEDGER_ROWS) held = index;
    }
    return held < RUN_LEDGER_ROWS ? held : 0u;
}

static void evict_one(run_ledger_book *book) {
    uint32_t index = evict_index(book);
    if (index + 1u < book->used) {
        (void)memmove(&book->rows[index], &book->rows[index + 1u],
                      (size_t)(book->used - index - 1u) * sizeof book->rows[0]);
    }
    if (book->used > 0u) book->used--;
    if (book->evicted < UINT32_MAX) book->evicted++;
}

static void append_row(run_ledger_book *book, const run_answered *event, const ev_head *head) {
    run_ledger_row *row;
    if (book->used > RUN_LEDGER_ROWS) return;
    if (book->used == RUN_LEDGER_ROWS) evict_one(book);
    run_ledger_set_beside(book);
    row = &book->rows[book->used];
    (void)memset(row, 0, sizeof *row);
    row->run_id = event->run_id;
    row->issue = event->issue;
    row->source = event->source;
    row->phase = RUN_PHASE_PREPARING;
    row->asked_us = head->time_us;
    book->used++;
}

static void mark_failed(run_ledger_row *row, uint8_t stage, uint8_t reason, const ev_head *head) {
    row->phase = RUN_PHASE_FAILED;
    row->stage = stage;
    row->reason = reason;
    row->ended_us = head->time_us;
}

static uint64_t sat_add(uint64_t total, uint64_t more) {
    return more > UINT64_MAX - total ? UINT64_MAX : total + more;
}

static void mark_by_hand(run_ledger_book *book, uint64_t run_id) {
    run_ledger_row *row = row_of(book, run_id);
    if (row != NULL) row->by_hand = 1;
}

static void mark_halt(run_ledger_row *row, uint8_t halt) {
    if (row == NULL || row->halt != RUN_HALT_NONE) return;
    if (row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING) row->halt = halt;
}

void run_ledger_apply_answered(run_ledger_book *book, const ev_head *head, const run_answered *event) {
    if (event->answer != RUN_ANSWER_TAKEN) return;
    if (event->verb == RUN_VERB_DISCARD) mark_by_hand(book, event->run_id);
    if (event->verb == RUN_VERB_STOP) mark_halt(row_of(book, event->run_id), RUN_HALT_PERSON);
    if (event->verb != RUN_VERB_START && event->verb != RUN_VERB_RETRY) return;
    if (run_ledger_index(book, event->run_id) < RUN_LEDGER_ROWS) return;
    append_row(book, event, head);
}

void run_ledger_apply_follows(run_ledger_book *book, const ev_head *head, const run_follows *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row == NULL) return;
    row->parent = event->parent;
    row->tries = event->tries;
}

void run_ledger_apply_limit(run_ledger_book *book, const ev_head *head, const run_limit *event) {
    (void)head;
    book->limit = event->runs;
}

void run_ledger_apply_limits_set(run_ledger_book *book, const ev_head *head, const run_limits_set *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row != NULL) row->step_limit = event->steps;
}

void run_ledger_apply_place_set(run_ledger_book *book, const ev_head *head, const run_place_set *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row != NULL) row->place = event->place;
}

void run_ledger_apply_project_set(run_ledger_book *book, const ev_head *head, const run_project_set *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row != NULL) row->project = event->project > RUN_PROJECT_FIRST ? event->project : 0u;
}

void run_ledger_apply_limits_reached(run_ledger_book *book, const ev_head *head, const run_limits_reached *event) {
    (void)head;
    if (event->limit == RUN_LIMIT_STEPS) mark_halt(row_of(book, event->run_id), RUN_HALT_STEPS);
}

void run_ledger_apply_brief_wanted(run_ledger_book *book, const ev_head *head, const run_brief_wanted *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row == NULL) return;
    row->wall_limit_ms = event->wall_limit_ms;
}

void run_ledger_apply_brief_titled(run_ledger_book *book, const ev_head *head, const run_brief_titled *event, ev_bytes title) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row == NULL || title.len > sizeof row->title) return;
    memset(row->title, 0, sizeof row->title);
    memcpy(row->title, title.bytes, title.len);
    row->title_bytes = core_at_most_u16(title.len, sizeof row->title);
}

void run_ledger_apply_clone_based(run_ledger_book *book, const ev_head *head, const run_clone_based *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    (void)head;
    if (row == NULL) return;
    (void)memcpy(row->base, event->base, sizeof row->base);
}

static void forget_harvest_failure(run_ledger_book *book, uint64_t step) {
    run_ledger_row *row = row_in(book, steps_run(step), RUN_PHASE_HARVESTING);
    if (row == NULL || row->stage != RUN_STAGE_HARVEST) return;
    row->stage = RUN_STAGE_NONE;
    row->reason = 0;
}

void run_ledger_apply_proc_started(run_ledger_book *book, const ev_head *head, const proc_started *event) {
    if (steps_is(event->run_id, STEPS_HARVEST, STEPS_HARVEST) ||
        steps_is(event->run_id, STEPS_HARVEST_AGAIN, STEPS_HARVEST_AGAIN)) forget_harvest_failure(book, event->run_id);
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    if (row == NULL) return;
    row->phase = RUN_PHASE_RUNNING;
    row->started_us = head->time_us;
}

void run_ledger_apply_brief_failed(run_ledger_book *book, const ev_head *head, const run_brief_failed *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    if (row == NULL) return;
    mark_failed(row, RUN_STAGE_BRIEF, event->reason, head);
}

void run_ledger_apply_clone_failed(run_ledger_book *book, const ev_head *head, const run_clone_failed *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    if (row == NULL) return;
    mark_failed(row, RUN_STAGE_CLONE, event->reason, head);
}

void run_ledger_apply_refused(run_ledger_book *book, const ev_head *head, const run_refused *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PREPARING);
    if (row == NULL) return;
    mark_failed(row, RUN_STAGE_RUN, RUN_WHY_REFUSED, head);
}

void run_ledger_apply_agent_usage(run_ledger_book *book, const ev_head *head, const run_agent_usage *event) {
    run_ledger_row *row = row_of(book, event->run_id);
    (void)head;
    if (row == NULL) return;
    if (row->phase != RUN_PHASE_PREPARING && row->phase != RUN_PHASE_RUNNING) return;
    for (uint32_t index = 0; index < RUN_AGENT_TOKEN_KINDS; index++) {
        row->tokens[index] = sat_add(row->tokens[index], event->tokens[index]);
    }
    if (event->has_cost != 0u) row->cost_micro = sat_add(row->cost_micro, event->cost_micro);
}

void run_ledger_apply_agent_ended(run_ledger_book *book, const ev_head *head, const run_agent_ended *event) {
    run_ledger_row *row = row_of(book, event->run_id);
    if (row == NULL) return;
    if (row->phase != RUN_PHASE_PREPARING && row->phase != RUN_PHASE_RUNNING) return;
    row->outcome = event->outcome;
    row->cause = event->cause;
    row->exit_code = event->exit_code;
    row->ended_us = head->time_us;
    row->phase = RUN_PHASE_HARVESTING;
}

void run_ledger_apply_patch_ready(run_ledger_book *book, const ev_head *head, const run_patch_ready *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_HARVESTING);
    (void)head;
    if (row == NULL) return;
    row->patch_bytes = event->bytes;
    row->files = event->files;
    row->added = event->added;
    row->removed = event->removed;
    (void)memcpy(row->patch, event->patch, sizeof row->patch);
    (void)memcpy(row->report, event->report, sizeof row->report);
    row->verdict = event->verdict;
    row->has_report = event->has_report;
    row->phase = RUN_PHASE_READY;
    row->stage = RUN_STAGE_NONE;
    row->reason = 0;
}

void run_ledger_apply_report_read(run_ledger_book *book, const ev_head *head, const run_report_read *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_READY);
    (void)head;
    if (row == NULL) return;
    row->met = event->met;
    row->not_met = event->not_met;
    row->not_checked = event->not_checked;
}

void run_ledger_apply_patch_failed(run_ledger_book *book, const ev_head *head, const run_patch_failed *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_HARVESTING);
    (void)head;
    if (row == NULL) return;
    row->phase = event->reason == RUN_PATCH_WHY_CONTAINER ? RUN_PHASE_HARVESTING : RUN_PHASE_FAILED;
    row->stage = RUN_STAGE_HARVEST;
    row->reason = event->reason;
}

static uint16_t sat_short(uint32_t value) {
    return value > UINT16_MAX ? UINT16_MAX : value & UINT16_MAX;
}

void run_ledger_apply_blob_close(run_ledger_book *book, const ev_head *head, const io_blob_close *event) {
    run_ledger_row *row = steps_is(event->stream, STEPS_SAID, STEPS_SAID) ? row_of(book, steps_run(event->stream)) : NULL;
    (void)head;
    if (row != NULL && row->said.status == 0u) row->said.status = RUN_SAID_READING;
}

void run_ledger_apply_said(run_ledger_book *book, const ev_head *head, const run_said_ready *event) {
    run_ledger_row *row = row_of(book, event->run_id);
    (void)head;
    if (row == NULL) return;
    row->said = (run_ledger_said){.bytes = sat_short(event->bytes), .commands = sat_short(event->commands),
                                  .failed = sat_short(event->failed), .status = event->status, .message = event->message};
    memcpy(row->said.hash, event->hash, sizeof row->said.hash);
}

void run_ledger_apply_publish_wanted(run_ledger_book *book, const ev_head *head, const run_publish_wanted *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_READY);
    (void)head;
    if (row == NULL) return;
    row->phase = RUN_PHASE_PUBLISHING;
    row->stage = RUN_STAGE_NONE;
    row->reason = 0;
}

void run_ledger_apply_published(run_ledger_book *book, const ev_head *head, const run_published *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PUBLISHING);
    (void)head;
    if (row == NULL) return;
    row->phase = RUN_PHASE_PUBLISHED;
    row->pull = event->pull;
    row->pull_state = RUN_PULL_OPEN;
}

static bool is_final(uint8_t reason) {
    return reason == RUN_WHY_SECRET;
}

void run_ledger_apply_publish_failed(run_ledger_book *book, const ev_head *head, const run_publish_failed *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_PUBLISHING);
    (void)head;
    if (row == NULL) return;
    row->phase = RUN_PHASE_READY;
    row->stage = RUN_STAGE_PUBLISH;
    row->reason = event->reason;
    row->refused = is_final(event->reason) ? event->reason : 0;
}

void run_ledger_apply_pull_seen(run_ledger_book *book, const ev_head *head, const run_pull_seen *event) {
    run_ledger_row *row = row_with_pull(book, event->run_id, event->pull);
    (void)head;
    if (row == NULL) return;
    row->total = event->total;
    row->passed = event->passed;
    row->failed = event->failed;
    row->pull_state = event->state;
}

void run_ledger_apply_pull_merge(run_ledger_book *book, const ev_head *head, const run_pull_merge *event) {
    run_ledger_row *row = row_with_pull(book, event->run_id, event->pull);
    (void)head;
    if (row == NULL || event->merge == RUN_MERGE_UNKNOWN) return;
    row->merge = event->merge;
}

void run_ledger_apply_discard_wanted(run_ledger_book *book, const ev_head *head, const run_discard_wanted *event) {
    run_ledger_row *row = row_of(book, event->run_id);
    (void)head;
    if (row == NULL) return;
    if (row->phase != RUN_PHASE_READY && row->phase != RUN_PHASE_PUBLISHED && row->phase != RUN_PHASE_FAILED) return;
    row->phase = RUN_PHASE_DISCARDING;
}

static uint8_t phase_still_held(const run_ledger_row *row) {
    if (row->pull != 0u) return RUN_PHASE_PUBLISHED;
    return row->patch_bytes > 0u ? RUN_PHASE_READY : RUN_PHASE_FAILED;
}

void run_ledger_apply_discarded(run_ledger_book *book, const ev_head *head, const run_discarded *event) {
    run_ledger_row *row = row_in(book, event->run_id, RUN_PHASE_DISCARDING);
    (void)head;
    if (row == NULL) return;
    if (event->reason == RUN_DISCARDED_DONE) {
        row->phase = RUN_PHASE_DISCARDED;
        return;
    }
    row->phase = phase_still_held(row);
    row->by_hand = 0;
    row->stage = RUN_STAGE_DISCARD;
    row->reason = event->reason;
}
