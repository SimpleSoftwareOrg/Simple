#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

enum { LINES_SHOWN_MOST = VIEW_LIST_TEXT_BUDGET - VIEW_LIST_NOT_SHOWN_RESERVE };

enum { MILLI = 1000, MILLI_DIGITS = 3, TENTHS_PER_PERCENT = 10, DECIMAL_BASE = 10, HALF_MILLI = 500 };

static const char *const unit_words[INVOICES_UNIT_MAX + 1] = {"", " piece", " pack", " litre", " kilogram"};

typedef struct lines_subject {
    const invoices_answered_lines *answered;
    const lines_book_book *book;
    core_str_t text;
} lines_subject;

static core_str_t bounded(const char *text, size_t most) {
    size_t length = 0;
    while (length < most && text[length] != 0) length++;
    return (core_str_t){text, length};
}

static void put_fraction(rows *builder, int64_t value, int64_t scale, uint8_t digits) {
    int64_t magnitude = value < 0 ? -value : value;
    int64_t rest = magnitude % scale;
    if (value < 0) rows_literal(builder, "-");
    rows_signed(builder, INVOICES_LINES_KEY_COUNT, magnitude / scale);
    if (rest == 0) return;
    rows_literal(builder, ".");
    for (int64_t place = scale / DECIMAL_BASE; place > 0 && digits > 0u && rest > 0; place /= DECIMAL_BASE) {
        rows_signed(builder, INVOICES_LINES_KEY_COUNT, rest / place);
        rest %= place;
        digits--;
    }
}

static int64_t line_cents(const invoices_line *line) {
    int64_t product = line->quantity_milli * line->net_unit_cents;
    int64_t half = product < 0 ? -HALF_MILLI : HALF_MILLI;
    return (product + half) / MILLI;
}

static void put_line(rows *builder, const invoices_line *line) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    rows_literal(builder, "- ");
    if (line->code[0] != 0) {
        rows_text(builder, INVOICES_LINES_KEY_CODE, bounded(line->code, sizeof line->code));
        rows_literal(builder, " | ");
    }
    rows_text(builder, INVOICES_LINES_KEY_NAME, bounded(line->name, sizeof line->name));
    rows_literal(builder, ": ");
    put_fraction(builder, line->quantity_milli, MILLI, MILLI_DIGITS);
    rows_literal(builder, unit_words[line->unit <= INVOICES_UNIT_MAX ? line->unit : 0]);
    rows_literal(builder, " at ");
    invoices_lines_put_cents(builder, line->net_unit_cents);
    rows_literal(builder, " EUR net, VAT ");
    put_fraction(builder, line->vat_permille, TENTHS_PER_PERCENT, 1);
    rows_literal(builder, "%, ");
    invoices_lines_put_cents(builder, line_cents(line));
    rows_literal(builder, " EUR net\n");
}

static void put_head(rows *builder, uint32_t invoice, const lines_book_set *set) {
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    rows_literal(builder, "Invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, ", issued ");
    invoices_lines_put_date(builder, set->issued);
    rows_literal(builder, ", supplier EIK ");
    rows_text(builder, INVOICES_LINES_KEY_CODE, bounded(set->eik, sizeof set->eik));
    rows_literal(builder, ": ");
    invoices_lines_put_count(builder, set->count, "line", "lines");
    if (set->seen < set->parts) rows_literal(builder, " (not every part arrived)");
    rows_literal(builder, "\n");
}

static void put_missing(rows *builder, uint32_t invoice, bool known) {
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    rows_literal(builder, "Invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, known ? ": its lines are no longer kept; submit them again with submit_invoice_lines.\n"
                                : " has no lines kept; submit them with submit_invoice_lines.\n");
}

static void put_total(rows *builder, int64_t total, uint32_t hidden) {
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    if (hidden > 0u) {
        invoices_lines_put_count(builder, hidden, "line is", "lines are");
        rows_literal(builder, " not shown; the total counts them all.\n");
    }
    rows_literal(builder, "Net total of the lines: ");
    invoices_lines_put_cents(builder, total);
    rows_literal(builder, " EUR.\n");
}

static void fill_read(rows *builder, const void *subject) {
    const lines_subject *shown = subject;
    const lines_book_set *set = lines_book_find(shown->book, shown->answered->invoice);
    int64_t total = 0;
    uint32_t hidden = 0;
    if (set == NULL || !lines_book_kept(shown->book, set)) {
        put_missing(builder, shown->answered->invoice, set != NULL);
        return;
    }
    put_head(builder, shown->answered->invoice, set);
    for (uint32_t index = 0; index < set->count; index++) {
        const invoices_line *line = lines_book_line_at(shown->book, set, index);
        bool room = rows_shown(builder) <= LINES_SHOWN_MOST;
        if (room) put_line(builder, line);
        hidden += room ? 0u : 1u;
        total += line_cents(line);
    }
    put_total(builder, total, hidden);
}

static void fill_done(rows *builder, const void *subject) {
    const lines_subject *shown = subject;
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    rows_literal(builder, shown->answered->count == 0u ? "Lines cleared for invoice " : "Lines kept for invoice ");
    invoices_lines_put_id(builder, shown->answered->invoice);
    if (shown->answered->count > 0u) {
        rows_literal(builder, ": ");
        invoices_lines_put_count(builder, shown->answered->count, "line", "lines");
    }
    rows_literal(builder, ".\n");
}

static void fill_refused(rows *builder, const void *subject) {
    static const char *const reasons[INVOICES_LINES_REFUSAL_MAX + 1] = {
        ": the lines could not be kept; nothing changed.\n", ": there is no such invoice; nothing changed.\n",
        " is not read as an invoice; read or correct it first.\n",
        " has no supplier EIK; correct it first with correct_invoice.\n",
        " has no issue date; correct it first with correct_invoice.\n"};
    const lines_subject *shown = subject;
    uint8_t refusal = shown->answered->refusal <= INVOICES_LINES_REFUSAL_MAX ? shown->answered->refusal : 0u;
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    rows_literal(builder, "Refused: invoice ");
    invoices_lines_put_id(builder, shown->answered->invoice);
    rows_literal(builder, reasons[refusal]);
}

static void fill_text(rows *builder, const void *subject) {
    const lines_subject *shown = subject;
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    invoices_lines_put_user(builder, shown->text);
    rows_literal(builder, "\n");
}

static rows_fill_fn fill_for(const lines_subject *subject, uint32_t tail_bytes) {
    const invoices_answered_lines *answered = subject->answered;
    bool tool_holds = answered->call.ticket.tool == INVOICES_TOOL_SUBMIT_LINES || answered->call.ticket.tool == INVOICES_TOOL_GET_LINES;
    if (!tool_holds || answered->text_bytes != tail_bytes) return view_list_fill_broken;
    if (answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS && tail_bytes > 0u) return fill_text;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) return fill_refused;
    if (answered->outcome == INVOICES_OUTCOME_DONE) return fill_done;
    if (answered->outcome == INVOICES_OUTCOME_READ && subject->book != NULL) return fill_read;
    return view_list_fill_broken;
}

void view_list_on_answered_lines(const ev_view *view, const ev_head *head, const invoices_answered_lines *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    lines_subject subject = {.answered = event, .book = view_list_read_lines(view),
                             .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    rows_fill_fn fill = fill_for(&subject, tail_bytes);
    rows_reply reply = {.fill = fill, .subject = &subject,
                        .is_error = fill == fill_read || fill == fill_done ? 0u : 1u};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_list_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
