#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/viber/src/viber_glue.h"
#include "systems/posting/channels/viber/src/viber_request_part.h"

static void viber_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    viber_on_go(view, head, &event, out);
}

static const ev_emit viber_go_emits[] = {
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler viber_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = viber_thunk_go,
     .emits = viber_go_emits, .emit_count = sizeof viber_go_emits / sizeof viber_go_emits[0]},
};

static const ev_read viber_reads[] = {
    {.selector = "viber.config", .bytes = sizeof(viber_config)},
    {.selector = "viber.draft", .bytes = sizeof(viber_draft)},
};

const ev_module viber_module = {
    .name = "viber.request",
    .handlers = viber_handlers,
    .handler_count = sizeof viber_handlers / sizeof viber_handlers[0],
    .reads = viber_reads,
    .read_count = sizeof viber_reads / sizeof viber_reads[0],
    .scratch_bytes = sizeof(viber_request_work),
};

const viber_config *viber_read_config(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(viber_config));
}

const viber_draft *viber_read_draft(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(viber_draft));
}

unsigned char *viber_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool viber_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
