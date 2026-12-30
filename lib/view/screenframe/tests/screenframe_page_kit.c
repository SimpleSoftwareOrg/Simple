#include "lib/view/screenframe/tests/screenframe_page_kit.h"

#include <string.h>

#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screendoc/today_json.h"

enum { KIT_ROWS_ARENA = 8388608, KIT_WORK_ARENA = 4194304, KIT_READ_ARENA = 4194304, KIT_TEXT = 524288, KIT_WORD = 1024 };

const screenframe_note page_kit_unseen = {
    .name = {"unseen", 6}, .words = {"You may approve posts, but you cannot see the list. An owner can change that: Linden.", 85}};
const char page_kit_post[] =
    "{\"id\":\"p#.1\",\"post\":\"p#\",\"content_hash\":\"c#\",\"channel\":\"1\",\"channel_name\":\"Telegram\",\"title\":\"Night #\",\"beginning\":\"Come.\","
    "\"goes_out\":\"today\",\"pictures\":[],\"picture_note\":[],\"needs\":[],\"look\":[{\"id\":\"p#.1.c#\",\"words\":\"Look and approve\","
    "\"words_long\":\"Look and approve: Night #\",\"post\":\"p#\",\"content_hash\":\"c#\"}]}";
const char page_kit_long[] =
    "{\"id\":\"p#.1\",\"post\":\"p#\",\"content_hash\":\"c#\",\"channel\":\"1\",\"channel_name\":\"Telegram\",\"title\":\"Нощ #\",\"beginning\":\""
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта. "
    "Фенери, музика и дълга маса до сутринта.\","
    "\"goes_out\":\"today\",\"pictures\":[],\"picture_note\":[],\"needs\":[],\"look\":[{\"id\":\"p#.1.c#\",\"words\":\"Look and approve\","
    "\"words_long\":\"Look and approve: Night #\",\"post\":\"p#\",\"content_hash\":\"c#\"}]}";
const char page_kit_alert[] =
    "{\"id\":\"a#\",\"alert\":\"a#\",\"kind\":\"missed\",\"channel\":\"1\",\"what\":\"Night # was not posted\",\"why\":\"It was off.\",\"steps\":[]}";
const char page_kit_shift[] = "{\"title\":\"Night #\",\"day_words\":\"Friday\",\"time_words\":\"21:00\",\"position\":\"Host\"}";
const char page_kit_night[] = "{\"title\":\"Night #\",\"day_words\":\"Friday\"}";

static _Alignas(16) unsigned char kit_rows_bytes[KIT_ROWS_ARENA];
static _Alignas(16) unsigned char kit_work_bytes[KIT_WORK_ARENA];
static _Alignas(16) unsigned char kit_read_bytes[KIT_READ_ARENA];
static core_arena_t kit_rows_arena;
static core_arena_t kit_read_arena;
static char kit_lines[SCREENFRAME_LINES_MAX];
static page_kit kit_all;

static core_str_t kit_str(const char *words) {
    return core_str_from_cstr(words);
}

page_kit *page_kit_begin(const char *document) {
    static const screenframe_source names[PAGE_KIT_SOURCES] = {
        {.name = {"The alerts", 10}, .area = {"posting", 7}, .calm = {"Nothing is stuck.", 17}, .one = {"alert waits", 11}, .many = {"alerts wait", 11}},
        {.name = {"The posts", 9}, .area = {"posting", 7}, .calm = {"No post waits.", 14}, .one = {"post waits", 10}, .many = {"posts wait", 10}},
        {.name = {"Your shifts", 11}, .area = {"the rota", 8}, .calm = {"No shift.", 9}, .one = {"shift", 5}, .many = {"shifts", 6}},
        {.name = {"The nights", 10}, .area = {"the calendar", 12}, .calm = {"No night.", 9}, .one = {"night", 5}, .many = {"nights", 6}},
    };
    CORE_ARENA_START(&kit_rows_arena, kit_rows_bytes);
    if (screendoc_kit_reasons(document, "today")[0] != '\0') return NULL;
    kit_all = (page_kit){0};
    for (uint32_t index = 0; index < PAGE_KIT_SOURCES; index++) {
        kit_all.sources[index] = names[index];
        kit_all.sources[index].state = SCREENFRAME_NONE;
    }
    kit_all.page = (screenframe_page){.next_answered = true, .doc = screendoc_kit_read(), .sources = kit_all.sources, .source_count = PAGE_KIT_SOURCES,
                                      .screen = kit_str("today"), .person = kit_str("Ash"), .owners = kit_str("Linden"),
                                      .alerts = {.read = kit_str("desk.alerts"), .state = SCREENFRAME_NONE}};
    return &kit_all;
}

