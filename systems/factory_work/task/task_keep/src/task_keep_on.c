#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/task/task_keep/src/task_keep_glue.h"

static bool task_keep_caller_known(const call_request *call) {
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

void task_keep_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    const task_book *book = task_keep_read_book(view);
    (void)head;
    if (event->ticket.tool != TASK_TOOL_STATUS || book == NULL || !task_keep_caller_known(event)) return;
    task_keep_list(book, event->ticket.conn, out);
}

bool task_keep_split(const task_keep_sizes *sizes, ev_bytes tail, task_keep_parts *parts) {
    uint64_t total = (uint64_t)sizes->issue + sizes->repo + sizes->branch + sizes->title;
    if (tail.bytes == NULL || total != tail.len) return false;
    parts->issue = (ev_bytes){.bytes = tail.bytes, .len = sizes->issue};
    parts->title = (ev_bytes){.bytes = tail.bytes + (tail.len - sizes->title), .len = sizes->title};
    return true;
}

static bool task_keep_same_issue(const task_row *row, ev_bytes issue) {
    if (issue.len == 0u || row->issue_bytes != issue.len) return false;
    return memcmp(row->issue, issue.bytes, issue.len) == 0;
}

static void task_keep_decide(task_keep_turn *turn, const task_book *book) {
    uint32_t count = book->count < TASK_KEEP_ROWS ? book->count : TASK_KEEP_ROWS;
    for (uint32_t index = 0; index < count; index++) {
        if (!task_keep_same_issue(&book->rows[index], turn->parts.issue)) continue;
        turn->reason = TASK_REFUSED_DUPLICATE;
        turn->task_id = book->rows[index].task_id;
        return;
    }
    if (count >= TASK_KEEP_ROWS) {
        turn->reason = TASK_REFUSED_CAPACITY;
        return;
    }
    turn->task_id = book->last_id + 1u;
}

static bool task_keep_record_created(const task_keep_turn *turn, ev_out *out) {
    const task_asked *asked = &turn->asked;
    task_created created = {.task_id = turn->task_id, .parent_task_id = asked->parent_task_id,
                            .request_seq = turn->head->seq, .caller_id = asked->caller_id,
                            .spec_bytes = asked->spec_bytes, .issue_ref_bytes = asked->issue_ref_bytes,
                            .repo_bytes = asked->repo_bytes, .branch_bytes = asked->branch_bytes,
                            .title_bytes = asked->title_bytes, .priority = asked->priority, .source = asked->source};
    unsigned char *tail;
    memcpy(created.spec_hash, asked->spec_hash, sizeof created.spec_hash);
    tail = task_keep_emit_task_created(out, &created, turn->tail.len);
    if (tail == NULL) return false;
    memcpy(tail, turn->tail.bytes, turn->tail.len);
    ev_commit(out);
    return true;
}

static bool task_keep_record_refused(const task_keep_turn *turn, ev_out *out) {
    task_refused refused = {.task_id = 0, .request_seq = turn->head->seq, .reason = turn->reason};
    return task_keep_emit_task_refused(out, &refused);
}

static const task_wait *task_keep_wait_of(const task_waits *ring, uint64_t cause) {
    if (ring == NULL || cause == 0u) return NULL;
    for (uint32_t index = 0; index < TASK_KEEP_WAITS; index++) {
        if (ring->waits[index].seq == cause) return &ring->waits[index];
    }
    return NULL;
}

void task_keep_on_task_asked(const ev_view *view, const ev_head *head, const task_asked *event, ev_out *out) {
    const task_book *book = task_keep_read_book(view);
    const task_wait *wait = task_keep_wait_of(task_keep_read_waits(view), head->cause);
    task_keep_sizes sizes = {.issue = event->issue_ref_bytes, .repo = event->repo_bytes,
                             .branch = event->branch_bytes, .title = event->title_bytes};
    task_keep_turn turn = {.head = head, .asked = *event};
    bool recorded;
    turn.tail.bytes = ev_view_tail(view, &turn.tail.len);
    if (book == NULL || !task_keep_split(&sizes, turn.tail, &turn.parts)) return;
    task_keep_decide(&turn, book);
    recorded = turn.reason == 0u ? task_keep_record_created(&turn, out) : task_keep_record_refused(&turn, out);
    if (recorded && wait != NULL) task_keep_answer(&turn, wait->conn, out);
}
