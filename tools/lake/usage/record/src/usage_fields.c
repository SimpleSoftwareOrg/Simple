#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/usage/record/src/usage_fields.h"

static bool printable(const char *text, size_t length) {
    size_t index;
    for (index = 0; index < length; index++) {
        unsigned char character = (unsigned char)text[index];
        if (character < 0x20u || character > 0x7eu) return false;
    }
    return true;
}

void usage_fields_start(usage_fields *fields, core_str_t line) {
    fields->rest = line;
    fields->more = true;
    fields->failed = false;
}

bool usage_fields_done(const usage_fields *fields) {
    return !fields->failed && !fields->more;
}

static core_str_t take_field(usage_fields *fields) {
    static const core_str_t tab = {"\t", 1};
    core_str_t field;
    core_str_t rest;
    if (!fields->more) fields->failed = true;
    fields->more = core_str_split_once(fields->rest, tab, &field, &rest);
    fields->rest = rest;
    return field;
}

void usage_take_text(usage_fields *fields, char *text, size_t most) {
    core_str_t field = take_field(fields);
    if (field.len > most || !printable(field.ptr, field.len)) {
        fields->failed = true;
        return;
    }
    if (field.len > 0) memcpy(text, field.ptr, field.len);
    text[field.len] = '\0';
}

bool usage_take_number(usage_fields *fields, uint64_t most, uint64_t *value) {
    core_str_t field = take_field(fields);
    uint64_t number = 0;
    if (field.len == 0) return false;
    if ((field.len > 1 && field.ptr[0] == '0') || !core_parse_u64(field, &number) || number > most) {
        fields->failed = true;
        return false;
    }
    *value = number;
    return true;
}

bool usage_take_time(usage_fields *fields, int64_t *time_ms) {
    uint64_t number = 0;
    if (!usage_take_number(fields, INT64_MAX, &number)) return false;
    *time_ms = (int64_t)number;
    return true;
}

uint8_t usage_take_word(usage_fields *fields, const char *const *words, uint8_t count) {
    core_str_t field = take_field(fields);
    uint8_t index;
    for (index = 1; index < count; index++) {
        if (core_str_eq(field, core_str_from_cstr(words[index]))) return index;
    }
    fields->failed = true;
    return 0;
}

bool usage_text_fits(const char *text, size_t most) {
    const char *end = memchr(text, '\0', most + 1);
    return end != NULL && printable(text, (size_t)(end - text));
}

void usage_put_text(core_buf_t *line, const char *text) {
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(text));
}

void usage_put_number(core_buf_t *line, bool known, uint64_t value) {
    core_buf_put_char(line, '\t');
    if (known) core_buf_put_u64(line, value);
}

bool usage_put_end(core_buf_t *line, size_t start) {
    if (!core_buf_overflow(line)) return true;
    core_buf_truncate(line, start);
    return false;
}
