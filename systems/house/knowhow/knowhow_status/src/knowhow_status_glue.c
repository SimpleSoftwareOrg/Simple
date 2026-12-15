#include <stddef.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_status/src/knowhow_status_glue.h"

static void knowhow_status_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    knowhow_status_on_call_asked(view, head, &event, out);
}

static const ev_emit knowhow_status_call_asked_emits[] = {
    {.kind = KNOWHOW_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler knowhow_status_handlers[] = {
    {.kind = KNOWHOW_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = knowhow_status_thunk_call_asked, .emits = knowhow_status_call_asked_emits,
     .emit_count = sizeof knowhow_status_call_asked_emits / sizeof knowhow_status_call_asked_emits[0]},
};

static const ev_read knowhow_status_reads[] = {
    {.selector = "knowhow.tally", .bytes = sizeof(knowhow_tally_saw)},
};

const ev_module knowhow_status_module = {
    .name = "knowhow.status",
    .handlers = knowhow_status_handlers,
    .handler_count = sizeof knowhow_status_handlers / sizeof knowhow_status_handlers[0],
    .reads = knowhow_status_reads,
    .read_count = sizeof knowhow_status_reads / sizeof knowhow_status_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *knowhow_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KNOWHOW_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const knowhow_tally_saw *knowhow_status_read_tally(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(knowhow_tally_saw));
}
