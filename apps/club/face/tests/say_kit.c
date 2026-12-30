#include "apps/club/face/tests/say_kit.h"

#include "apps/club/face/tests/say_kit_internal.h"

enum { SAY_ARENA_BYTES = 4194304, SAY_PLACES = 512, SAY_PLACE_BYTES = 8192, SAY_SAID_BYTES = 8192, SAY_DEEP = 24, SAY_VISITS = 1024 };

typedef struct say_visit {
    const json_value_t *name;
    const json_value_t *row;
    size_t deep;
} say_visit;

typedef struct say_drawing {
    const json_value_t *document;
    const json_value_t *root;
    size_t waiting;
    say_visit visits[SAY_VISITS];
} say_drawing;

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char say_bytes[SAY_ARENA_BYTES];
static char say_places[SAY_PLACES][SAY_PLACE_BYTES];
static char say_said[SAY_SAID_BYTES];
static say_drawing say_drawn;
static core_arena_t say_arena;
static core_buf_t say_out;
static const char *say_why;
static uint32_t say_places_used;
static bool say_tones;

void say_wrong(const char *why) {
    if (say_why == NULL) say_why = why;
}

say_value say_broken(const char *why) {
    say_wrong(why);
    return (say_value){0};
}

const json_value_t *say_parsed(core_str_t text) {
    const json_value_t *root = NULL;
    if (json_parse(&say_arena, text, NULL, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
    return root;
}

core_buf_t say_place(void) {
    core_buf_t place;
    if (say_places_used >= SAY_PLACES) say_wrong("no room for a text");
    core_buf_start(&place, say_places[say_places_used % SAY_PLACES], SAY_PLACE_BYTES);
    say_places_used++;
    return place;
}

const json_value_t *say_get(const json_value_t *part, const char *key) {
    return json_obj_get(part, core_str_from_cstr(key));
}

static bool say_is(const json_value_t *part, const char *key, const char *wanted) {
    core_str_t text = {0};
    return json_get_str(say_get(part, key), &text) && core_str_eq(text, core_str_from_cstr(wanted));
}

static const json_value_t *say_part(const json_value_t *document, core_str_t name) {
    for (size_t index = 0; index < json_len(document); index++) {
        core_str_t identity = {0};
        const json_value_t *part = json_at(document, index);
        if (json_get_str(say_get(part, "id"), &identity) && core_str_eq(identity, name)) return part;
    }
    say_wrong("a part is missing");
    return NULL;
}

static bool say_stands(const json_value_t *part, const say_row *scene) {
    const json_value_t *when = say_get(part, "juiShown");
    if (when == NULL) return part != NULL;
    say_value shown = say_compute(when, scene);
    return shown.sort == SAY_SWITCH && shown.holds;
}

static void say_wait(say_drawing *drawing, say_visit visit) {
    if (drawing->waiting >= SAY_VISITS) {
        say_wrong("too many parts wait");
        return;
    }
    drawing->visits[drawing->waiting] = visit;
    drawing->waiting++;
}

static void say_wait_rows(say_drawing *drawing, const json_value_t *children, say_visit from) {
    const say_row scene = {.root = drawing->root, .row = from.row};
    core_str_t path = {0};
    if (!json_get_str(say_get(children, "path"), &path)) say_wrong("a list without a path");
    say_value rows = say_look(&scene, path);
    if (rows.sort != SAY_LIST) say_wrong("a list that is none");
    for (size_t left = json_len(rows.list); left > 0; left--) {
        say_wait(drawing, (say_visit){.name = say_get(children, "componentId"), .row = json_at(rows.list, left - 1u), .deep = from.deep + 1u});
    }
}

static void say_wait_inside(say_drawing *drawing, const json_value_t *part, say_visit from) {
    const json_value_t *children = say_get(part, "children");
    const json_value_t *child = say_get(part, "child");
    if (json_type(children) == JSON_OBJECT) {
        say_wait_rows(drawing, children, from);
    } else {
        for (size_t left = json_len(children); left > 0; left--) {
            say_wait(drawing, (say_visit){.name = json_at(children, left - 1u), .row = from.row, .deep = from.deep + 1u});
        }
    }
    if (child != NULL) say_wait(drawing, (say_visit){.name = child, .row = from.row, .deep = from.deep + 1u});
}

static void say_draw_text(const json_value_t *part, const say_row *scene) {
    core_str_t tone = {0};
    say_value text = say_compute(say_get(part, "text"), scene);
    if (text.sort != SAY_TEXT && text.sort != SAY_NONE) say_wrong("a text that is none");
    if (text.text.len == 0) return;
    if (core_buf_len(&say_out) > 0) core_buf_put_char(&say_out, '|');
    if (say_tones && json_get_str(say_get(part, "juiTone"), &tone)) {
        core_buf_put_str(&say_out, tone);
        core_buf_put_char(&say_out, ':');
    }
    core_buf_put_str(&say_out, text.text);
}

static void say_draw_part(say_drawing *drawing, say_visit visit) {
    const say_row scene = {.root = drawing->root, .row = visit.row};
    core_str_t wanted = {0};
    if (visit.deep >= SAY_DEEP || !json_get_str(visit.name, &wanted)) {
        say_wrong("too deep, or a part without a name");
        return;
    }
    const json_value_t *part = say_part(drawing->document, wanted);
    if (!say_stands(part, &scene)) return;
    if (say_is(part, "component", "Text")) say_draw_text(part, &scene);
    say_wait_inside(drawing, part, visit);
}

static void say_draw(say_drawing *drawing) {
    while (drawing->waiting > 0) {
        drawing->waiting--;
        say_draw_part(drawing, drawing->visits[drawing->waiting]);
    }
}

const char *say_kit_said(const char *document, const char *data) {
    say_why = NULL;
    say_places_used = 0;
    say_drawn.waiting = 0;
    if (!core_arena_init(&say_arena, say_bytes, sizeof say_bytes)) return "no arena";
    core_buf_start(&say_out, say_said, sizeof say_said);
    say_drawn.document = say_get(say_parsed(core_str_from_cstr(document)), "components");
    say_drawn.root = say_parsed(core_str_from_cstr(data));
    if (say_drawn.document == NULL || say_drawn.root == NULL) return "no JSON";
    say_wait(&say_drawn, (say_visit){.name = say_parsed(core_str_from_cstr("\"root\"")), .row = say_drawn.root});
    say_draw(&say_drawn);
    if (core_buf_overflow(&say_out)) return "too many words";
    return say_why == NULL ? core_buf_cstr(&say_out) : say_why;
}

const char *say_kit_toned(const char *document, const char *data) {
    say_tones = true;
    const char *said = say_kit_said(document, data);
    say_tones = false;
    return said;
}
