#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_status/src/mix_status_glue.h"

typedef struct mix_status_subject {
    const mix_sales_book *book;
    const mix_backfill_book *backfill;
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

static uint64_t nights_with_lines(const mix_sales_book *book, int32_t first, int32_t last) {
    uint64_t count = 0;
    for (int32_t night = first; night <= last; night++) {
        const mix_sales_night *found = mix_sales_night_of(book, night);
        if (found != NULL && found->receipts > 0u) count++;
    }
    return count;
}

static void put_window(rows *builder, const mix_backfill_book *backfill) {
    rows_begin(builder, MIX_STATUS_SHAPE_LINE);
    rows_literal(builder, "Backfill asked: ");
    words_put_date(builder, MIX_STATUS_KEY_DAY, backfill->from_night);
    rows_literal(builder, " to ");
    words_put_date(builder, MIX_STATUS_KEY_DAY, backfill->to_night);
    rows_literal(builder, "\n");
}

static void put_backfill(rows *builder, const mix_status_subject *status) {
    const mix_backfill_book *backfill = status->backfill;
    int32_t nights = 0;
    if (backfill == NULL || backfill->requests == 0u) return;
    nights = mix_backfill_nights_in(backfill->from_night, backfill->to_night);
    if (nights == 0) return;
    put_window(builder, backfill);
    rows_begin(builder, MIX_STATUS_SHAPE_LINE);
    rows_literal(builder, "Backfill nights with lines: ");
    rows_unsigned(builder, MIX_STATUS_KEY_COUNT, nights_with_lines(status->book, backfill->from_night, backfill->to_night));
    rows_literal(builder, " of ");
    rows_signed(builder, MIX_STATUS_KEY_TOTAL, nights);
    rows_literal(builder, "\n");
}

static void fill_status(rows *builder, const void *subject) {
    const mix_status_subject *status = subject;
    const mix_sales_book *book = status->book;
    put_count(builder, "Receipts kept: ", book->row_count);
    put_count(builder, "Receipt lines kept: ", lines_kept(book));
    put_count(builder, "Products known: ", book->item_count);
    put_count(builder, "Categories known: ", book->category_count);
    put_backfill(builder, status);
}

static void fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, MIX_STATUS_SHAPE_LINE);
    rows_literal(builder, "Failed: the sales status is not available.");
}

static bool asked_holds(const call_request *call, const ev_view *view) {
    uint32_t tail_bytes = 0;
    if (ev_view_tail(view, &tail_bytes) == NULL && tail_bytes != 0u) return false;
    if (call->ticket.tool != MIX_TOOL_STATUS || call->ticket.reserved != 0u || tail_bytes != call->args_bytes) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool answered_elsewhere(uint16_t tool) {
    return tool > MIX_TOOL_STATUS && tool < MIX_TOOL_COUNT;
}

void mix_status_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    mix_status_subject subject = {.book = mix_status_read_book(view), .backfill = mix_status_read_backfill(view)};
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
