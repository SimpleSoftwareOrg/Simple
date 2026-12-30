#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe_put.h"
#include "lib/view/screenweight/screenweight.h"

enum { ROOM_DEPTH = SCREENWEIGHT_DEPTH_MAX + 3, ROOM_BLOCK_HEAD = 8, ROOM_BLOCK_STEP = 4, ROOM_ELEMENTS = 32768, ROOM_HOLDS = 4, ROOM_MESSAGE_HEAD = 512 };
enum { ROOM_PATH_LEAST = 2 };

typedef struct room_count {
    screenframe_room *room;
    core_arena_t *arena;
    const struct room_kind *kinds;
    core_str_t paths[SCREENFRAME_MEMBERS_MAX];
    size_t kind_count;
    uint32_t path_count;
    uint8_t reserved[4];
} room_count;

typedef struct room_kind {
    const char *name;
    const char *holds[ROOM_HOLDS];
    bool (*read)(room_count *count, const json_value_t *message);
} room_kind;

static const json_value_t *room_get(const json_value_t *object, const char *name) {
    return json_obj_get(object, core_str_from_cstr(name));
}

static void room_message_of(screenframe_room *room, uint64_t bytes) {
    if (bytes + ROOM_MESSAGE_HEAD > room->message) room->message = bytes + ROOM_MESSAGE_HEAD;
}

static bool room_model(screenframe_room *room, const json_value_t *value, uint64_t path, uint64_t *written) {
    screenweight_bulk bulk;
    if (value == NULL || !screenweight_bulk_under(&bulk, value, path) || bulk.longest_key > SCREENFRAME_ROOM_KEY) return false;
    room->values += bulk.values;
    room->bytes += ROOM_BLOCK_HEAD * bulk.texts + bulk.bytes;
    *written = bulk.written;
    return true;
}

static bool room_data(room_count *count, const json_value_t *data) {
    uint64_t written = 0;
    if (!room_model(count->room, room_get(data, "value"), 0, &written)) return false;
    count->room->data_lines++;
    room_message_of(count->room, written);
    return true;
}

static bool room_components(screenframe_room *room, const json_value_t *parts) {
    if (json_type(parts) != JSON_ARRAY) return false;
    room->components += json_len(parts);
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *part = json_at(parts, index);
        if (!frame_text_stands(part) || !screenweight_add(&room->weight, part)) return false;
    }
    return true;
}

static bool room_parts(room_count *count, const json_value_t *update) {
    uint64_t before = count->room->weight.sent;
    if (!room_components(count->room, room_get(update, "components"))) return false;
    room_message_of(count->room, count->room->weight.sent - before);
    return true;
}

static bool room_surface(room_count *count, const json_value_t *message) {
    const json_value_t *data = room_get(message, "dataModel");
    const json_value_t *parts = room_get(message, "components");
    uint64_t before = count->room->weight.sent;
    uint64_t written = 0;
    if (data != NULL) {
        if (!room_model(count->room, data, 0, &written)) return false;
        count->room->data_lines++;
    }
    if (parts != NULL && !room_components(count->room, parts)) return false;
    room_message_of(count->room, written + count->room->weight.sent - before);
    return true;
}

static bool room_dropped(room_count *count, const json_value_t *message) {
    return count != NULL && message != NULL;
}

static bool room_path_letters(core_str_t path) {
    for (size_t place = 1; place < path.len; place++) {
        unsigned char letter = (unsigned char)path.ptr[place];
        if (letter != '_' && !(letter >= 'a' && letter <= 'z') && !(letter >= '0' && letter <= '9')) return false;
    }
    return path.len >= ROOM_PATH_LEAST && path.len <= SCREENFRAME_ROOM_KEY && path.ptr[0] == '/';
}

static bool room_path_new(const room_count *count, core_str_t path) {
    if (!room_path_letters(path) || core_str_eq(path, core_str_from_cstr("/form"))) return false;
    for (uint32_t index = 0; index < count->path_count; index++) {
        if (core_str_eq(count->paths[index], path)) return false;
    }
    return count->path_count < SCREENFRAME_MEMBERS_MAX;
}

static bool room_path(room_count *count, const json_value_t *data) {
    core_str_t path = {0};
    uint64_t written = 0;
    if (!json_get_str(room_get(data, "path"), &path) || !room_path_new(count, path)) return false;
    if (!room_model(count->room, room_get(data, "value"), path.len, &written)) return false;
    count->paths[count->path_count] = path;
    count->path_count++;
    count->room->bytes += ROOM_BLOCK_HEAD + (path.len - 1 + ROOM_BLOCK_STEP - 1) / ROOM_BLOCK_STEP * ROOM_BLOCK_STEP;
    room_message_of(count->room, written);
    return true;
}

