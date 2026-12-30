#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_hold/src/projects_hold_glue.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static void projects_hold_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    projects_hold_on_call_asked(view, head, &event, out);
}

static const ev_emit projects_hold_call_asked_emits[] = {
    {.kind = PROJECTS_HELD, .most = 1, .entry = &project_held_entry},
    {.kind = RUN_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler projects_hold_handlers[] = {
    {.kind = RUN_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = projects_hold_thunk_call_asked, .emits = projects_hold_call_asked_emits,
     .emit_count = sizeof projects_hold_call_asked_emits / sizeof projects_hold_call_asked_emits[0]},
};

static const ev_read projects_hold_reads[] = {
    {.selector = "projects.book", .bytes = sizeof(project_book)},
};

const ev_module projects_hold_module = {
    .name = "projects.hold",
    .handlers = projects_hold_handlers,
    .handler_count = sizeof projects_hold_handlers / sizeof projects_hold_handlers[0],
    .reads = projects_hold_reads,
    .read_count = sizeof projects_hold_reads / sizeof projects_hold_reads[0],
    .scratch_bytes = sizeof(projects_hold_scratch),
};

const project_book *projects_hold_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(project_book));
}

unsigned char *projects_hold_emit_held(ev_out *out, const project_held *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PROJECTS_HELD, PROJECT_HELD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *projects_hold_emit_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
