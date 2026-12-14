#include <string.h>

#include "systems/trade/mix/mix_views/src/mix_views_part.h"

typedef struct mix_views_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} mix_views_work;

typedef bool (*mix_views_parse)(mix_views_run *run);

static bool parse_products(mix_views_run *run) {
    return mix_views_parse_range(run, true);
}

static bool parse_categories(mix_views_run *run) {
    return mix_views_parse_range(run, false);
}

static const mix_views_parse parsers[MIX_TOOLS] = {NULL, mix_views_parse_receipts, parse_products, parse_categories,
                                                   mix_views_parse_night};
static const rows_fill_fn fillers[MIX_TOOLS] = {NULL, mix_views_fill_receipts, mix_views_fill_products,
                                                mix_views_fill_categories, mix_views_fill_hours};

static void fill_failure(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Failed: ");
    rows_text(builder, MIX_VIEWS_KEY_NAME, *text);
}

static void reply(const call_request *call, const rows_reply *answer, ev_out *out) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(answer, call->ticket.conn, &fixed);
    unsigned char *tail = mix_views_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(answer, tail, bytes);
    ev_commit(out);
}

static void fail(const call_request *call, core_str_t text, ev_out *out) {
    rows_reply answer = {.fill = fill_failure, .subject = &text, .is_error = 1};
    reply(call, &answer, out);
}

static bool asked_here(const call_request *call, const ev_view *view) {
    uint32_t tail_bytes = 0;
    (void)ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool < MIX_TOOL_RECEIPTS || call->ticket.tool >= MIX_TOOL_COUNT) return false;
    if (call->ticket.reserved != 0u || tail_bytes != call->args_bytes || tail_bytes > CALL_ARGS_MAX) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool open_args(mix_views_work *work, const ev_view *view, mix_views_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes > 0u) memcpy(scratch->args, tail, tail_bytes);
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = scratch->args, .len = tail_bytes}, &work->text);
}

static void answer(mix_views_run *run, ev_out *out) {
    uint16_t tool = run->call->ticket.tool;
    rows_reply shown = {.fill = fillers[tool], .subject = run, .is_error = 0};
    if (!parsers[tool](run)) {
        fail(run->call, core_buf_str(run->reader->text), out);
        return;
    }
    if (tool == MIX_TOOL_RECEIPTS) mix_views_pick_receipts(run);
    else mix_views_scan(run);
    reply(run->call, &shown, out);
}

void mix_views_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    mix_views_scratch *scratch = ev_scratch(out, &scratch_bytes);
    mix_views_work work;
    mix_views_run run = {.call = event, .book = mix_views_read_book(view), .scratch = scratch, .reader = &work.reader};
    (void)head;
    if (!asked_here(event, view)) return;
    if (run.book == NULL || scratch == NULL || scratch_bytes < sizeof *scratch) {
        fail(event, core_str_from_cstr("the sales views are not available."), out);
        return;
    }
    if (!open_args(&work, view, scratch)) {
        fail(event, work.text.len > 0u ? core_buf_str(&work.text) : core_str_from_cstr("the arguments are not a JSON object."), out);
        return;
    }
    answer(&run, out);
}
