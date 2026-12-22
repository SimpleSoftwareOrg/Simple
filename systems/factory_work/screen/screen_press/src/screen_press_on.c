#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/factory_work/screen/screen_press/src/screen_press_glue.h"

static bool screen_press_same(const char *bytes, size_t len, const char *want) {
    return len == strlen(want) && memcmp(bytes, want, len) == 0;
}

static bool screen_press_is_add(const a2ui_in_event_t *event) {
    const a2ui_action_t *action = &event->action;
    if (event->kind != A2UI_IN_ACTION) return false;
    if (!screen_press_same(action->name, action->name_len, "add")) return false;
    if (!screen_press_same(action->surface_id, action->surface_id_len, "skeleton")) return false;
    return screen_press_same(action->source_component_id, action->source_component_id_len, "add_button");
}

void screen_press_on_ui_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    screen_press_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t line = {.ptr = (const char *)tail, .len = tail_bytes};
    screen_pressed pressed = {.conn = event->conn, .button = SCREEN_BUTTON_ADD};
    (void)head;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail == NULL || tail_bytes != event->bytes) return;
    memset(&scratch->event, 0, sizeof scratch->event);
    if (!a2ui_decode_line(&scratch->wire, line, &scratch->event) || !screen_press_is_add(&scratch->event)) return;
    (void)screen_press_emit_pressed(out, &pressed);
}