const json_value_t *page_kit_rows(const char *unit, uint32_t first, uint32_t count) {
    static char text[KIT_TEXT];
    core_buf_t rows;
    const json_value_t *read = NULL;
    CORE_BUF_START(&rows, text);
    core_buf_put_char(&rows, '[');
    for (uint32_t row = first; row < first + count; row++) {
        if (row > first) core_buf_put_char(&rows, ',');
        for (const char *letter = unit; *letter != '\0'; letter++) {
            if (*letter == '#') {
                core_buf_put_u64(&rows, row);
            } else {
                core_buf_put_char(&rows, *letter);
            }
        }
    }
    core_buf_put_char(&rows, ']');
    return json_parse(&kit_rows_arena, core_buf_str(&rows), NULL, (json_output_t){&read, NULL}) == JSON_OK ? read : NULL;
}

static const json_value_t *kit_read(core_str_t lines, const char *message, const char *field) {
    size_t from = 0;
    for (size_t place = 0; place < lines.len; place++) {
        const json_value_t *line = NULL;
        if (lines.ptr[place] != '\n') continue;
        core_str_t one = {.ptr = lines.ptr + from, .len = place - from};
        if (json_parse(&kit_read_arena, one, NULL, (json_output_t){&line, NULL}) != JSON_OK) return NULL;
        const json_value_t *found = json_obj_get(line, kit_str(message));
        if (found != NULL) return json_obj_get(found, kit_str(field));
        from = place + 1;
    }
    return NULL;
}

static uint32_t kit_named(const page_kit *kit, core_str_t name) {
    uint32_t found = 0;
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        core_str_t name_of = {0};
        if (json_get_str(json_obj_get(json_at(kit->parts, index), kit_str("id")), &name_of) && core_str_eq(name_of, name)) found++;
    }
    return found;
}

static bool kit_points(const page_kit *kit, const json_value_t *given) {
    core_str_t name = {0};
    if (given == NULL) return true;
    return json_get_str(given, &name) && kit_named(kit, name) == 1;
}

static bool kit_whole(const page_kit *kit) {
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        const json_value_t *part = json_at(kit->parts, index);
        const json_value_t *children = json_obj_get(part, kit_str("children"));
        bool list = json_type(children) == JSON_ARRAY;
        if (json_obj_get(part, kit_str("id")) == NULL || !kit_points(kit, json_obj_get(part, kit_str("id")))) return false;
        if (!kit_points(kit, json_obj_get(part, kit_str("child")))) return false;
        if (!list && !kit_points(kit, json_obj_get(children, kit_str("componentId")))) return false;
        for (size_t child = 0; list && child < json_len(children); child++) {
            if (!kit_points(kit, json_at(children, child))) return false;
        }
    }
    return json_len(kit->parts) > 0;
}

bool page_kit_read(page_kit *kit, core_str_t lines) {
    core_arena_t work;
    CORE_ARENA_START(&work, kit_work_bytes);
    CORE_ARENA_START(&kit_read_arena, kit_read_bytes);
    kit->data = kit_read(lines, "updateDataModel", "value");
    kit->parts = kit_read(lines, "updateComponents", "components");
    return kit_whole(kit) && screenframe_room_of(&kit->room, lines, &work) && screenframe_room_enough(&kit->room);
}

const char *page_kit_today(void) {
    return (const char *)today_json;
}

bool page_kit_write(page_kit *kit) {
    core_arena_t work;
    core_buf_t lines;
    CORE_ARENA_START(&work, kit_work_bytes);
    CORE_BUF_START(&lines, kit_lines);
    kit->data = NULL;
    kit->parts = NULL;
    if (!screenframe_page_write(&lines, &kit->page, &work) || core_arena_used(&work) != 0) return false;
    return page_kit_read(kit, core_buf_str(&lines));
}

const char *page_kit_lines(void) {
    return kit_lines;
}

const json_value_t *page_kit_field(const char *message, const char *field) {
    return kit_read(core_str_from_cstr(kit_lines), message, field);
}

const char *page_kit_word(const page_kit *kit, const char *name) {
    static char word[KIT_WORD];
    core_str_t text = {0};
    core_buf_t out;
    bool found = json_get_str(json_obj_get(json_obj_get(kit->data, kit_str("_")), kit_str(name)), &text);
    CORE_BUF_START(&out, word);
    core_buf_put_str(&out, found ? text : (core_str_t){0});
    return core_buf_cstr(&out);
}

const json_value_t *page_kit_part(const page_kit *kit, const char *name) {
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        core_str_t name_of = {0};
        if (json_get_str(json_obj_get(json_at(kit->parts, index), kit_str("id")), &name_of) &&
            core_str_eq(name_of, kit_str(name))) return json_at(kit->parts, index);
    }
    return NULL;
}

static const json_value_t *kit_shown(const page_kit *kit, const char *source) {
    return json_obj_get(json_obj_get(kit->data, kit_str(source)), kit_str("rows"));
}

size_t page_kit_shown(const page_kit *kit, const char *source) {
    return json_len(kit_shown(kit, source));
}

core_str_t page_kit_id(const page_kit *kit, const char *source, size_t row) {
    core_str_t name_of = {0};
    return json_get_str(json_obj_get(json_at(kit_shown(kit, source), row), kit_str("id")), &name_of) ? name_of : (core_str_t){0};
}
