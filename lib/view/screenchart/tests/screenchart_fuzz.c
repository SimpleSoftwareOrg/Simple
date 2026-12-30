#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/view/screenchart/tests/screenchart_kit.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"

enum { FUZZ_BYTES = 16384, FUZZ_ROW = 32768, FUZZ_ARENA = 1048576, FUZZ_EDIT = 3, FUZZ_EDITS = 3, FUZZ_POINT = 3, FUZZ_POINTS = 40, FUZZ_NAME = 49 };

static const char *const fuzz_words[] = {
    "null", "[]", "{}", "\"\"", "0", "1", "40", "\"root\"", "\"days\"", "\"parts\"", "\"day\"", "\"day_state\"", "\"asked_count\"", "\"slow_ms_count\"",
    "\"taken_cents\"", "\"share_count\"", "\"total_count\"", "\"old\"", "\"part\"", "\"bars\"", "\"pie\"", "\"asked\"", "\"slow\"", "\"card\"",
    "\"Series\"", "\"BarChart\"", "\"PieChart\"", "\"Column\"", "\"Text\"", "\"rows\"", "\"label\"", "\"value\"", "\"values\"", "\"unknown\"", "\"unit\"",
    "\"color\"", "\"red\"", "\"@path\"", "\"@call\"", "\"juiPick\"", "\"juiDivide\"", "{\"@path\":\"taken_cents\"}", "{\"@path\":\"day\"}", "\"known\"",
    "\"spent_count\"", "\"rough_count\"", "\"estimated\"", "{\"@path\":\"known\"}",
    "{\"@path\":\"spent_count\"}",
    "{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"asked_count\"},\"b\":7,\"decimals\":3}}",
    "{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"share_count\"},\"b\":-1}}", "[\"asked\"]", "[\"slow\",\"asked\"]", "[\"asked\",\"asked\"]"};
static const char *const fuzz_values[] = {"null", "0", "-1", "7", "1073741823", "1073741824", "-1073741824", "9223372036854775807", "-9223372036854775808",
                                          "1000000000000000", "1.5", "1e3", "\"7\"", "[]", "true", "999"};
static const char *const fuzz_days[] = {"\"2026-12-24\"", "null", "\"\"", "\"2026-02-30\"", "\"9999-12-31\"", "\"Night \\\"one\\\"\"", "5", "\"1969-12-31\""};
static const char *const fuzz_facts[] = {"true", "false", "null", "1"};
static const char *const fuzz_states[] = {"\"own\"", "\"disk\"", "\"new\"", "null"};

static char fuzz_text[2][FUZZ_BYTES];
static char fuzz_row[FUZZ_ROW];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static size_t fuzz_value_end(const char *text, size_t start) {
    if (text[start] != '"') return start + strcspn(text + start, ",]}");
    size_t end = start + 1;
    while (text[end] != '\0' && text[end] != '"') end += text[end] == '\\' && text[end + 1] != '\0' ? 2 : 1;
    return text[end] == '\0' ? end : end + 1;
}

static void fuzz_edited(char *into, const char *from, const uint8_t *edit) {
    size_t length = strlen(from);
    size_t place = (size_t)(edit[0] | (uint32_t)edit[1] << 8U) % length;
    size_t start = place + strcspn(from + place, "\":");
    if (start < length && from[start] == ':') start++;
    size_t end = start < length ? fuzz_value_end(from, start) : length;
    core_buf_t text;
    fuzz_require(core_buf_init(&text, into, FUZZ_BYTES));
    core_buf_put(&text, from, start);
    core_buf_put_str(&text, core_str_from_cstr(fuzz_words[edit[2] % (sizeof fuzz_words / sizeof *fuzz_words)]));
    core_buf_put(&text, from + end, length - end);
    fuzz_require(!core_buf_overflow(&text));
}

static void fuzz_put(core_buf_t *row, const char *key, const char *value) {
    core_buf_put_str(row, core_str_from_cstr(key));
    core_buf_put_str(row, core_str_from_cstr(value));
}

static const char *fuzz_number(uint8_t byte) {
    return fuzz_values[byte % (sizeof fuzz_values / sizeof *fuzz_values)];
}

