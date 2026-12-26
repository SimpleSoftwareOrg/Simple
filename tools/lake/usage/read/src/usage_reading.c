#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "tools/lake/usage/read/src/usage_reading.h"

bool usage_reading_open(usage_reading *reading, core_str_t model, int64_t file_ms) {
    memset(reading, 0, sizeof *reading);
    if (model.len > USAGE_TEXT_BYTES) return false;
    if (model.len > 0) memcpy(reading->file.model, model.ptr, model.len);
    reading->file.time_ms = file_ms;
    return true;
}

void usage_reading_clear(usage_reading *reading) {
    memset(reading->fields, 0, sizeof reading->fields);
    memset(&reading->answer, 0, sizeof reading->answer);
    memset(&reading->limit, 0, sizeof reading->limit);
    reading->odd = false;
}

usage_line_kind usage_reading_odd(usage_reading *reading) {
    memset(&reading->answer, 0, sizeof reading->answer);
    memset(&reading->limit, 0, sizeof reading->limit);
    reading->odd = true;
    return USAGE_LINE_ODD;
}

bool usage_field_is(const usage_field *field, const char *text) {
    return field->kind == USAGE_FIELD_TEXT && strcmp(field->text, text) == 0;
}

bool usage_field_absent(const usage_field *field) {
    return field->kind == USAGE_FIELD_MISSING || field->kind == USAGE_FIELD_NULL;
}

bool usage_field_filled(const usage_field *field) {
    return field->kind == USAGE_FIELD_TEXT && field->text[0] != '\0';
}

bool usage_field_text(const usage_field *field, char *text) {
    if (usage_field_absent(field)) return true;
    if (field->kind != USAGE_FIELD_TEXT) return false;
    memcpy(text, field->text, sizeof field->text);
    return true;
}

bool usage_field_number(usage_reading *reading, uint32_t place, uint64_t *number) {
    const usage_field *field = &reading->fields[place];
    if (usage_field_absent(field)) return false;
    if (field->kind == USAGE_FIELD_NUMBER && jnum_to_u64(core_str_from_cstr(field->text), number)) return true;
    reading->odd = true;
    return false;
}

void usage_reading_tokens(usage_reading *reading, uint32_t place, usage_kind kind) {
    if (!usage_field_number(reading, place, &reading->answer.tokens[kind])) return;
    reading->answer.known = (uint8_t)(reading->answer.known | (1u << kind));
}

bool usage_reading_known(const usage_reading *reading, usage_kind kind) {
    return (reading->answer.known & (1u << kind)) != 0;
}

void usage_reading_split_thinking(usage_reading *reading) {
    uint64_t *text = &reading->answer.tokens[USAGE_OUT_TEXT];
    uint64_t *thinking = &reading->answer.tokens[USAGE_OUT_THINK];
    if (!usage_reading_known(reading, USAGE_OUT_TEXT)) {
        reading->odd = true;
        return;
    }
    if (*thinking > *text) {
        reading->odd = true;
        *thinking = *text;
    }
    *text -= *thinking;
}
