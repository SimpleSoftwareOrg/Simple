#include <string.h>

#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

typedef struct mix_scheme_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} mix_scheme_work;

static void fill_failure(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, MIX_SCHEME_SHAPE_LINE);
    rows_literal(builder, "Failed: ");
    rows_text(builder, MIX_SCHEME_KEY_NAME, *text);
}

static void reply(const call_request *call, const rows_reply *answer, ev_out *out) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(answer, call->ticket.conn, &fixed);
    unsigned char *tail = mix_scheme_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(answer, tail, bytes);
    ev_commit(out);
}

static void fail(const call_request *call, core_str_t text, ev_out *out) {
    rows_reply answer = {.fill = fill_failure, .subject = &text, .is_error = 1};
    reply(call, &answer, out);
}

static bool well_asked(const mix_scheme_run *run, const ev_view *view, uint32_t scratch_bytes) {
    uint32_t tail_bytes = 0;
    (void)ev_view_tail(view, &tail_bytes);
    if (run->call->ticket.reserved != 0u || tail_bytes != run->call->args_bytes || tail_bytes > CALL_ARGS_MAX) return false;
    if (run->book == NULL || run->sales == NULL || run->scratch == NULL) return false;
    return scratch_bytes >= sizeof *run->scratch;
}

static const char *refusal(const mix_scheme_run *run, const ev_view *view, uint32_t scratch_bytes) {
    uint8_t caller = run->call->ticket.caller;
    if (!well_asked(run, view, scratch_bytes)) return "the price schemes are not available.";
    if (run->call->ticket.tool == MIX_TOOL_SET_SCHEME && caller != CALL_CALLER_PERSON) return "only a person may set a price scheme.";
    if (caller < CALL_CALLER_PERSON || caller > CALL_CALLER_LOGGED) return "the price schemes are not available.";
    return NULL;
}

static bool open_args(mix_scheme_work *work, const ev_view *view, mix_scheme_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes > 0u) memcpy(scratch->args, tail, tail_bytes);
    memset(&scratch->wanted, 0, sizeof scratch->wanted);
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = scratch->args, .len = tail_bytes}, &work->text);
}

static bool keep(const mix_scheme_run *run, ev_out *out) {
    uint32_t bytes = run->scratch->wanted.key.count * (uint32_t)sizeof run->scratch->wanted.rows[0];
    unsigned char *tail = mix_scheme_emit_scheme_set(out, &run->scratch->wanted.key, bytes);
    if (tail == NULL) return false;
    if (bytes > 0u) memcpy(tail, run->scratch->wanted.rows, bytes);
    ev_commit(out);
    return true;
}

static void answer(mix_scheme_run *run, ev_out *out) {
    bool setting = run->call->ticket.tool == MIX_TOOL_SET_SCHEME;
    rows_reply shown = {.fill = setting ? mix_scheme_fill_set : mix_scheme_fill_all, .subject = run};
    if (!(setting ? mix_scheme_parse(run) : mix_scheme_empty_args(run))) {
        fail(run->call, core_buf_str(run->reader->text), out);
        return;
    }
    if (setting && !keep(run, out)) {
        fail(run->call, core_str_from_cstr("the price scheme could not be kept."), out);
        return;
    }
    reply(run->call, &shown, out);
}

void mix_scheme_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    mix_scheme_work work;
    mix_scheme_run run = {.call = event, .book = mix_scheme_read_book(view), .sales = mix_scheme_read_sales(view),
                          .scratch = ev_scratch(out, &scratch_bytes), .reader = &work.reader, .now_us = head->time_us};
    const char *refused = NULL;
    if (event->ticket.tool != MIX_TOOL_SET_SCHEME && event->ticket.tool != MIX_TOOL_SCHEMES) return;
    refused = refusal(&run, view, scratch_bytes);
    if (refused != NULL) {
        fail(event, core_str_from_cstr(refused), out);
        return;
    }
    if (!open_args(&work, view, run.scratch)) {
        fail(event, work.text.len > 0u ? core_buf_str(&work.text) : core_str_from_cstr("the arguments are not a JSON object."), out);
        return;
    }
    answer(&run, out);
}
