#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/useline/src/useline_form.h"

enum { LINE_FIRST_SIGN = 0x21, LINE_LAST_SIGN = 0x7E };

static const char line_version[] = "1";

static bool is_none(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr("-"));
}

static bool signs_ok(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char sign = (unsigned char)text.ptr[index];
        if (sign != '\t' && (sign < LINE_FIRST_SIGN || sign > LINE_LAST_SIGN)) return false;
    }
    return true;
}

static bool read_decimal(core_str_t text, int64_t *value) {
    uint64_t number = 0;
    if (text.len > 1 && text.ptr[0] == '0') return false;
    if (!core_parse_u64(text, &number) || number > INT64_MAX) return false;
    *value = (int64_t)number;
    return true;
}

static bool read_word(useline_look_of look, core_str_t text, int64_t *value) {
    int64_t place = 0;
    const char *word = useline_word(look, place);
    while (word != NULL && !core_str_eq(text, core_str_from_cstr(word))) {
        place++;
        word = useline_word(look, place);
    }
    *value = place;
    return word != NULL;
}

static bool read_value(const useline_field *field, core_str_t text, int64_t *value) {
    uint64_t number = 0;
    *value = USELINE_NONE;
    if (is_none(text)) return true;
    if (field->look == USELINE_DECIMAL) return read_decimal(text, value);
    if (field->look != USELINE_HASH) return read_word(field->look, text, value);
    if (!useline_hex_read(text, USELINE_NUMBER_SIGNS, &number)) return false;
    *value = (int64_t)number;
    return true;
}

static bool take_text(core_str_t *rest, bool last, core_str_t *text) {
    core_str_t tail = {NULL, 0};
    bool more = core_str_split_once(*rest, core_str_from_cstr("\t"), text, &tail);
    *rest = tail;
    return more != last;
}

static useline_fault read_fields(const useline_shape *shape, core_str_t rest, useline_line *line) {
    core_str_t text;
    if (!take_text(&rest, false, &text)) return USELINE_E_FIELDS;
    if (!useline_hex_read(text, USELINE_SESSION_SIGNS, &line->session)) return USELINE_E_VALUE;
    for (uint32_t index = 0; index < shape->count; index++) {
        const useline_field *field = &shape->fields[index];
        int64_t value = 0;
        if (!take_text(&rest, index + 1 == shape->count, &text)) return USELINE_E_FIELDS;
        if (!read_value(field, text, &value) || !useline_value_ok(field, value)) return USELINE_E_VALUE;
        memcpy((unsigned char *)line + field->offset, &value, sizeof value);
    }
    return USELINE_GOOD;
}

static bool read_kind(core_str_t text, useline_kind *kind) {
    if (text.len != 1) return false;
    for (*kind = USELINE_BEGINS; *kind < USELINE_KINDS; (*kind)++) {
        if (useline_shape_of(*kind)->letter == text.ptr[0]) return true;
    }
    return false;
}

static useline_fault read_line(core_str_t text, useline_line *line) {
    core_str_t part = text;
    core_str_t rest = text;
    if (text.len > USELINE_LINE_MOST) return USELINE_E_LONG;
    if (!signs_ok(text)) return USELINE_E_SIGN;
    core_str_halve(rest, core_str_from_cstr("\t"), &part, &rest);
    if (!read_kind(part, &line->kind)) return USELINE_E_KIND;
    if (rest.len == 0) return USELINE_E_VERSION;
    core_str_halve(rest, core_str_from_cstr("\t"), &part, &rest);
    if (!core_str_eq(part, core_str_from_cstr(line_version))) return USELINE_E_VERSION;
    return read_fields(useline_shape_of(line->kind), rest, line);
}

useline_fault useline_read(core_str_t text, useline_line *line) {
    useline_fault fault;
    memset(line, 0, sizeof *line);
    fault = read_line(text, line);
    if (fault != USELINE_GOOD) memset(line, 0, sizeof *line);
    return fault;
}

static void put_value(core_buf_t *into, const useline_field *field, int64_t value) {
    core_buf_put_char(into, '\t');
    if (value == USELINE_NONE) {
        core_buf_put_char(into, '-');
    } else if (field->look == USELINE_DECIMAL) {
        core_buf_put_u64(into, (uint64_t)value);
    } else if (field->look == USELINE_HASH) {
        useline_hex_write(into, USELINE_NUMBER_SIGNS, (uint64_t)value);
    } else {
        core_buf_put_str(into, core_str_from_cstr(useline_word(field->look, value)));
    }
}

static bool put_line(core_buf_t *into, const useline_shape *shape, const useline_line *line) {
    core_buf_put_char(into, shape->letter);
    core_buf_put_char(into, '\t');
    core_buf_put_str(into, core_str_from_cstr(line_version));
    core_buf_put_char(into, '\t');
    useline_hex_write(into, USELINE_SESSION_SIGNS, line->session);
    for (uint32_t index = 0; index < shape->count; index++) {
        int64_t value = 0;
        memcpy(&value, (const unsigned char *)line + shape->fields[index].offset, sizeof value);
        if (!useline_value_ok(&shape->fields[index], value)) return false;
        put_value(into, &shape->fields[index], value);
    }
    return !core_buf_overflow(into);
}

bool useline_write(core_buf_t *into, const useline_line *line) {
    const useline_shape *shape = useline_shape_of(line->kind);
    core_buf_t before = *into;
    if (shape == NULL || core_buf_overflow(into)) return false;
    if (put_line(into, shape, line)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}
