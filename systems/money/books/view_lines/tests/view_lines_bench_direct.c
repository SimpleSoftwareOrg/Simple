#include "systems/money/books/view_lines/tests/view_lines_bench_direct.h"

#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

void view_lines_direct_dispatch(const ev_view *view, const ev_head *head, const void *payload, ev_out *out) {
    if (head->kind == BOOKS_ANSWERED_LINES) {
        books_answered event;
        memcpy(&event, payload, sizeof event);
        view_lines_on_answered(view, head, &event, out);
    } else if (head->kind == BOOKS_ANSWERED_BATCH) {
        books_answered_batch event;
        memcpy(&event, payload, sizeof event);
        view_lines_on_answered_batch(view, head, &event, out);
    }
}
