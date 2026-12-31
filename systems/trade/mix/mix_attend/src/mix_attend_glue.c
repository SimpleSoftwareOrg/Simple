#include <stddef.h>
#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

static void mix_attend_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mix_attend_on_call_asked(view, head, &event, out);
}

static void mix_attend_entries_thunk_entries_set(void *state, const ev_head *head, const unsigned char *payload) {
    mix_entries_set event;
    memcpy(&event, payload, sizeof event);
    mix_attend_entries_on_entries_set(state, head, &event);
}

static const ev_emit mix_attend_call_asked_emits[] = {
    {.kind = MIX_ENTRIES_SET, .most = 1, .entry = &mix_entries_set_entry},
    {.kind = MIX_FREE_SET, .most = 1, .entry = &mix_free_set_entry},
    {.kind = MIX_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mix_attend_handlers[] = {
    {.kind = MIX_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = mix_attend_thunk_call_asked,
     .emits = mix_attend_call_asked_emits,
     .emit_count = sizeof mix_attend_call_asked_emits / sizeof mix_attend_call_asked_emits[0]},
};

static const ev_fold mix_attend_entries_folds[] = {
    {.kind = MIX_ENTRIES_SET, .least = sizeof(mix_entries_set), .entry = &mix_entries_set_entry,
     .fold = mix_attend_entries_thunk_entries_set},
};

static const ev_selector mix_attend_selectors[] = {
    {.name = "mix.entries", .offset = offsetof(mix_attend_state, book), .bytes = sizeof(mix_attend_book),
     .folds = mix_attend_entries_folds, .fold_count = sizeof mix_attend_entries_folds / sizeof mix_attend_entries_folds[0]},
};

static const ev_read mix_attend_reads[] = {
    {.selector = "mix.entries", .bytes = sizeof(mix_attend_book)},
    {.selector = "mix.book", .bytes = sizeof(mix_sales_book)},
    {.selector = "mix.schemes", .bytes = sizeof(mix_scheme_book)},
    {.selector = "mix.free", .bytes = sizeof(mix_free_book)},
};

const ev_module mix_attend_module = {
    .name = "mix.attend",
    .handlers = mix_attend_handlers,
    .handler_count = sizeof mix_attend_handlers / sizeof mix_attend_handlers[0],
    .reads = mix_attend_reads,
    .read_count = sizeof mix_attend_reads / sizeof mix_attend_reads[0],
    .selectors = mix_attend_selectors,
    .selector_count = sizeof mix_attend_selectors / sizeof mix_attend_selectors[0],
    .state_bytes = sizeof(mix_attend_state),
    .scratch_bytes = sizeof(mix_attend_scratch),
};

const mix_attend_book *mix_attend_read_entries(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mix_attend_book));
}

const mix_sales_book *mix_attend_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mix_sales_book));
}

const mix_scheme_book *mix_attend_read_schemes(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(mix_scheme_book));
}

const mix_free_book *mix_attend_read_free(const ev_view *view) {
    enum { row = 3 };
    return ev_view_state(view, row, sizeof(mix_free_book));
}

bool mix_attend_emit_entries_set(ev_out *out, const mix_entries_set *event) {
    unsigned char *payload = ev_reserve(out, MIX_ENTRIES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *mix_attend_emit_free_set(ev_out *out, const mix_free_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_FREE_SET, MIX_FREE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *mix_attend_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MIX_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
