#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_status/src/mix_status_glue.h"

static void mix_status_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mix_status_on_call_asked(view, head, &event, out);
}

static const ev_emit mix_status_call_asked_emits[] = {
    {.kind = MIX_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mix_status_handlers[] = {
    {.kind = MIX_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = mix_status_thunk_call_asked,
     .emits = mix_status_call_asked_emits, .emit_count = sizeof mix_status_call_asked_emits / sizeof mix_status_call_asked_emits[0]},
};

static const ev_read mix_status_reads[] = {
    {.selector = "mix.book", .bytes = sizeof(mix_sales_book)},
    {.selector = "mix.backfill", .bytes = sizeof(mix_backfill_book)},
};

const ev_module mix_status_module = {
    .name = "mix.status",
    .handlers = mix_status_handlers,
    .handler_count = sizeof mix_status_handlers / sizeof mix_status_handlers[0],
    .reads = mix_status_reads,
    .read_count = sizeof mix_status_reads / sizeof mix_status_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *mix_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const mix_sales_book *mix_status_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mix_sales_book));
}

const mix_backfill_book *mix_status_read_backfill(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mix_backfill_book));
}
