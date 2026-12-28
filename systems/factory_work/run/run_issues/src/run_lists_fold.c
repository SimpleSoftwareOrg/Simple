#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_issues/src/run_issues_glue.h"
#include "systems/factory_work/run/run_issues/src/run_lists_glue.h"
#include "systems/factory_work/run/steps/steps.h"

static uint32_t place_of(const run_lists_table *table, uint32_t project) {
    uint32_t oldest = RUN_LISTS_SLOTS;
    for (uint32_t index = 0; index < RUN_LISTS_SLOTS; index++) {
        const run_lists_slot *slot = &table->slots[index];
        if (slot->project == project) return slot->book.asking != 0u ? RUN_LISTS_SLOTS : index;
        if (slot->book.asking != 0u) continue;
        if (oldest == RUN_LISTS_SLOTS || slot->asked_seq < table->slots[oldest].asked_seq) oldest = index;
    }
    return oldest;
}

const run_lists_slot *run_lists_place(const run_lists_table *table, uint32_t project) {
    uint32_t place = table == NULL || project == 0u ? RUN_LISTS_SLOTS : place_of(table, project);
    return place == RUN_LISTS_SLOTS ? NULL : &table->slots[place];
}

static uint32_t index_of(const run_lists_table *table, uint64_t step_id) {
    uint32_t index = 0;
    while (index < RUN_LISTS_SLOTS && table->slots[index].book.step_id != step_id) index++;
    return step_id == 0u ? RUN_LISTS_SLOTS : index;
}

const run_lists_slot *run_lists_step(const run_lists_table *table, uint64_t step_id) {
    uint32_t index = table == NULL ? RUN_LISTS_SLOTS : index_of(table, step_id);
    return index == RUN_LISTS_SLOTS ? NULL : &table->slots[index];
}

const run_lists_slot *run_lists_open(const run_lists_table *table, uint64_t step_id) {
    const run_lists_slot *slot = run_lists_step(table, step_id);
    return slot == NULL || slot->book.asking == 0u ? NULL : slot;
}

void run_issues_lists_on_asked(run_lists_table *table, const ev_head *head, const run_list_asked *event) {
    uint32_t project = event->project;
    uint32_t place = project == 0u ? RUN_LISTS_SLOTS : place_of(table, project);
    run_lists_slot *slot = &table->slots[place % RUN_LISTS_SLOTS];
    if (place == RUN_LISTS_SLOTS) return;
    if (slot->project != project) memset(slot, 0, sizeof *slot);
    slot->project = project;
    slot->asked_seq = head->seq;
    slot->book.step_id = steps_id(head->seq, STEPS_ISSUES);
    slot->book.asking = 1;
    slot->output_bytes = 0;
    memset(slot->output, 0, sizeof slot->output);
}

void run_issues_lists_on_stored(run_lists_table *table, const ev_head *head, const proc_output_stored *event) {
    uint32_t index = index_of(table, event->run_id);
    run_lists_slot *slot = &table->slots[index % RUN_LISTS_SLOTS];
    (void)head;
    if (index == RUN_LISTS_SLOTS || slot->book.asking == 0u) return;
    if (event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    slot->output_bytes = event->length;
    memcpy(slot->output, event->hash, sizeof slot->output);
}

static void end_step(run_lists_table *table, uint64_t step_id) {
    uint32_t index = index_of(table, step_id);
    if (index < RUN_LISTS_SLOTS) table->slots[index].book.asking = 0;
}

void run_issues_lists_on_exited(run_lists_table *table, const ev_head *head, const proc_exited *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_killed(run_lists_table *table, const ev_head *head, const proc_killed *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_timed_out(run_lists_table *table, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_unknown(run_lists_table *table, const ev_head *head, const proc_unknown *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_start_refused(run_lists_table *table, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_refused(run_lists_table *table, const ev_head *head, const run_refused *event) {
    (void)head;
    end_step(table, event->run_id);
}

void run_issues_lists_on_lost(run_lists_table *table, const ev_head *head, const run_lost *event) {
    (void)head;
    end_step(table, event->run_id);
}

static void take_list(run_issues_book *book, const run_project_issues *event, ev_bytes tail) {
    memset(book->text, 0, sizeof book->text);
    if (tail.len > 0u) memcpy(book->text, tail.bytes, tail.len);
    book->text_bytes = tail.len;
    book->count = event->count;
}

void run_issues_lists_on_issues(run_lists_table *table, const ev_head *head, const run_project_issues *event, ev_bytes tail) {
    uint32_t index = index_of(table, event->step_id);
    run_issues_book *book = &table->slots[index % RUN_LISTS_SLOTS].book;
    if (index == RUN_LISTS_SLOTS || tail.len > sizeof book->text) return;
    book->reason = event->reason;
    if (event->state != RUN_LIST_READ) return;
    take_list(book, event, tail);
    book->at_us = head->time_us;
}
