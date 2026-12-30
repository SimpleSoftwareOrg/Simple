#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

typedef void (*supply_report_fn)(const supply_report_run *run);

static const supply_report_fn supply_report_tools[] = {supply_report_restock, supply_report_contribution, supply_report_order};

static const char supply_report_broken_text[] = "Failed: the recipes, sales or supplier prices are not available.";

typedef struct supply_report_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} supply_report_work;

static void fill_text(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, SUPPLY_REPORT_SHAPE_LINE);
    rows_text(builder, SUPPLY_REPORT_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void supply_report_reply(const supply_report_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error) {
    rows_reply reply = {.fill = fill, .subject = subject, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, run->call->ticket.conn, &fixed);
    unsigned char *tail = supply_report_emit_call_reply(run->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(run->out);
}

void supply_report_fail_text(const supply_report_run *run, const char *text) {
    core_str_t shown = core_str_from_cstr(text);
    supply_report_reply(run, fill_text, &shown, 1);
}

void supply_report_say_failure(const supply_report_run *run) {
    core_str_t text = core_buf_str(run->reader->text);
    supply_report_reply(run, fill_text, &text, 1);
}

bool supply_report_refused(const supply_report_run *run) {
    if (!args_failing(run->reader)) return false;
    supply_report_say_failure(run);
    return true;
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool owned(const call_request *call) {
    return call->ticket.tool >= SUPPLY_TOOL_RESTOCK && call->ticket.tool <= SUPPLY_TOOL_ORDER;
}

static bool open_reader(supply_report_work *work, const call_request *call, const ev_view *view, supply_report_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

static supply_report_books read_books(const ev_view *view) {
    supply_report_books books = {.supply = supply_report_read_supply(view), .staff = supply_report_read_staff(view),
                                 .nights = supply_report_read_nights(view)};
    return books;
}

static bool books_hold(const supply_report_books *books) {
    return books->supply != NULL && books->staff != NULL && books->nights != NULL;
}

void supply_report_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    supply_report_scratch *scratch = ev_scratch(out, &scratch_bytes);
    supply_report_books books = read_books(view);
    supply_report_work work;
    supply_report_run run = {.call = event, .reader = &work.reader, .books = &books, .scratch = scratch, .out = out};
    (void)head;
    if (!envelope_holds(event) || !owned(event)) return;
    if (!books_hold(&books) || scratch == NULL || scratch_bytes < sizeof *scratch || !open_reader(&work, event, view, scratch)) {
        supply_report_fail_text(&run, supply_report_broken_text);
        return;
    }
    supply_report_tools[event->ticket.tool - SUPPLY_TOOL_RESTOCK](&run);
}
