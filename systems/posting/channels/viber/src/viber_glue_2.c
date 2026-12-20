#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/viber/src/viber_glue.h"
#include "systems/posting/channels/viber/src/viber_parse_part.h"

static void viber_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    viber_on_answered(view, head, &event, out);
}

static const ev_emit viber_answered_emits[] = {
    {.kind = CHANNELS_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = CHANNELS_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
};

static const ev_handler viber_handlers[] = {
    {.kind = CHANNELS_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = viber_thunk_answered,
     .emits = viber_answered_emits, .emit_count = sizeof viber_answered_emits / sizeof viber_answered_emits[0]},
};

static const ev_read viber_reads[] = {
    {.selector = "viber.config", .bytes = sizeof(viber_config)},
    {.selector = "viber.draft", .bytes = sizeof(viber_draft)},
};

const ev_module viber_2_module = {
    .name = "viber.parse",
    .handlers = viber_handlers,
    .handler_count = sizeof viber_handlers / sizeof viber_handlers[0],
    .reads = viber_reads,
    .read_count = sizeof viber_reads / sizeof viber_reads[0],
    .scratch_bytes = sizeof(viber_parse_work),
};
