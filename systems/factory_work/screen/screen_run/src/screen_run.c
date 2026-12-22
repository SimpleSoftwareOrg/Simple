#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/screen/screen_run/src/screen_run_glue.h"

static bool screen_run_same(const char *bytes, size_t len, const char *want) {
    return len == strlen(want) && memcmp(bytes, want, len) == 0;
}

static bool screen_run_is(const a2ui_action_t *action, const char *name, const char *source) {
    if (!screen_run_same(action->name, action->name_len, name)) return false;
    return screen_run_same(action->source_component_id, action->source_component_id_len, source);
}

uint8_t screen_run_button(const a2ui_in_event_t *event) {
    const a2ui_action_t *action;
    if (event == NULL || event->kind != A2UI_IN_ACTION) return SCREEN_RUN_NONE;
    action = &event->action;
    if (!screen_run_same(action->surface_id, action->surface_id_len, "run")) return SCREEN_RUN_NONE;
    if (screen_run_is(action, "start", "run_start")) return RUN_BUTTON_START;
    if (screen_run_is(action, "stop", "run_stop")) return RUN_BUTTON_STOP;
    return SCREEN_RUN_NONE;
}

void screen_run_on_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    screen_run_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t line = {.ptr = (const char *)tail, .len = tail_bytes};
    run_screen_pressed pressed = {.conn = 0};
    (void)head;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail == NULL || tail_bytes != event->bytes) return;
    memset(&scratch->event, 0, sizeof scratch->event);
    if (!a2ui_decode_line(&scratch->wire, line, &scratch->event)) return;
    pressed.conn = event->conn;
    pressed.button = screen_run_button(&scratch->event);
    if (pressed.button != SCREEN_RUN_NONE) (void)screen_run_emit_pressed(out, &pressed);
}
