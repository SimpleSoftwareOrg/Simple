#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe.h"
#include "lib/view/screenweight/screenweight.h"

enum { ROOM_DEPTH = 16, ROOM_BLOCK_HEAD = 8, ROOM_ELEMENTS = 32768 };

typedef struct room_kind {
    const char *name;
    const char *holds;
    bool (*read)(screenframe_room *room, const json_value_t *message);
} room_kind;

static const json_value_t *room_get(const json_value_t *object, const char *name) {
    return json_obj_get(object, core_str_from_cstr(name));
}

static bool room_data(screenframe_room *room, const json_value_t *data) {
    const json_value_t *value = room_get(data, "value");
    screenweight_bulk bulk;
    if (value == NULL || !screenweight_bulk_of(&bulk, value) || bulk.longest_key > SCREENFRAME_ROOM_KEY) return false;
    room->data_lines++;
    room->values += bulk.values;
    room->bytes += ROOM_BLOCK_HEAD * bulk.texts + bulk.bytes;
    return true;
}

static bool room_parts(screenframe_room *room, const json_value_t *update) {
    const json_value_t *parts = room_get(update, "components");
    if (json_type(parts) != JSON_ARRAY) return false;
    room->components += json_len(parts);
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *part = json_at(parts, index);
        if (!screendoc_text_stands(part) || !screenweight_add(&room->weight, part)) return false;
    }
    return true;
}

static bool room_surface(screenframe_room *room, const json_value_t *message) {
    return room != NULL && message != NULL;
}

static const room_kind room_kinds[] = {
    {.name = "createSurface", .holds = "catalogId", .read = room_surface},
    {.name = "deleteSurface", .holds = "surfaceId", .read = room_surface},
    {.name = "updateDataModel", .holds = "value", .read = room_data},
    {.name = "updateComponents", .holds = "components", .read = room_parts},
};

static bool room_message(screenframe_room *room, const room_kind *kind, const json_value_t *message) {
    if (json_type(message) != JSON_OBJECT) return false;
    for (size_t index = 0; index < json_len(message); index++) {
        core_str_t key = json_key_at(message, index);
        if (!core_str_eq(key, core_str_from_cstr("surfaceId")) && !core_str_eq(key, core_str_from_cstr(kind->holds))) return false;
    }
    return kind->read(room, message);
}

static bool room_line(screenframe_room *room, const json_value_t *line) {
    size_t version = room_get(line, "version") != NULL ? 1 : 0;
    if (json_type(line) != JSON_OBJECT || json_len(line) != version + 1) return false;
    for (size_t index = 0; index < sizeof room_kinds / sizeof *room_kinds; index++) {
        const json_value_t *message = room_get(line, room_kinds[index].name);
        if (message != NULL) return room_message(room, &room_kinds[index], message);
    }
    return false;
}

static size_t room_line_end(core_str_t lines, size_t place) {
    while (place < lines.len && lines.ptr[place] != '\n') place++;
    return place;
}

static bool room_lines(screenframe_room *room, core_str_t lines, core_arena_t *arena) {
    static const json_limits_t limits = {
        .max_depth = ROOM_DEPTH, .max_input = SCREENFRAME_LINES_MAX, .max_string = SCREENFRAME_ROOM_TEXT, .max_elements = ROOM_ELEMENTS};
    size_t place = 0;
    while (place < lines.len) {
        const json_value_t *line = NULL;
        size_t end = room_line_end(lines, place);
        core_str_t text = {.ptr = lines.ptr + place, .len = end - place};
        if (end == lines.len || json_parse(arena, text, &limits, &line, NULL) != JSON_OK || !room_line(room, line)) return false;
        place = end + 1;
    }
    return room->data_lines == 1 && room->components > 0;
}

bool screenframe_room_of(screenframe_room *room, core_str_t lines, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    *room = (screenframe_room){0};
    bool good = lines.len <= SCREENFRAME_LINES_MAX && room_lines(room, lines, arena);
    return core_arena_reset_to(arena, mark) && good;
}

bool screenframe_room_enough(const screenframe_room *room) {
    return room->data_lines == 1 && room->components <= SCREENFRAME_ROOM_COMPONENTS && room->values <= SCREENFRAME_ROOM_VALUES &&
           room->bytes <= SCREENFRAME_ROOM_BYTES && room->weight.kept <= SCREENFRAME_ROOM_KEPT && room->weight.sent <= SCREENFRAME_ROOM_SENT;
}
