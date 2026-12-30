#include "lib/view/screenchart/tests/screenchart_kit.h"

#include "lib/base/core/arena.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { KIT_JSON = 65536, KIT_TEXT = 8192, KIT_ARENA = 1048576 };

static char kit_json[KIT_JSON];
static char kit_text[KIT_TEXT];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[KIT_ARENA];
static uint32_t closed;
static const char *today = "";
static core_buf_t json;
static core_buf_t text;
static screenchart_out out;

static const char *kit_done(void) {
    return core_buf_overflow(&json) || core_buf_overflow(&text) ? "too long" : core_buf_cstr(&json);
}

static void kit_start(void) {
    CORE_BUF_START(&json, kit_json);
    CORE_BUF_START(&text, kit_text);
    out = (screenchart_out){.json = &json, .text = &text};
}

const char *screenchart_kit_parts(const char *name, bool told) {
    const screendoc *doc = screendoc_kit_read();
    uint32_t index = screendoc_part_named(doc, core_str_from_cstr(name));
    if (index == doc->part_count) return "no such part";
    const screenchart page = {.doc = doc, .part = &doc->parts[index], .key = core_str_from_cstr("b1"),
                              .classes_left_out = closed, .told = told};
    kit_start();
    return screenchart_parts(&page, &json, &text) ? kit_done() : "no chart";
}

const char *screenchart_kit_row(const char *row, bool told) {
    const screenchart page = {.doc = screendoc_kit_read(), .key = core_str_from_cstr("b1"), .today = core_str_from_cstr(today),
                              .classes_left_out = closed, .told = told};
    const json_value_t *read = NULL;
    core_arena_t arena;
    CORE_ARENA_START(&arena, kit_arena);
    if (json_parse(&arena, core_str_from_cstr(row), NULL, (json_output_t){&read, NULL}) != JSON_OK) return "no row";
    kit_start();
    core_buf_put_str(&json, core_str_from_cstr("{}"));
    screenchart_row(&page, read, &out);
    return kit_done();
}

const screenchart_out *screenchart_kit_out(void) {
    return &out;
}

void screenchart_kit_closed(uint32_t classes) {
    closed = classes;
}

void screenchart_kit_today(const char *day) {
    today = day;
}
