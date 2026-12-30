#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/mockuppage/src/mockuppage_internal.h"

enum { READ_LINE_MAX = 13312, READ_STRING_MAX = 4096, READ_VALUES_MAX = 8, READ_TEN = 10 };

typedef struct read_row {
    const char *action;
    mockuppage_pressed kind;
    uint8_t reserved[4];
} read_row;

static const read_row read_rows[] = {
    {.action = "mockuppage.look", .kind = MOCKUPPAGE_PRESS_LOOK},   {.action = "mock.tap", .kind = MOCKUPPAGE_PRESS_TAP},
    {.action = "mockuppage.place", .kind = MOCKUPPAGE_PRESS_PLACE}, {.action = "mockuppage.keep", .kind = MOCKUPPAGE_PRESS_KEEP},
    {.action = "mockuppage.leave", .kind = MOCKUPPAGE_PRESS_LEAVE}, {.action = "mockuppage.drop", .kind = MOCKUPPAGE_PRESS_DROP},
};

static mockuppage_pressed read_kind(const a2ui_in_event_t *event) {
    core_str_t name = {.ptr = event->action.name, .len = event->action.name_len};
    if (event->kind != A2UI_IN_ACTION) return MOCKUPPAGE_NO_PRESS;
    for (size_t row = 0; row < sizeof read_rows / sizeof *read_rows; row++) {
        if (mockuppage_is(name, read_rows[row].action)) return read_rows[row].kind;
    }
    return MOCKUPPAGE_NO_PRESS;
}

static const json_value_t *read_context(const a2ui_action_t *action, core_str_t line, mockuppage_press_room *room) {
    static const json_limits_t limits = {.max_depth = 1, .max_input = READ_LINE_MAX, .max_string = READ_STRING_MAX, .max_elements = READ_VALUES_MAX};
    const json_value_t *root = NULL;
    core_arena_t arena;
    core_str_t text;
    if (!action->has_context || action->context.offset > line.len || action->context.len > line.len - action->context.offset) return NULL;
    text = (core_str_t){.ptr = line.ptr + action->context.offset, .len = action->context.len};
    if (!core_arena_init(&arena, room->bytes, sizeof room->bytes)) return NULL;
    return json_parse(&arena, text, &limits, &root, NULL) == JSON_OK ? root : NULL;
}

static bool read_word(const json_value_t *context, const char *key, core_str_t *word) {
    return json_get_str(json_obj_get(context, mockuppage_str(key)), word);
}

static bool read_whole(core_str_t text, uint32_t *whole) {
    uint32_t found = 0;
    if (text.len == 0 || text.len > 4 || (text.len > 1 && text.ptr[0] == '0')) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < '0' || digit > '9') return false;
        found = found * READ_TEN + (uint32_t)(digit - '0');
    }
    *whole = found;
    return found <= MARKS_WHOLE;
}

static bool read_place(const json_value_t *context, mockuppage_press *press) {
    core_str_t place = {0};
    core_str_t across = {0};
    core_str_t down = {0};
    if (!read_word(context, "place", &place) || !read_word(context, "screen", &press->screen)) return false;
    if (!core_str_split_once(place, mockuppage_str(" "), &across, &down)) return false;
    return read_whole(across, &press->place.across) && read_whole(down, &press->place.down);
}

static bool read_number(const json_value_t *context, mockuppage_press *press) {
    uint64_t number = 0;
    if (!json_get_u64(json_obj_get(context, mockuppage_str("number")), &number) || number > UINT32_MAX) return false;
    press->number = number & UINT32_MAX;
    return true;
}

static bool read_press(const json_value_t *context, mockuppage_press *press) {
    if (press->kind == MOCKUPPAGE_PRESS_LOOK) return read_word(context, "view", &press->view);
    if (press->kind == MOCKUPPAGE_PRESS_TAP) return read_word(context, "screen", &press->screen) && read_word(context, "part", &press->source);
    if (press->kind == MOCKUPPAGE_PRESS_PLACE) return read_place(context, press);
    if (press->kind == MOCKUPPAGE_PRESS_KEEP) return read_word(context, "text", &press->text) && read_number(context, press);
    return press->kind == MOCKUPPAGE_PRESS_LEAVE || read_number(context, press);
}

mockuppage_pressed mockuppage_read(const a2ui_in_event_t *event, core_str_t line, mockuppage_press_room *room, mockuppage_press *press) {
    mockuppage_press found = {.kind = read_kind(event)};
    *press = (mockuppage_press){0};
    if (found.kind == MOCKUPPAGE_NO_PRESS) return MOCKUPPAGE_NO_PRESS;
    found.source = (core_str_t){.ptr = event->action.source_component_id, .len = event->action.source_component_id_len};
    if (!read_press(read_context(&event->action, line, room), &found)) return MOCKUPPAGE_NO_PRESS;
    *press = found;
    return found.kind;
}
