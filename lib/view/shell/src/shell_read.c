#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/shell/src/shell_internal.h"

enum { READ_LINE_MAX = 1024, READ_VALUES_MAX = 8 };

typedef struct read_row {
    const char *action;
    shell_pressed kind;
    uint8_t reserved[4];
} read_row;

static const read_row read_rows[] = {
    {.action = "layout.change", .kind = SHELL_PRESS_CHANGE}, {.action = "shell.change", .kind = SHELL_PRESS_CHANGE},
    {.action = "shell.entry", .kind = SHELL_PRESS_ENTRY},    {.action = "shell.figure", .kind = SHELL_PRESS_FIGURE},
    {.action = "shell.main", .kind = SHELL_PRESS_MAIN},      {.action = "shell.find", .kind = SHELL_PRESS_FIND},
    {.action = "shell.stop", .kind = SHELL_PRESS_STOP},
};

static shell_pressed read_kind(const a2ui_in_event_t *event) {
    core_str_t name = {.ptr = event->action.name, .len = event->action.name_len};
    if (event->kind != A2UI_IN_ACTION) return SHELL_NO_PRESS;
    for (size_t row = 0; row < sizeof read_rows / sizeof *read_rows; row++) {
        if (shell_is(name, read_rows[row].action)) return read_rows[row].kind;
    }
    return SHELL_NO_PRESS;
}

static const json_value_t *read_context(const a2ui_action_t *action, core_str_t line, shell_press_room *room) {
    static const json_limits_t limits = {.max_depth = 1, .max_input = READ_LINE_MAX, .max_string = READ_LINE_MAX, .max_elements = READ_VALUES_MAX};
    const json_value_t *root = NULL;
    core_arena_t arena;
    core_str_t text;
    if (!action->has_context || action->context.offset > line.len || action->context.len > line.len - action->context.offset) return NULL;
    text = (core_str_t){.ptr = line.ptr + action->context.offset, .len = action->context.len};
    if (!core_arena_init(&arena, room->bytes, sizeof room->bytes)) return NULL;
    return json_parse(&arena, text, &limits, (json_output_t){&root, NULL}) == JSON_OK ? root : NULL;
}

static bool read_change(const json_value_t *context, shell_press *press) {
    uint64_t base = 0;
    if (!json_get_str(json_obj_get(context, shell_str("change")), &press->change)) return false;
    if (!json_get_u64(json_obj_get(context, shell_str("base")), &base) || base > UINT32_MAX) return false;
    press->base = base & UINT32_MAX;
    if (!json_get_str(json_obj_get(context, shell_str("name")), &press->name)) press->name = (core_str_t){0};
    return true;
}

shell_pressed shell_read(const a2ui_in_event_t *event, core_str_t line, shell_press_room *room, shell_press *press) {
    shell_press found = {.kind = read_kind(event)};
    const json_value_t *context;
    *press = (shell_press){0};
    if (found.kind == SHELL_NO_PRESS) return SHELL_NO_PRESS;
    if (found.kind <= SHELL_PRESS_FIGURE) {
        context = read_context(&event->action, line, room);
        if (found.kind == SHELL_PRESS_CHANGE && !read_change(context, &found)) return SHELL_NO_PRESS;
        if (found.kind != SHELL_PRESS_CHANGE && !json_get_str(json_obj_get(context, shell_str("name")), &found.name)) return SHELL_NO_PRESS;
        if (found.kind != SHELL_PRESS_CHANGE && !shell_is_key(found.name)) return SHELL_NO_PRESS;
    }
    *press = found;
    return found.kind;
}
