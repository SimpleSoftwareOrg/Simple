#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

typedef void (*recipes_ask_fn)(const recipes_ask_run *run);

static const recipes_ask_fn recipes_ask_tools[RECIPES_TOOLS] = {recipes_ask_list,     recipes_ask_get,     recipes_ask_set,
                                                                recipes_ask_remove,   recipes_ask_set_size, recipes_ask_missing,
                                                                recipes_ask_drain};

static const char recipes_ask_broken_text[] = "Failed: the recipes are not available.";
static const char recipes_ask_nobody_text[] = "Refused: you are not signed in as a person; nothing was changed.";

typedef struct recipes_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} recipes_ask_work;

static void fill_text(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, RECIPES_ASK_SHAPE_LINE);
    rows_text(builder, RECIPES_ASK_KEY_TEXT, *text);
    rows_literal(builder, "\n");
}

void recipes_ask_answer(const recipes_ask_run *run, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, run->call->ticket.conn, &fixed);
    unsigned char *tail = recipes_ask_emit_call_reply(run->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill_asked(reply, &fixed, tail);
    ev_commit(run->out);
}

void recipes_ask_reply(const recipes_ask_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error) {
    rows_reply reply = {.fill = fill, .subject = subject, .is_error = is_error};
    recipes_ask_answer(run, &reply);
}

void recipes_ask_fail_text(const recipes_ask_run *run, const char *text) {
    core_str_t shown = core_str_from_cstr(text);
    recipes_ask_reply(run, fill_text, &shown, 1);
}

void recipes_ask_say_failure(const recipes_ask_run *run) {
    core_str_t text = core_buf_str(run->reader->text);
    recipes_ask_reply(run, fill_text, &text, 1);
}

bool recipes_ask_refused(const recipes_ask_run *run) {
    if (!args_failing(run->reader)) return false;
    recipes_ask_say_failure(run);
    return true;
}

bool recipes_ask_nobody(const recipes_ask_run *run) {
    core_str_t text = core_str_from_cstr(recipes_ask_nobody_text);
    if (run->call->ticket.person != 0u) return false;
    recipes_ask_reply(run, fill_text, &text, 1);
    return true;
}

void recipes_ask_known(const recipes_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    args_known(run->reader, &keys);
}

void recipes_ask_fail_id(args_reader *reader, const char *head, uint32_t number, const char *rest) {
    if (args_failing(reader)) return;
    args_fail(reader, head);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(rest));
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool open_reader(recipes_ask_work *work, const call_request *call, const ev_view *view, recipes_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= RECIPES_TOOLS || tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

void recipes_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    recipes_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    recipes_ask_work work;
    recipes_ask_run run = {.call = event, .reader = &work.reader, .book = recipes_ask_read_book(view),
                           .sold = recipes_ask_read_sold(view), .scratch = scratch, .out = out};
    core_str_t broken = core_str_from_cstr(recipes_ask_broken_text);
    (void)head;
    if (!envelope_holds(event)) return;
    if (run.book == NULL || run.sold == NULL || scratch == NULL || scratch_bytes < sizeof *scratch || !open_reader(&work, event, view, scratch)) {
        recipes_ask_reply(&run, fill_text, &broken, 1);
        return;
    }
    recipes_ask_tools[event->ticket.tool](&run);
}
