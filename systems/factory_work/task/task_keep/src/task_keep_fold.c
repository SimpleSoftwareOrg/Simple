#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/task/task_keep/src/task_keep_glue.h"

static bool task_keep_created_holds(const ev_head *head, const task_created *event) {
    uint64_t parts = (uint64_t)event->issue_ref_bytes + event->repo_bytes + event->branch_bytes + event->title_bytes;
    if (event->issue_ref_bytes > TASK_ISSUE_REF_MAX || event->title_bytes > TASK_TITLE_MAX) return false;
    return head->len >= TASK_CREATED_BYTES && parts == head->len - TASK_CREATED_BYTES;
}

void task_keep_book_on_created(void *state, const ev_head *head, const task_created *event, ev_bytes tail) {
    task_book *book = state;
    uint32_t title_at = (uint32_t)event->issue_ref_bytes + event->repo_bytes + event->branch_bytes;
    task_row *row;
    if (!task_keep_created_holds(head, event) || book->count >= TASK_KEEP_ROWS) return;
    row = &book->rows[book->count];
    memset(row, 0, sizeof *row);
    row->task_id = event->task_id;
    row->issue_bytes = event->issue_ref_bytes;
    row->title_bytes = event->title_bytes;
    memcpy(row->issue, tail.bytes, event->issue_ref_bytes);
    memcpy(row->title, tail.bytes + title_at, event->title_bytes);
    book->count++;
    if (event->task_id > book->last_id) book->last_id = event->task_id;
}

void task_keep_book_on_refused(void *state, const ev_head *head, const task_refused *event) {
    task_book *book = state;
    (void)head;
    (void)event;
    if (book->refused < UINT32_MAX) book->refused++;
}

void task_keep_waits_on_call_asked(void *state, const ev_head *head, const call_request *event) {
    task_waits *ring = state;
    if (event->ticket.tool != TASK_TOOL_ADD) return;
    ring->waits[ring->next % TASK_KEEP_WAITS] = (task_wait){.seq = head->seq, .conn = event->ticket.conn};
    ring->next = (ring->next + 1u) % TASK_KEEP_WAITS;
}
