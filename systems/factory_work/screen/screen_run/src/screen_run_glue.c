#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/screen/screen_run/src/screen_run_glue.h"

static void screen_run_thunk_action(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ui_action event;
    memcpy(&event, payload, sizeof event);
    screen_run_on_action(view, head, &event, out);
}

static const ev_emit screen_run_action_emits[] = {
    {.kind = RUN_ASKED, .most = 1, .entry = &run_asked_entry},
    {.kind = RUN_SHOW_ASKED, .most = 1, .entry = &run_show_asked_entry},
    {.kind = RUN_START_ASKED, .most = 1, .entry = &run_start_asked_entry},
    {.kind = RUN_AGAIN_ASKED, .most = 1, .entry = &run_again_asked_entry},
};

static const ev_handler screen_run_handlers[] = {
    {.kind = SCREEN_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry, .handle = screen_run_thunk_action,
     .emits = screen_run_action_emits, .emit_count = sizeof screen_run_action_emits / sizeof screen_run_action_emits[0]},
};

const ev_module screen_run_module = {
    .name = "screen.run",
    .handlers = screen_run_handlers,
    .handler_count = sizeof screen_run_handlers / sizeof screen_run_handlers[0],
    .scratch_bytes = sizeof(screen_run_scratch),
};

bool screen_run_emit_asked(ev_out *out, const run_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool screen_run_emit_start(ev_out *out, const run_start_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_START_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool screen_run_emit_show(ev_out *out, const run_show_asked *event) {
    unsigned char *payload = ev_reserve(out, RUN_SHOW_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool screen_run_emit_again(ev_out *out, const run_again_asked *event, const char *note) {
    unsigned char *payload = ev_reserve(out, RUN_AGAIN_ASKED, RUN_AGAIN_ASKED_BYTES + (uint32_t)event->note_bytes);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    memcpy(payload + sizeof *event, note, event->note_bytes);
    ev_commit(out);
    return true;
}
