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
    {.kind = CHANNELS_OUTCALL_REQUEST_HEADERS, .most = 1, .entry = &outcall_request_headers_entry},
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = CHANNELS_REFUSAL_TEXT, .most = 1, .entry = &channels_refusal_text_entry},
};

static const ev_handler viber_handlers[] = {
    {.kind = CHANNELS_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = viber_thunk_go,
     .emits = viber_go_emits, .emit_count = sizeof viber_go_emits / sizeof viber_go_emits[0]},
};

static const ev_read viber_reads[] = {
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "channels.viber_parse", .bytes = sizeof(viber_go_table)},
};

const ev_module viber_module = {
    .name = "channels.viber_request",
    .handlers = viber_handlers,
    .handler_count = sizeof viber_handlers / sizeof viber_handlers[0],
    .reads = viber_reads,
    .read_count = sizeof viber_reads / sizeof viber_reads[0],
    .scratch_bytes = sizeof(viber_request_work),
};

const posting_content_state *viber_read_content(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_content_state));
}

const viber_go_table *viber_read_gos(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(viber_go_table));
}

unsigned char *viber_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_OUTCALL_REQUEST_HEADERS, OUTCALL_REQUEST_HEADERS_BYTES + tail_bytes);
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

unsigned char *viber_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CHANNELS_REFUSAL_TEXT, CHANNELS_REFUSAL_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
