#include <stddef.h>
#include <string.h>

#include "tools/crew/examples/04/lampdesk.h"
#include "tools/crew/examples/04/src/lampdesk_glue.h"

static void lampdesk_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    lamp_asked event;
    memcpy(&event, payload, sizeof event);
    lampdesk_on_asked(view, head, &event, out);
}

static const ev_emit lampdesk_asked_emits[] = {{.kind = LAMP_TOLD, .most = 1, .entry = &lamp_told_entry}};

static const ev_handler lampdesk_handlers[] = {
    {.kind = LAMP_ASKED, .least = sizeof(lamp_asked), .entry = &lamp_asked_entry, .handle = lampdesk_thunk_asked,
     .emits = lampdesk_asked_emits, .emit_count = sizeof lampdesk_asked_emits / sizeof lampdesk_asked_emits[0]},
};

static const ev_read lampdesk_reads[] = {{.selector = "lamp.lights", .bytes = sizeof(lamp_lights)}};

const ev_module lampdesk_module = {
    .name = "lamp.desk",
    .handlers = lampdesk_handlers,
    .handler_count = sizeof lampdesk_handlers / sizeof lampdesk_handlers[0],
    .reads = lampdesk_reads,
    .read_count = sizeof lampdesk_reads / sizeof lampdesk_reads[0],
};

const lamp_lights *lampdesk_read_lights(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(lamp_lights));
}

bool lampdesk_emit_told(ev_out *out, const lamp_told *event) {
    unsigned char *payload = ev_reserve(out, LAMP_TOLD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
