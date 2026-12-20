#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/instagram/src/instagram_glue.h"

static void instagram_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    instagram_on_go(view, head, &event, out);
}

static const ev_emit instagram_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler instagram_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = instagram_thunk_go, .emits = instagram_go_emits,
     .emit_count = sizeof instagram_go_emits / sizeof instagram_go_emits[0]},
};

static const ev_read instagram_reads[] = {
    {.selector = "instagram.context", .bytes = sizeof(instagram_context)},
    {.selector = "instagram.calls", .bytes = sizeof(instagram_calls)},
};

const ev_module instagram_module = {
    .name = "instagram.request",
    .handlers = instagram_handlers,
    .handler_count = sizeof instagram_handlers / sizeof instagram_handlers[0],
    .reads = instagram_reads,
    .read_count = sizeof instagram_reads / sizeof instagram_reads[0],
    .scratch_bytes = sizeof(instagram_request_work),
};

const instagram_context *instagram_read_context(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(instagram_context));
}

const instagram_calls *instagram_read_calls(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(instagram_calls));
}

unsigned char *instagram_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool instagram_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
