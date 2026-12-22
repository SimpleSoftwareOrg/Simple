#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/task/task_keep/src/task_keep_glue.h"

enum { TASK_KEEP_SHAPE_LINE = 1, TASK_KEEP_SHAPE_OUTCOME = 2 };

enum { TASK_KEEP_KEY_TASK = 1, TASK_KEEP_KEY_ISSUE = 2, TASK_KEEP_KEY_TITLE = 3, TASK_KEEP_KEY_LIMIT = 4 };

static core_str_t task_keep_bytes_text(ev_bytes part) {
    return (core_str_t){.ptr = (const char *)part.bytes, .len = part.len};
}

static void task_keep_fill_row(rows *builder, const task_row *row) {
    rows_literal(builder, "task ");
    rows_unsigned(builder, TASK_KEEP_KEY_TASK, row->task_id);
    rows_literal(builder, ": issue ");
    rows_text_masked(builder, TASK_KEEP_KEY_ISSUE, (core_str_t){.ptr = row->issue, .len = row->issue_bytes},
                     ROWS_MASK_SPACE);
    rows_literal(builder, ": ");
    rows_text_masked(builder, TASK_KEEP_KEY_TITLE, (core_str_t){.ptr = row->title, .len = row->title_bytes},
                     ROWS_MASK_SPACE);
}

static void task_keep_fill_list(rows *builder, const void *subject) {
    const task_book *book = subject;
    uint32_t count = book->count < TASK_KEEP_ROWS ? book->count : TASK_KEEP_ROWS;
    if (count == 0u) {
        rows_begin(builder, TASK_KEEP_SHAPE_LINE);
        rows_literal(builder, "no tasks");
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        rows_begin(builder, TASK_KEEP_SHAPE_LINE);
        if (index > 0u) rows_literal(builder, "\n");
        task_keep_fill_row(builder, &book->rows[index]);
    }
}

static void task_keep_say_issue(rows *builder, const task_keep_turn *turn) {
    rows_text_masked(builder, TASK_KEEP_KEY_ISSUE, task_keep_bytes_text(turn->parts.issue), ROWS_MASK_SPACE);
}

static void task_keep_fill_outcome(rows *builder, const void *subject) {
    const task_keep_turn *turn = subject;
    rows_begin(builder, TASK_KEEP_SHAPE_OUTCOME);
    if (turn->reason == 0u) {
        rows_literal(builder, "created task ");
        rows_unsigned(builder, TASK_KEEP_KEY_TASK, turn->task_id);
        rows_literal(builder, " for issue ");
        task_keep_say_issue(builder, turn);
    } else if (turn->reason == TASK_REFUSED_DUPLICATE) {
        rows_literal(builder, "refused: issue ");
        task_keep_say_issue(builder, turn);
        rows_literal(builder, " already has task ");
        rows_unsigned(builder, TASK_KEEP_KEY_TASK, turn->task_id);
    } else {
        rows_literal(builder, "refused: the factory holds ");
        rows_unsigned(builder, TASK_KEEP_KEY_LIMIT, TASK_KEEP_ROWS);
        rows_literal(builder, " tasks, its limit");
    }
}

static void task_keep_reply(const rows_reply *reply, uint64_t conn, ev_out *out) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, conn, &fixed);
    unsigned char *tail = task_keep_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(reply, tail, bytes);
    ev_commit(out);
}

void task_keep_list(const task_book *book, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = task_keep_fill_list, .subject = book, .is_error = 0};
    task_keep_reply(&reply, conn, out);
}

void task_keep_answer(const task_keep_turn *turn, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = task_keep_fill_outcome, .subject = turn, .is_error = 0};
    if (turn->reason != 0u) reply.is_error = 1;
    task_keep_reply(&reply, conn, out);
}
