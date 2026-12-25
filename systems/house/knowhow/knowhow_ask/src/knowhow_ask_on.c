#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static const char knowhow_ask_broken_text[] = "Failed: the know-how base is not available.";
static const char knowhow_ask_args_text[] = "Refused: the arguments must be one JSON object of at most 65,472 bytes.";

typedef struct knowhow_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} knowhow_ask_work;

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool == KNOWHOW_TOOL_STATUS || call->ticket.tool >= KNOWHOW_TOOLS) return false;
    if (call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static void dispatch_mark(uint16_t tool, const knowhow_ask_run *run) {
    switch (tool) {
    case KNOWHOW_TOOL_LINK: knowhow_ask_link(run); break;
    case KNOWHOW_TOOL_CHECK: knowhow_ask_check(run); break;
    case KNOWHOW_TOOL_ARCHIVE: knowhow_ask_archive(run); break;
    case KNOWHOW_TOOL_REQUIRE: knowhow_ask_require(run); break;
    default: knowhow_ask_mark_read(run); break;
    }
}

static void dispatch_write(uint16_t tool, const knowhow_ask_run *run) {
    switch (tool) {
    case KNOWHOW_TOOL_CREATE: knowhow_ask_create(run); break;
    case KNOWHOW_TOOL_UPDATE: knowhow_ask_update(run); break;
    case KNOWHOW_TOOL_RESTORE: knowhow_ask_restore(run); break;
    default: dispatch_mark(tool, run); break;
    }
}

static void dispatch(uint16_t tool, const knowhow_ask_run *run) {
    switch (tool) {
    case KNOWHOW_TOOL_GET: knowhow_ask_get(run); break;
    case KNOWHOW_TOOL_LIST: knowhow_ask_list(run); break;
    case KNOWHOW_TOOL_SEARCH: knowhow_ask_search(run); break;
    case KNOWHOW_TOOL_HISTORY: knowhow_ask_history(run); break;
    default: dispatch_write(tool, run); break;
    }
}

bool knowhow_ask_open(const ev_view *view, const ev_head *head, ev_out *out, knowhow_ask_run *run) {
    uint32_t scratch_bytes = 0;
    run->head = head;
    run->out = out;
    run->scratch = ev_scratch(out, &scratch_bytes);
    run->facts = (knowhow_ask_facts){.roles = knowhow_ask_read_roles(view), .book = knowhow_ask_read_book(view),
                                     .text = knowhow_ask_read_text(view), .receipts = knowhow_ask_read_receipts(view)};
    if (run->scratch == NULL || scratch_bytes < sizeof *run->scratch) return false;
    if (run->facts.roles == NULL || run->facts.receipts == NULL) return false;
    return run->facts.book != NULL && run->facts.text != NULL;
}

static bool open_reader(knowhow_ask_work *work, const ev_view *view, knowhow_ask_run *run) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

void knowhow_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    knowhow_ask_work work;
    knowhow_ask_run run = {.call = event};
    if (!envelope_holds(event)) return;
    if (!knowhow_ask_open(view, head, out, &run)) {
        knowhow_ask_say(out, event->ticket.conn, knowhow_ask_broken_text, 1);
        return;
    }
    if (!open_reader(&work, view, &run)) {
        knowhow_ask_say(out, event->ticket.conn, knowhow_ask_args_text, 1);
        return;
    }
    run.caller = house_roles_caller(run.facts.roles, &event->ticket);
    dispatch(event->ticket.tool, &run);
}

void knowhow_ask_reply(ev_out *out, uint64_t conn, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, conn, &fixed);
    unsigned char *tail = knowhow_ask_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill_asked(reply, &fixed, tail);
    ev_commit(out);
}

void knowhow_ask_say(ev_out *out, uint64_t conn, const char *text, uint8_t is_error) {
    core_str_t line = core_str_from_cstr(text);
    rows_reply reply = {.fill = knowhow_ask_fill_line, .subject = &line, .is_error = is_error};
    knowhow_ask_reply(out, conn, &reply);
}

bool knowhow_ask_refused(const knowhow_ask_run *run) {
    core_str_t text;
    rows_reply reply = {.fill = knowhow_ask_fill_line, .subject = &text, .is_error = 1};
    if (!args_failing(run->reader)) return false;
    text = core_buf_str(run->reader->text);
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
    return true;
}

void knowhow_ask_known(const knowhow_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    (void)args_known(run->reader, &keys);
}

static void fill_note(rows *builder, const void *subject) {
    const knowhow_ask_note *note = subject;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, note->head);
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, note->first);
    if (note->middle != NULL) {
        rows_literal(builder, note->middle);
        rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, note->second);
    }
    rows_literal(builder, note->tail);
    rows_literal(builder, "\n");
}

void knowhow_ask_noted(const knowhow_ask_run *run, const knowhow_ask_note *note) {
    rows_reply reply = {.fill = fill_note, .subject = note};
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

void knowhow_ask_fail_number(args_reader *reader, const char *head, uint64_t number, const char *rest) {
    if (args_failing(reader)) return;
    args_fail(reader, head);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(rest));
}
