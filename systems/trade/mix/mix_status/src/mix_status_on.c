#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/mix/mix_status/src/mix_status_glue.h"

typedef struct mix_status_subject {
    const mix_sales_book *book;
} mix_status_subject;

static void put_count(rows *builder, const char *label, uint64_t count) {
    rows_begin(builder, MIX_STATUS_SHAPE_LINE);
    rows_literal(builder, label);
    rows_unsigned(builder, MIX_STATUS_KEY_COUNT, count);
    rows_literal(builder, "\n");
}

static uint64_t lines_kept(const mix_sales_book *book) {
    return book->lines_written < MIX_SALES_LINES ? book->lines_written : MIX_SALES_LINES;
}

static void fill_status(rows *builder, const void *subject) {
    const mix_status_subject *status = subject;
    const mix_sales_book *book = status->book;
    put_count(builder, "Receipts kept: ", book->row_count);
    put_count(builder, "Receipt lines kept: ", lines_kept(book));
    put_count(builder, "Products known: ", book->item_count);
    put_count(builder, "Categories known: ", book->category_count);
}

static void fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, MIX_STATUS_SHAPE_LINE);
    rows_literal(builder, "Failed: the sales status is not available.");
}

static bool asked_holds(const call_request *call, const ev_view *view) {
    uint32_t tail_bytes = 0;
    (void)ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool != MIX_TOOL_STATUS || call->ticket.reserved != 0u || tail_bytes != call->args_bytes) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool answered_elsewhere(uint16_t tool) {
    return tool > MIX_TOOL_STATUS && tool < MIX_TOOL_COUNT;
}

void mix_status_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    mix_status_subject subject = {.book = mix_status_read_book(view)};
    bool usable = subject.book != NULL && asked_holds(event, view);
    if (answered_elsewhere(event->ticket.tool)) return;
    rows_reply reply = {.fill = usable ? fill_status : fill_broken, .subject = &subject, .is_error = usable ? 0 : 1};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->ticket.conn, &fixed);
    unsigned char *tail = mix_status_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}