static void fuzz_point(core_buf_t *row, const uint8_t *point, bool first) {
    fuzz_put(row, first ? "{\"day\":" : ",{\"day\":", fuzz_days[point[0] % (sizeof fuzz_days / sizeof *fuzz_days)]);
    fuzz_put(row, ",\"old\":", fuzz_days[point[0] / 8 % (sizeof fuzz_days / sizeof *fuzz_days)]);
    fuzz_put(row, ",\"part\":", fuzz_states[point[0] % (sizeof fuzz_states / sizeof *fuzz_states)]);
    fuzz_put(row, ",\"asked_count\":", fuzz_number(point[1]));
    fuzz_put(row, ",\"slow_ms_count\":", fuzz_number(point[1] / 16));
    fuzz_put(row, ",\"taken_cents\":", fuzz_number(point[2]));
    fuzz_put(row, ",\"share_count\":", fuzz_number(point[2] / 16));
    fuzz_put(row, ",\"spent_count\":", fuzz_number(point[1] / 2));
    fuzz_put(row, ",\"known\":", fuzz_facts[point[2] % (sizeof fuzz_facts / sizeof *fuzz_facts)]);
    core_buf_put_char(row, '}');
}

static const char *fuzz_rows(const uint8_t *points, size_t count) {
    static const char *const heads[] = {"{\"days\":[", "],\"parts\":["};
    core_buf_t row;
    CORE_BUF_START(&row, fuzz_row);
    for (size_t list = 0; list < 2; list++) {
        core_buf_put_str(&row, core_str_from_cstr(heads[list]));
        for (size_t index = 0; index < count; index++) fuzz_point(&row, points + index * FUZZ_POINT, index == 0);
    }
    core_buf_put_str(&row, core_str_from_cstr("]}"));
    fuzz_require(!core_buf_overflow(&row));
    return core_buf_cstr(&row);
}

static void fuzz_sound(const char *head, const char *text, const char *end) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[FUZZ_ARENA];
    static char whole[FUZZ_ARENA / 8];
    const json_value_t *read = NULL;
    core_arena_t arena;
    core_buf_t json;
    CORE_ARENA_START(&arena, bytes);
    CORE_BUF_START(&json, whole);
    core_buf_put_str(&json, core_str_from_cstr(head));
    core_buf_put_str(&json, core_str_from_cstr(text));
    core_buf_put_str(&json, core_str_from_cstr(end));
    fuzz_require(!core_buf_overflow(&json) && json_parse(&arena, core_buf_str(&json), NULL, (json_output_t){&read, NULL}) == JSON_OK);
}

static void fuzz_drawn(const char *row, bool told) {
    const screendoc *doc = screendoc_chart_kit_read();
    for (uint32_t index = 0; index < doc->part_count; index++) {
        char name[FUZZ_NAME] = {0};
        fuzz_require(doc->parts[index].name.len < sizeof name);
        memcpy(name, doc->parts[index].name.ptr, doc->parts[index].name.len);
        const char *parts = screenchart_kit_parts(name, told);
        if (strcmp(parts, "no chart") != 0) fuzz_sound("[0", parts, "]");
    }
    const char *text = screenchart_kit_row(row, told);
    fuzz_require(strncmp(text, "{", 1) == 0);
    fuzz_sound(text[1] == ',' ? "{\"a\":0" : "{", text + 1, "");
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *text = screendoc_chart_kit_parts;
    if (size == 0) return 0;
    size_t edits = data[0] % (FUZZ_EDITS + 1);
    if (size < 1 + edits * FUZZ_EDIT) return 0;
    for (size_t index = 0; index < edits; index++) {
        fuzz_edited(fuzz_text[index % 2], text, data + 1 + index * FUZZ_EDIT);
        text = fuzz_text[index % 2];
    }
    screenchart_kit_closed(data[0] >> 4U & 3U);
    const uint8_t *points = data + 1 + edits * FUZZ_EDIT;
    size_t count = (size - 1 - edits * FUZZ_EDIT) / FUZZ_POINT;
    if (*screendoc_chart_kit_judged(text) != '\0') return 0;
    fuzz_drawn(fuzz_rows(points, count < FUZZ_POINTS ? count : FUZZ_POINTS), (data[0] & 128) != 0);
    return 0;
}