static const room_kind room_kinds[] = {
    {.name = "createSurface", .holds = {"surfaceId", "catalogId", "components", "dataModel"}, .read = room_surface},
    {.name = "deleteSurface", .holds = {"surfaceId"}, .read = room_dropped},
    {.name = "updateDataModel", .holds = {"surfaceId", "value"}, .read = room_data},
    {.name = "updateComponents", .holds = {"surfaceId", "components"}, .read = room_parts},
};

static const room_kind room_refreshed[] = {
    {.name = "updateDataModel", .holds = {"surfaceId", "path", "value"}, .read = room_path},
};

static bool room_holds(const room_kind *kind, core_str_t key) {
    for (size_t index = 0; index < ROOM_HOLDS; index++) {
        if (kind->holds[index] != NULL && core_str_eq(key, core_str_from_cstr(kind->holds[index]))) return true;
    }
    return false;
}

static bool room_message(room_count *count, const room_kind *kind, const json_value_t *message) {
    if (json_type(message) != JSON_OBJECT) return false;
    for (size_t index = 0; index < json_len(message); index++) {
        if (!room_holds(kind, json_key_at(message, index))) return false;
    }
    return kind->read(count, message);
}

static bool room_line(room_count *count, const json_value_t *line) {
    size_t version = room_get(line, "version") != NULL ? 1 : 0;
    if (json_type(line) != JSON_OBJECT || json_len(line) != version + 1) return false;
    for (size_t index = 0; index < count->kind_count; index++) {
        const json_value_t *message = room_get(line, count->kinds[index].name);
        if (message != NULL) return room_message(count, &count->kinds[index], message);
    }
    return false;
}

static size_t room_line_end(core_str_t lines, size_t place) {
    while (place < lines.len && lines.ptr[place] != '\n') place++;
    return place;
}

static bool room_lines(room_count *count, core_str_t lines) {
    static const json_limits_t limits = {
        .max_depth = ROOM_DEPTH, .max_input = SCREENFRAME_LINES_MAX, .max_string = SCREENFRAME_ROOM_TEXT, .max_elements = ROOM_ELEMENTS};
    size_t place = 0;
    while (place < lines.len) {
        const json_value_t *line = NULL;
        size_t end = room_line_end(lines, place);
        core_str_t text = {.ptr = lines.ptr + place, .len = end - place};
        if (end == lines.len || json_parse(count->arena, text, &limits, (json_output_t){&line, NULL}) != JSON_OK || !room_line(count, line)) return false;
        place = end + 1;
    }
    return true;
}

bool screenframe_room_of(screenframe_room *room, core_str_t lines, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    *room = (screenframe_room){0};
    room_count count = {.room = room, .arena = arena, .kinds = room_kinds, .kind_count = sizeof room_kinds / sizeof *room_kinds};
    bool good = lines.len <= SCREENFRAME_LINES_MAX && room_lines(&count, lines);
    return core_arena_reset_to(arena, mark) && good && room->data_lines == 1 && room->components > 0;
}

bool screenframe_room_refresh(screenframe_room *room, core_str_t lines, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    *room = (screenframe_room){.values = 1};
    room_count count = {.room = room, .arena = arena, .kinds = room_refreshed, .kind_count = sizeof room_refreshed / sizeof *room_refreshed};
    bool good = lines.len <= SCREENFRAME_LINES_MAX && room_lines(&count, lines);
    return core_arena_reset_to(arena, mark) && good && count.path_count > 0;
}

bool screenframe_room_beside(const screenframe_room *room, const screenframe_held *held) {
    return room->components <= SCREENFRAME_ALL_COMPONENTS && held->components <= SCREENFRAME_ALL_COMPONENTS - room->components &&
           room->values <= SCREENFRAME_ALL_VALUES && held->values <= SCREENFRAME_ALL_VALUES - room->values &&
           room->bytes <= SCREENFRAME_ALL_BYTES && held->bytes <= SCREENFRAME_ALL_BYTES - room->bytes &&
           room->weight.kept <= SCREENFRAME_ALL_KEPT && held->kept <= SCREENFRAME_ALL_KEPT - room->weight.kept;
}

bool screenframe_room_enough(const screenframe_room *room) {
    return room->data_lines == 1 && room->components <= SCREENFRAME_ROOM_COMPONENTS && room->values <= SCREENFRAME_ROOM_VALUES &&
           room->bytes <= SCREENFRAME_ROOM_BYTES && room->weight.kept <= SCREENFRAME_ROOM_KEPT && room->weight.sent <= SCREENFRAME_ROOM_SENT;
}

bool screenframe_room_at_once(const screenframe_room *room) {
    return room->message <= SCREENFRAME_ROOM_MESSAGE;
}
