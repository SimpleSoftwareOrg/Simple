#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/read/usage_read.h"

enum { FUZZ_FIELDS = 6, FUZZ_LINE_BYTES = 8192 };

static const char *const fuzz_paths[FUZZ_FIELDS] = {"a", "b", "a.a", "a.b", "a.b.a", "b.b.b.b"};
static const char *const fuzz_pieces[] = {
    "{",           "}",        "[",  "]",      ",",    ":",    "\"a\"", "\"b\"",    "\"a\":",       "\"b\":",
    "{\"a\":",     "{\"b\":",  "1",  "-1.5e3", "null", "true", "\"\":", "\"a.b\":", "\"\\u0061\":", "\"\\n\"",
    "[{\"a\":1}]", ",\"b\":{", "}}", " ",
};

static usage_fields_work fuzz_work;
static usage_field fuzz_fields[FUZZ_FIELDS];
static char fuzz_line[FUZZ_LINE_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static void check_field(const usage_field *field, bool whole) {
    size_t length;
    size_t index;
    expect(field->kind <= USAGE_FIELD_OTHER && field->text[USAGE_TEXT_BYTES] == '\0');
    length = strlen(field->text);
    expect(whole || field->kind == USAGE_FIELD_MISSING);
    expect(length == 0 || field->kind == USAGE_FIELD_TEXT || field->kind == USAGE_FIELD_NUMBER);
    for (index = 0; index < length; index++) expect(field->text[index] >= 0x20 && field->text[index] <= 0x7e);
}

static void check_line(core_str_t line) {
    usage_field_table table = {fuzz_paths, fuzz_fields, FUZZ_FIELDS};
    bool whole = usage_fields_read(&fuzz_work, line, &table);
    uint32_t index;
    for (index = 0; index < FUZZ_FIELDS; index++) check_field(&fuzz_fields[index], whole);
    if (fuzz_fields[2].kind != USAGE_FIELD_MISSING) expect(fuzz_fields[0].kind == USAGE_FIELD_OBJECT);
    if (fuzz_fields[4].kind != USAGE_FIELD_MISSING) expect(fuzz_fields[3].kind == USAGE_FIELD_OBJECT);
}

static core_str_t build_line(const uint8_t *data, size_t size) {
    size_t length = 0;
    size_t index;
    for (index = 0; index < size; index++) {
        const char *piece = fuzz_pieces[data[index] % (sizeof fuzz_pieces / sizeof fuzz_pieces[0])];
        size_t bytes = strlen(piece);
        if (length + bytes > sizeof fuzz_line) break;
        memcpy(fuzz_line + length, piece, bytes);
        length += bytes;
    }
    return (core_str_t){fuzz_line, length};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    check_line(raw);
    check_line(build_line(data, size));
    return 0;
}
