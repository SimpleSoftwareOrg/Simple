#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { SHAPE_LINE = 1, KEY_TEXT = 1 };

typedef void (*screens_ask_fn)(screens_ask_run *run);

static const screens_ask_fn screens_ask_tools[SCREENS_TOOLS] = {
    [SCREENS_TOOL_LIST] = screens_ask_list, [SCREENS_TOOL_SHOW] = screens_ask_show,       [SCREENS_TOOL_GUIDE] = screens_ask_guide,
    [SCREENS_TOOL_TRY] = screens_ask_try,   [SCREENS_TOOL_KEEP] = screens_ask_keep,       [SCREENS_TOOL_UNDO] = screens_ask_undo,
    [SCREENS_TOOL_DROP] = screens_ask_drop, [SCREENS_TOOL_HISTORY] = screens_ask_history,
};

static bool envelope_holds(const call_request *call) {
    if (call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static void fill_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, SHAPE_LINE);
    rows_text(builder, KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

static void answer(ev_out *out, uint64_t conn, core_str_t text, bool failed) {
    const rows_reply reply = {.fill = fill_line, .subject = &text, .is_error = failed ? 1 : 0};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = screens_ask_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill_asked(&reply, &fixed, tail);
    ev_commit(out);
}

static core_str_t whole(const core_buf_t *text) {
    static const char longer[] = "Failed: the answer is too long for one reply. Ask for one kind or one name.";
    return core_buf_overflow(text) ? core_str_from_cstr(longer) : core_buf_str(text);
}

static bool open_scratch(screens_ask_run *run, core_buf_t *text) {
    uint32_t bytes = 0;
    run->scratch = ev_scratch(run->out, &bytes);
    if (run->scratch == NULL || bytes < sizeof *run->scratch || run->book == NULL || run->people == NULL) return false;
    core_buf_start(text, run->scratch->text, sizeof run->scratch->text);
    core_buf_start(&run->why, run->scratch->why, sizeof run->scratch->why);
    run->text = text;
    return core_arena_init(&run->arena, run->scratch->arena, sizeof run->scratch->arena);
}

static bool open_arguments(screens_ask_run *run, const ev_view *view) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    core_str_t arguments = {.ptr = (const char *)tail, .len = bytes};
    return bytes == run->call->args_bytes && args_open(&run->reader, &run->arena, arguments, run->text);
}

static bool may_ask(const screens_ask_run *run) {
    const call_ticket *ticket = &run->call->ticket;
    return ticket->caller == CALL_CALLER_PERSON && screens_people_owns(run->people, ticket->person);
}

static void refuse_whole(ev_out *out, const call_request *event, const char *words) {
    answer(out, event->ticket.conn, core_str_from_cstr(words), true);
}

static void run_tool(screens_ask_run *run) {
    if (may_ask(run)) {
        screens_ask_tools[run->call->ticket.tool](run);
    } else {
        screens_ask_refuse(run, "Refused: the screens are changed by the owners, signed in as a person. Nothing changed.");
    }
    answer(run->out, run->call->ticket.conn, whole(run->text), args_failing(&run->reader));
}

void screens_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    core_buf_t text;
    screens_ask_run run = {.call = event, .out = out, .book = screens_ask_read_book(view), .people = screens_ask_read_people(view), .now_us = head->time_us};
    if (!envelope_holds(event)) return;
    if (event->ticket.tool >= SCREENS_TOOLS) {
        refuse_whole(out, event, "Refused: this tool is not in this version. Nothing was done.");
    } else if (!open_scratch(&run, &text)) {
        refuse_whole(out, event, "Failed: the store of the screens is not available.");
    } else if (!open_arguments(&run, view)) {
        refuse_whole(out, event, "Refused: the arguments are not one JSON object, or it has too many values.");
    } else {
        run_tool(&run);
    }
}
