#include "apps/club/face/tests/say_kit.h"

#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"

enum { SAY_ARENA_BYTES = 4194304, SAY_PLACES = 512, SAY_PLACE_BYTES = 1024, SAY_SAID_BYTES = 8192, SAY_DEEP = 24 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char say_bytes[SAY_ARENA_BYTES];
static char say_places[SAY_PLACES][SAY_PLACE_BYTES];
static char say_said[SAY_SAID_BYTES];
static core_arena_t say_arena;
static core_buf_t say_out;
static const char *say_why;
static uint32_t say_places_used;

say_value say_broken(const char *why) {
    if (say_why == NULL) say_why = why;
    return (say_value){0};
}

const json_value_t *say_parsed(core_str_t text) {
    const json_value_t *root = NULL;
    if (json_parse(&say_arena, text, NULL, &root, NULL) != JSON_OK) return NULL;
    return root;
}

core_buf_t say_place(void) {
    core_buf_t place;
    if (say_places_used >= SAY_PLACES) (void)say_broken("no room for a text");
    core_buf_start(&place, say_places[say_places_used % SAY_PLACES], SAY_PLACE_BYTES);
    say_places_used++;
    return place;
}

static const json_value_t *say_get(const json_value_t *part, const char *key) {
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
    (void)say_broken("a part is missing");
    return NULL;
}

static bool say_stands(const json_value_t *part, const say_row *scene) {
    const json_value_t *when = say_get(part, "juiShown");
    if (when == NULL) return part != NULL;
    say_value shown = say_compute(when, scene);
    return shown.sort == SAY_SWITCH && shown.holds;
}

static void say_draw(const json_value_t *document, const json_value_t *name, const say_row *scene, uint32_t deep);

static void say_draw_each(const json_value_t *document, const json_value_t *children, const say_row *scene, uint32_t deep) {
    core_str_t path = {0};
    if (json_type(children) != JSON_OBJECT) {
        for (size_t index = 0; index < json_len(children); index++) say_draw(document, json_at(children, index), scene, deep);
        return;
    }
    if (!json_get_str(say_get(children, "path"), &path)) (void)say_broken("a list without a path");
    say_value rows = say_look(scene, path);
    if (rows.sort != SAY_LIST) (void)say_broken("a list that is none");
    for (size_t index = 0; index < json_len(rows.list); index++) {
        const say_row row = {.root = scene->root, .row = json_at(rows.list, index)};
        say_draw(document, say_get(children, "componentId"), &row, deep);
    }
}

static void say_draw_text(const json_value_t *part, const say_row *scene) {
    say_value text = say_compute(say_get(part, "text"), scene);
    if (text.sort != SAY_TEXT && text.sort != SAY_NONE) (void)say_broken("a text that is none");
    if (text.text.len == 0) return;
    if (core_buf_len(&say_out) > 0) core_buf_put_char(&say_out, '|');
    core_buf_put_str(&say_out, text.text);
}

static void say_draw(const json_value_t *document, const json_value_t *name, const say_row *scene, uint32_t deep) {
    core_str_t wanted = {0};
    if (deep == 0 || !json_get_str(name, &wanted)) {
        (void)say_broken("too deep, or a part without a name");
        return;
    }
    const json_value_t *part = say_part(document, wanted);
    if (!say_stands(part, scene)) return;
    if (say_is(part, "component", "Text")) say_draw_text(part, scene);
    if (say_get(part, "child") != NULL) say_draw(document, say_get(part, "child"), scene, deep - 1u);
    if (say_get(part, "children") != NULL) say_draw_each(document, say_get(part, "children"), scene, deep - 1u);
}

const char *say_kit_said(const char *document, const char *data) {
    say_why = NULL;
    say_places_used = 0;
    if (!core_arena_init(&say_arena, say_bytes, sizeof say_bytes)) return "no arena";
    core_buf_start(&say_out, say_said, sizeof say_said);
    const json_value_t *drawn = say_parsed(core_str_from_cstr(document));
    const json_value_t *parts = say_get(drawn, "components");
    const json_value_t *root = say_parsed(core_str_from_cstr(data));
    const json_value_t *first = say_parsed(core_str_from_cstr("\"root\""));
    const say_row scene = {.root = root, .row = root};
    if (parts == NULL || root == NULL) return "no JSON";
    say_draw(parts, first, &scene, SAY_DEEP);
    if (core_buf_overflow(&say_out)) return "too many words";
    return say_why == NULL ? core_buf_cstr(&say_out) : say_why;
}
