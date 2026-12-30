#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_backfill/src/mix_backfill_part.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

enum { MICROS_PER_SECOND = 1000000 };

typedef struct mix_backfill_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} mix_backfill_work;

static void fill_failure(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, MIX_BACKFILL_SHAPE_LINE);
    rows_literal(builder, "Failed: ");
    rows_text(builder, MIX_BACKFILL_KEY_TEXT, *text);
}

static void fill_asked(rows *builder, const void *subject) {
    const mix_backfill_wanted *wanted = subject;
    int32_t nights = mix_backfill_nights_in(wanted->from_night, wanted->to_night);
    rows_begin(builder, MIX_BACKFILL_SHAPE_LINE);
    rows_literal(builder, "Asked to read the receipt lines of ");
    words_put_date(builder, MIX_BACKFILL_KEY_DAY, wanted->from_night);
    rows_literal(builder, " to ");
    words_put_date(builder, MIX_BACKFILL_KEY_DAY, wanted->to_night);
    rows_literal(builder, " (");
    rows_signed(builder, MIX_BACKFILL_KEY_COUNT, nights);
    rows_literal(builder, nights == 1 ? " night) again." : " nights) again.");
    rows_literal(builder, " It runs in the background, one call every 6 s, never during an event; "
                          "get_sales_status shows the progress.");
}

static void reply(const call_request *call, const rows_reply *answer, ev_out *out) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(answer, call->ticket.conn, &fixed);
    unsigned char *tail = mix_backfill_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(answer, tail, bytes);
    ev_commit(out);
}

static void fail(const call_request *call, core_str_t text, ev_out *out) {
    rows_reply answer = {.fill = fill_failure, .subject = &text, .is_error = 1};
    reply(call, &answer, out);
}

static const char *refusal(const call_request *call, const ev_view *view, const ev_head *head) {
    uint32_t tail_bytes = 0;
    if (ev_view_tail(view, &tail_bytes) == NULL && tail_bytes != 0u) return "the backfill is not available.";
    if (call->ticket.reserved != 0u || tail_bytes != call->args_bytes) return "the backfill is not available.";
    if (call->ticket.caller != CALL_CALLER_PERSON) return "only a person may ask for a backfill.";
    if (tail_bytes > MIX_BACKFILL_ARGS_BYTES) return "the arguments are too long.";
    if (!ev_time_known(head)) return "the time is not known.";
    return NULL;
}

static bool open_args(mix_backfill_work *work, const ev_view *view, mix_backfill_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes > 0u) memcpy(scratch->args, tail, tail_bytes);
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = scratch->args, .len = tail_bytes}, &work->text);
}

static void send(const call_request *call, const mix_backfill_wanted *wanted, ev_out *out) {
    rows_reply answer = {.fill = fill_asked, .subject = wanted, .is_error = 0};
    if (mix_backfill_emit_backfill_wanted(out, wanted, 0) == NULL) {
        fail(call, core_str_from_cstr("the request could not be kept."), out);
        return;
    }
    ev_commit(out);
    reply(call, &answer, out);
}

static void ask(const ev_view *view, const ev_head *head, const call_request *call, ev_out *out) {
    uint32_t scratch_bytes = 0;
    mix_backfill_scratch *scratch = ev_scratch(out, &scratch_bytes);
    mix_backfill_work work;
    mix_backfill_wanted wanted = {0};
    int32_t tonight = eutime_night(head->time_us / MICROS_PER_SECOND, MIX_SALES_UTC_OFFSET_S);
    if (scratch == NULL || scratch_bytes < sizeof *scratch) {
        fail(call, core_str_from_cstr("the backfill is not available."), out);
        return;
    }
    if (!open_args(&work, view, scratch)) {
        fail(call, work.text.len > 0u ? core_buf_str(&work.text) : core_str_from_cstr("the arguments are not a JSON object."), out);
        return;
    }
    if (!mix_backfill_parse(&work.reader, tonight, &wanted)) {
        fail(call, core_buf_str(&work.text), out);
        return;
    }
    send(call, &wanted, out);
}

void mix_backfill_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    const char *refused = NULL;
    if (event->ticket.tool != MIX_TOOL_BACKFILL) return;
    refused = refusal(event, view, head);
    if (refused != NULL) {
        fail(event, core_str_from_cstr(refused), out);
        return;
    }
    ask(view, head, event, out);
}
