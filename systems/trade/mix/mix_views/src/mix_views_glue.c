#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_views/src/mix_views_part.h"

static void mix_views_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mix_views_on_call_asked(view, head, &event, out);
}

static const ev_emit mix_views_call_asked_emits[] = {
    {.kind = MIX_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mix_views_handlers[] = {
    {.kind = MIX_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = mix_views_thunk_call_asked,
     .emits = mix_views_call_asked_emits, .emit_count = sizeof mix_views_call_asked_emits / sizeof mix_views_call_asked_emits[0]},
};

static const ev_read mix_views_reads[] = {
    {.selector = "mix.book", .bytes = sizeof(mix_sales_book)},
};

const ev_module mix_views_module = {
    .name = "mix.views",
    .handlers = mix_views_handlers,
    .handler_count = sizeof mix_views_handlers / sizeof mix_views_handlers[0],
    .reads = mix_views_reads,
    .read_count = sizeof mix_views_reads / sizeof mix_views_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(mix_views_scratch),
};

unsigned char *mix_views_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const mix_sales_book *mix_views_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mix_sales_book));
}
