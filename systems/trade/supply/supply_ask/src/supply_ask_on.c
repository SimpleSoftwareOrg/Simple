#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

typedef void (*supply_ask_fn)(const supply_ask_run *run);

static const supply_ask_fn supply_ask_tools[SUPPLY_TOOL_RESTOCK] = {supply_ask_suppliers, supply_ask_set_supplier, supply_ask_articles,
                                                              supply_ask_set_article, supply_ask_submit_prices, supply_ask_prices};

static const char supply_ask_broken_text[] = "Failed: the supplier prices are not available.";
static const char supply_ask_unknown_text[] = "Refused: this tool is not in the version of the server that runs now; nothing was done.";
static const char supply_ask_nobody_text[] = "Refused: you are not signed in as a person; nothing was changed.";

typedef struct supply_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} supply_ask_work;

static void fill_text(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, SUPPLY_ASK_SHAPE_LINE);
    rows_text(builder, SUPPLY_ASK_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void supply_ask_reply(const supply_ask_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error) {
    rows_reply reply = {.fill = fill, .subject = subject, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, run->call->ticket.conn, &fixed);
    unsigned char *tail = supply_ask_emit_call_reply(run->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(run->out);
}

void supply_ask_fail_text(const supply_ask_run *run, const char *text) {
    core_str_t shown = core_str_from_cstr(text);
    supply_ask_reply(run, fill_text, &shown, 1);
}

bool supply_ask_refused(const supply_ask_run *run) {
    core_str_t text;
    if (!args_failing(run->reader)) return false;
    text = core_buf_str(run->reader->text);
    supply_ask_reply(run, fill_text, &text, 1);
    return true;
}

bool supply_ask_nobody(const supply_ask_run *run) {
    core_str_t text = core_str_from_cstr(supply_ask_nobody_text);
    if (run->call->ticket.person != 0u) return false;
    supply_ask_reply(run, fill_text, &text, 1);
    return true;
}

void supply_ask_known(const supply_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    (void)args_known(run->reader, &keys);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool reported(const call_request *call) {
    return call->ticket.tool >= SUPPLY_TOOL_RESTOCK && call->ticket.tool < SUPPLY_TOOLS;
}

static bool open_reader(supply_ask_work *work, const call_request *call, const ev_view *view, supply_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

void supply_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    supply_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    supply_ask_work work;
    supply_ask_run run = {.call = event, .reader = &work.reader, .book = supply_ask_read_book(view), .scratch = scratch, .out = out};
    core_str_t broken = core_str_from_cstr(supply_ask_broken_text);
    core_str_t unknown = core_str_from_cstr(supply_ask_unknown_text);
    (void)head;
    if (!envelope_holds(event) || reported(event)) return;
    if (event->ticket.tool >= SUPPLY_TOOLS) {
        supply_ask_reply(&run, fill_text, &unknown, 1);
        return;
    }
    if (run.book == NULL || scratch == NULL || scratch_bytes < sizeof *scratch || !open_reader(&work, event, view, scratch)) {
        supply_ask_reply(&run, fill_text, &broken, 1);
        return;
    }
    supply_ask_tools[event->ticket.tool](&run);
}
