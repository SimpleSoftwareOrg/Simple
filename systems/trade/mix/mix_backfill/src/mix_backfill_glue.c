#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_backfill/src/mix_backfill_part.h"

static void mix_backfill_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mix_backfill_on_call_asked(view, head, &event, out);
}

static void mix_backfill_book_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    mix_backfill_wanted event;
    memcpy(&event, payload, sizeof event);
    mix_backfill_book_on_wanted(state, head, &event);
}

static const ev_emit mix_backfill_call_asked_emits[] = {
    {.kind = MIX_BACKFILL_WANTED, .most = 1, .entry = &mix_backfill_wanted_entry},
    {.kind = MIX_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mix_backfill_handlers[] = {
    {.kind = MIX_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = mix_backfill_thunk_call_asked,
     .emits = mix_backfill_call_asked_emits,
     .emit_count = sizeof mix_backfill_call_asked_emits / sizeof mix_backfill_call_asked_emits[0]},
};

static const ev_fold mix_backfill_book_folds[] = {
    {.kind = MIX_BACKFILL_WANTED, .least = sizeof(mix_backfill_wanted), .entry = &mix_backfill_wanted_entry,
     .fold = mix_backfill_book_thunk_wanted},
};

static const ev_selector mix_backfill_selectors[] = {
    {.name = "mix.backfill", .offset = offsetof(mix_backfill_state, book), .bytes = sizeof(mix_backfill_book),
     .folds = mix_backfill_book_folds, .fold_count = sizeof mix_backfill_book_folds / sizeof mix_backfill_book_folds[0]},
};

const ev_module mix_backfill_module = {
    .name = "mix.backfill",
    .handlers = mix_backfill_handlers,
    .handler_count = sizeof mix_backfill_handlers / sizeof mix_backfill_handlers[0],
    .selectors = mix_backfill_selectors,
    .selector_count = sizeof mix_backfill_selectors / sizeof mix_backfill_selectors[0],
    .state_bytes = sizeof(mix_backfill_state),
    .scratch_bytes = sizeof(mix_backfill_scratch),
};

unsigned char *mix_backfill_emit_backfill_wanted(ev_out *out, const mix_backfill_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_BACKFILL_WANTED, MIX_BACKFILL_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *mix_backfill_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
