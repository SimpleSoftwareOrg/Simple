#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/task/task_ask/src/task_ask_glue.h"

enum { TASK_ASK_SHAPE_REFUSAL = 1, TASK_ASK_KEY_TEXT = 1 };

typedef struct task_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} task_ask_work;

static void task_ask_fill_refusal(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, TASK_ASK_SHAPE_REFUSAL);
    rows_text(builder, TASK_ASK_KEY_TEXT, *text);
}

void task_ask_refuse(const call_request *call, core_str_t text, ev_out *out) {
    rows_reply reply = {.fill = task_ask_fill_refusal, .subject = &text, .is_error = 1};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, call->ticket.conn, &fixed);
    unsigned char *tail = task_ask_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static bool task_ask_open(task_ask_work *work, const call_request *call, const ev_view *view, task_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

static bool task_ask_caller_known(const call_request *call) {
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

void task_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    task_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    task_ask_work work;
    (void)head;
    if (event->ticket.tool != TASK_TOOL_ADD || !task_ask_caller_known(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || !task_ask_open(&work, event, view, scratch)) {
        task_ask_refuse(event, core_str_from_cstr("the arguments must be a JSON object"), out);
        return;
    }
    task_ask_tool_add(event, &work.reader, out);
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
