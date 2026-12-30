#include "tools/measure/parts/tests/measureparts_kit.h"

#include <stdlib.h>

#include "lib/base/core/buf.h"

enum { KIT_TEXT_BYTES = 1048576, KIT_LINE_BYTES = 512 };

static measureparts_list kit_lists[2];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena_bytes[MEASUREPARTS_ARENA_BYTES];
static core_arena_t kit_arena;
static char kit_line_bytes[KIT_LINE_BYTES];
static char kit_text_bytes[KIT_TEXT_BYTES];
static char kit_out_bytes[KIT_TEXT_BYTES];
static core_buf_t kit_out_buf;
static uint32_t kit_refused_write;
static uint32_t kit_writes;

static bool write_part(void *context, const char *text, size_t length) {
    core_buf_t *output = context;
    kit_writes++;
    if (kit_writes == kit_refused_write) return false;
    core_buf_put(output, text, length);
    return !core_buf_overflow(output);
}

static void put_part(core_buf_t *buf, const char *text) {
    core_buf_put_str(buf, core_str_from_cstr(text));
}

measureparts_list *measureparts_kit_list(uint32_t which) {
    measureparts_kit_require(which < 2);
    measureparts_kit_require(core_arena_init(&kit_arena, kit_arena_bytes, sizeof kit_arena_bytes));
    measureparts_begin(&kit_lists[which]);
    return &kit_lists[which];
}

measureparts_answer measureparts_kit_screens(measureparts_list *list, const char *folder, const char *text) {
    return measureparts_read_screens(list, &kit_arena, core_str_from_cstr(folder), core_str_from_cstr(text));
}

const char *measureparts_kit_line(const char *screen, const char *element, const char *type) {
    core_buf_t buf;
    measureparts_kit_require(core_buf_init(&buf, kit_line_bytes, sizeof kit_line_bytes));
    put_part(&buf, "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"");
    put_part(&buf, screen);
    put_part(&buf, "\",\"components\":[{\"id\":\"");
    put_part(&buf, element);
    put_part(&buf, "\",\"component\":\"");
    put_part(&buf, type);
    put_part(&buf, "\"}]}}\n");
    measureparts_kit_require(!core_buf_overflow(&buf));
    return core_buf_cstr(&buf);
}

static measureparts_out text_out(void) {
    measureparts_kit_require(core_buf_init(&kit_out_buf, kit_text_bytes, sizeof kit_text_bytes));
    kit_refused_write = 0;
    kit_writes = 0;
    return (measureparts_out){&kit_out_buf, write_part};
}

const char *measureparts_kit_written(const measureparts_list *list) {
    measureparts_out out = text_out();
    return measureparts_write(list, &out) ? core_buf_cstr(&kit_out_buf) : "false";
}

const char *measureparts_kit_refused(const measureparts_list *list) {
    measureparts_out out = text_out();
    return measureparts_write_refusals(list, &out) ? core_buf_cstr(&kit_out_buf) : "false";
}

const char *measureparts_kit_changed(const measureparts_list *before, const measureparts_list *after) {
    measureparts_out out = text_out();
    return measureparts_write_changes(before, after, &out) ? core_buf_cstr(&kit_out_buf) : "false";
}

measureparts_out measureparts_kit_out(uint32_t refused_write) {
    measureparts_kit_require(core_buf_init(&kit_out_buf, kit_out_bytes, sizeof kit_out_bytes));
    kit_refused_write = refused_write;
    kit_writes = 0;
    return (measureparts_out){&kit_out_buf, write_part};
}

void measureparts_kit_require(bool holds) {
    if (!holds) abort();
}
