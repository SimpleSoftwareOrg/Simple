#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

typedef struct mix_attend_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} mix_attend_work;

static void fill_failure(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, MIX_ATTEND_SHAPE_LINE);
    rows_literal(builder, "Failed: ");
    rows_text(builder, MIX_ATTEND_KEY_NAME, *text);
}

void mix_attend_reply(const call_request *call, const rows_reply *answer, ev_out *out) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(answer, call->ticket.conn, &fixed);
    unsigned char *tail = mix_attend_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(answer, tail, bytes);
    ev_commit(out);
}

void mix_attend_fail(const call_request *call, core_str_t text, ev_out *out) {
    rows_reply answer = {.fill = fill_failure, .subject = &text, .is_error = 1};
    mix_attend_reply(call, &answer, out);
}

static bool asked_here(const call_request *call) {
    uint16_t tool = call->ticket.tool;
    return (tool >= MIX_TOOL_ATTENDANCE && tool <= MIX_TOOL_ENTRIES) || tool == MIX_TOOL_SET_FREE;
}

static bool states_ready(const mix_attend_run *run) {
    if (run->book == NULL || run->entries == NULL || run->schemes == NULL) return false;
    return run->free_book != NULL && run->scratch != NULL;
}

static bool well_asked(const mix_attend_run *run, const ev_view *view, uint32_t scratch_bytes) {
    uint32_t tail_bytes = 0;
    if (ev_view_tail(view, &tail_bytes) == NULL && tail_bytes != 0u) return false;
    if (run->call->ticket.reserved != 0u || tail_bytes != run->call->args_bytes || tail_bytes > CALL_ARGS_MAX) return false;
    if (!states_ready(run)) return false;
    return scratch_bytes >= sizeof *run->scratch;
}

static const char *refusal(const mix_attend_run *run, const ev_view *view, const ev_head *head, uint32_t scratch_bytes) {
    uint8_t caller = run->call->ticket.caller;
    uint16_t tool = run->call->ticket.tool;
    if (!well_asked(run, view, scratch_bytes)) return "the attendance views are not available.";
    if (tool == MIX_TOOL_ENTRIES && caller != CALL_CALLER_PERSON) return "only a person may set the entry products.";
    if (tool == MIX_TOOL_SET_FREE && caller != CALL_CALLER_PERSON) return "only a person may set free entrances.";
    if (tool == MIX_TOOL_SET_FREE && !ev_time_known(head)) return "the time is not known.";
    if (caller < CALL_CALLER_PERSON || caller > CALL_CALLER_LOGGED) return "the attendance views are not available.";
    return NULL;
}

static bool open_args(mix_attend_work *work, const ev_view *view, mix_attend_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes > 0u) memcpy(scratch->args, tail, tail_bytes);
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = scratch->args, .len = tail_bytes}, &work->text);
}

static void set_entries(mix_attend_run *run, ev_out *out) {
    rows_reply shown = {.fill = mix_attend_fill_set, .subject = run, .is_error = 0};
    if (!mix_attend_emit_entries_set(out, &run->wanted)) {
        mix_attend_fail(run->call, core_str_from_cstr("the entry products could not be kept."), out);
        return;
    }
    mix_attend_reply(run->call, &shown, out);
}

static bool parse_tool(mix_attend_run *run, uint16_t tool) {
    if (tool == MIX_TOOL_ATTENDANCE) return mix_attend_parse_night(run);
    if (tool == MIX_TOOL_NIGHTS) return mix_attend_parse_range(run);
    return mix_attend_parse_products(run);
}

static void answer(mix_attend_run *run, ev_out *out) {
    uint16_t tool = run->call->ticket.tool;
    rows_reply shown = {.fill = tool == MIX_TOOL_NIGHTS ? mix_attend_fill_range : mix_attend_fill_night, .subject = run};
    if (tool == MIX_TOOL_SET_FREE) {
        mix_attend_set_free(run, out);
        return;
    }
    if (!parse_tool(run, tool)) {
        mix_attend_fail(run->call, core_buf_str(run->reader->text), out);
        return;
    }
    if (tool == MIX_TOOL_ENTRIES) {
        set_entries(run, out);
        return;
    }
    mix_attend_scan(run);
    mix_attend_reply(run->call, &shown, out);
}

void mix_attend_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    mix_attend_work work;
    mix_attend_run run = {.call = event, .book = mix_attend_read_book(view), .entries = mix_attend_read_entries(view),
                          .schemes = mix_attend_read_schemes(view), .free_book = mix_attend_read_free(view),
                          .scratch = ev_scratch(out, &scratch_bytes), .reader = &work.reader, .now_us = head->time_us};
    const char *refused = NULL;
    if (!asked_here(event)) return;
    refused = refusal(&run, view, head, scratch_bytes);
    if (refused != NULL) {
        mix_attend_fail(event, core_str_from_cstr(refused), out);
        return;
    }
    if (!open_args(&work, view, run.scratch)) {
        mix_attend_fail(event, work.text.len > 0u ? core_buf_str(&work.text) : core_str_from_cstr("the arguments are not a JSON object."), out);
        return;
    }
    answer(&run, out);
}
