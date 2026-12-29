#include <stddef.h>
#include <string.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

static void screens_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    screens_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit screens_ask_call_asked_emits[] = {
    {.kind = SCREENS_TRIED, .most = 1, .entry = &screenbook_tried_entry},
    {.kind = SCREENS_KEPT, .most = 1, .entry = &screenbook_kept_entry},
    {.kind = SCREENS_DROPPED, .most = 1, .entry = &screenbook_dropped_entry},
    {.kind = SCREENS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler screens_ask_handlers[] = {
    {.kind = SCREENS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = screens_ask_thunk_call_asked,
     .emits = screens_ask_call_asked_emits,
     .emit_count = sizeof screens_ask_call_asked_emits / sizeof screens_ask_call_asked_emits[0]},
};

static const ev_read screens_ask_reads[] = {
    {.selector = "screens.people", .bytes = sizeof(screens_people_book)},
    {.selector = "screenbook.book", .bytes = sizeof(screenbook_book)},
};

const ev_module screens_ask_module = {
    .name = "screens.ask",
    .handlers = screens_ask_handlers,
    .handler_count = sizeof screens_ask_handlers / sizeof screens_ask_handlers[0],
    .reads = screens_ask_reads,
    .read_count = sizeof screens_ask_reads / sizeof screens_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(screens_ask_scratch),
};

unsigned char *screens_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SCREENS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *screens_ask_emit_tried(ev_out *out, const screenbook_tried *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SCREENS_TRIED, SCREENBOOK_TRIED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *screens_ask_emit_kept(ev_out *out, const screenbook_kept *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SCREENS_KEPT, SCREENBOOK_KEPT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *screens_ask_emit_dropped(ev_out *out, const screenbook_dropped *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SCREENS_DROPPED, SCREENBOOK_DROPPED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const screens_people_book *screens_ask_read_people(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(screens_people_book));
}

const screenbook_book *screens_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(screenbook_book));
}
