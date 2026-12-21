#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/factory_work/task/task_ask/src/task_ask_glue.h"

enum { TASK_ASK_SHAPE_ANSWER = 1 };

static void task_ask_fill_status(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, TASK_ASK_SHAPE_ANSWER);
    rows_literal(builder, "no tasks");
}

void task_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    rows_reply reply = {.fill = task_ask_fill_status, .subject = NULL, .is_error = 0};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->ticket.conn, &fixed);
    unsigned char *tail = task_ask_emit_call_reply(out, &fixed, bytes);
    (void)view;
    (void)head;
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

void task_ask_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (tail_bytes != (uint32_t)event->email_bytes + event->name_bytes) return;
    if (event->email_bytes == 0u) {
        caller_refused refused = {.conn = event->conn, .email_bytes = 0, .reason = CALLER_BAD_EMAIL};
        if (task_ask_emit_caller_refused(out, &refused, 0) != NULL) ev_commit(out);
        return;
    }
    caller_known known = {.conn = event->conn, .person = TASK_ASK_PERSON_FIRST, .email_bytes = event->email_bytes};
    unsigned char *out_tail = task_ask_emit_caller_known(out, &known, event->email_bytes);
    if (out_tail == NULL) return;
    memcpy(out_tail, tail, event->email_bytes);
    ev_commit(out);
}
