#include <stddef.h>
#include <string.h>

#include "systems/factory_work/screen/screen_press/src/screen_press_glue.h"

static void screen_press_thunk_ui_action(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    ui_action event;
    memcpy(&event, payload, sizeof event);
    screen_press_on_ui_action(view, head, &event, out);
}

static void screen_press_count_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    ui_opened event;
    memcpy(&event, payload, sizeof event);
    screen_press_count_on_opened(state, head, &event);
}

static void screen_press_count_thunk_viewer(void *state, const ev_head *head, const unsigned char *payload) {
    ui_viewer event;
    memcpy(&event, payload, sizeof event);
    screen_press_count_on_viewer(state, head, &event);
}

static void screen_press_count_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    ui_closed event;
    memcpy(&event, payload, sizeof event);
    screen_press_count_on_closed(state, head, &event);
}

static void screen_press_count_thunk_pressed(void *state, const ev_head *head, const unsigned char *payload) {
    screen_pressed event;
    memcpy(&event, payload, sizeof event);
    screen_press_count_on_pressed(state, head, &event);
}

static const ev_emit screen_press_ui_action_emits[] = {
    {.kind = SCREEN_PRESSED, .most = 1, .entry = &screen_pressed_entry},
};

static const ev_handler screen_press_handlers[] = {
    {.kind = SCREEN_UI_ACTION, .least = sizeof(ui_action), .entry = &ui_action_entry,
     .handle = screen_press_thunk_ui_action, .emits = screen_press_ui_action_emits,
     .emit_count = sizeof screen_press_ui_action_emits / sizeof screen_press_ui_action_emits[0]},
};

static const ev_fold screen_press_count_folds[] = {
    {.kind = SCREEN_UI_OPENED, .least = sizeof(ui_opened), .entry = &ui_opened_entry,
     .fold = screen_press_count_thunk_opened},
    {.kind = SCREEN_UI_VIEWER, .least = sizeof(ui_viewer), .entry = &ui_viewer_entry,
     .fold = screen_press_count_thunk_viewer},
    {.kind = SCREEN_UI_CLOSED, .least = sizeof(ui_closed), .entry = &ui_closed_entry,
     .fold = screen_press_count_thunk_closed},
    {.kind = SCREEN_PRESSED, .least = sizeof(screen_pressed), .entry = &screen_pressed_entry,
     .fold = screen_press_count_thunk_pressed},
};

static const ev_selector screen_press_selectors[] = {
    {.name = "screen.count", .offset = offsetof(screen_press_state, count), .bytes = sizeof(screen_count),
     .folds = screen_press_count_folds,
     .fold_count = sizeof screen_press_count_folds / sizeof screen_press_count_folds[0]},
};

const ev_module screen_press_module = {
    .name = "screen.press",
    .handlers = screen_press_handlers,
    .handler_count = sizeof screen_press_handlers / sizeof screen_press_handlers[0],
    .selectors = screen_press_selectors,
    .selector_count = sizeof screen_press_selectors / sizeof screen_press_selectors[0],
    .state_bytes = sizeof(screen_press_state),
    .scratch_bytes = sizeof(screen_press_scratch),
};

bool screen_press_emit_pressed(ev_out *out, const screen_pressed *event) {
    unsigned char *payload = ev_reserve(out, SCREEN_PRESSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
