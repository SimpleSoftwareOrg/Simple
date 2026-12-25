#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/usage/against/src/usage_against_parts.h"

enum { FIELD_PROGRAM = 0, FIELD_FIRST_DAY, FIELD_SCOPE, FIELD_KEY, FIELD_NUMBERS, FIELDS = FIELD_NUMBERS + USAGE_AGAINST_KINDS };
enum { PROGRAMS = USAGE_OPENCODE + 1 };

typedef struct their_row {
    uint8_t program;
    uint8_t scope;
    int32_t first_day;
    char key[USAGE_TEXT_BYTES + 1];
    usage_against_side side;
} their_row;

static bool split(core_str_t line, core_str_t *fields) {
    static const core_str_t tab = {"\t", 1};
    uint32_t place;
    for (place = 0; place + 1 < FIELDS; place++) {
        if (!core_str_split_once(line, tab, &fields[place], &line)) return false;
    }
    fields[FIELDS - 1] = line;
    return core_str_find(line, tab) == CORE_NPOS;
}

static bool word_of(core_str_t field, const char *const *words, uint8_t count, uint8_t *found) {
    uint8_t place;
    for (place = 0; place < count; place++) {
        if (words[place][0] == '\0' || !core_str_eq(field, core_str_from_cstr(words[place]))) continue;
        *found = place;
        return true;
    }
    return false;
}

static bool copy_key(core_str_t field, char *key) {
    size_t place;
    if (field.len == 0 || field.len > USAGE_TEXT_BYTES) return false;
    for (place = 0; place < field.len; place++) {
        if (field.ptr[place] < ' ' || field.ptr[place] > '~') return false;
        key[place] = field.ptr[place];
    }
    return true;
}

static bool read_key(const core_str_t *fields, their_row *row) {
    core_str_t field = fields[FIELD_KEY];
    int32_t day = 0;
    if (row->scope == USAGE_AGAINST_WEEK) return field.len == 0 && copy_key(fields[FIELD_FIRST_DAY], row->key);
    if (!copy_key(field, row->key)) return false;
    if (row->scope == USAGE_AGAINST_SESSION) return true;
    return eutime_day_from_text(field, &day) && day >= row->first_day && day < row->first_day + USAGE_AGAINST_DAYS;
}

static bool read_number(core_str_t field, uint32_t kind, usage_against_side *side) {
    uint64_t number = 0;
    if (field.len == 0) return true;
    if (field.len > 1 && field.ptr[0] == '0') return false;
    return core_parse_u64(field, &number) && usage_against_add(side, kind, number);
}

static bool read_row(core_str_t line, their_row *row) {
    static const char *const programs[PROGRAMS] = {"", "claude", "agy", "opencode"};
    static const char *const scopes[USAGE_AGAINST_SCOPES] = {"week", "day", "session"};
    core_str_t fields[FIELDS];
    uint32_t kind;
    memset(row, 0, sizeof *row);
    if (!split(line, fields)) return false;
    if (!word_of(fields[FIELD_PROGRAM], programs, PROGRAMS, &row->program)) return false;
    if (!word_of(fields[FIELD_SCOPE], scopes, USAGE_AGAINST_SCOPES, &row->scope)) return false;
    if (!eutime_day_from_text(fields[FIELD_FIRST_DAY], &row->first_day) || !read_key(fields, row)) return false;
    for (kind = 0; kind < USAGE_AGAINST_KINDS; kind++) {
        if (!read_number(fields[FIELD_NUMBERS + kind], kind, &row->side)) return false;
    }
    return true;
}

static usage_against_rc take_line(usage_against *against, core_str_t line) {
    their_row row;
    usage_against_group *group;
    if (!read_row(line, &row)) return USAGE_AGAINST_TABLE;
    if (row.first_day != against->first_day) return USAGE_AGAINST_OK;
    group = usage_against_group_of(against, &(usage_against_place){row.program, USAGE_AGAINST_WEEK, against->week});
    if (group == NULL) return USAGE_AGAINST_FULL;
    group = usage_against_group_of(against, &(usage_against_place){row.program, row.scope, row.key});
    if (group == NULL) return USAGE_AGAINST_FULL;
    if (group->named) return USAGE_AGAINST_TABLE;
    group->named = true;
    group->theirs = row.side;
    return USAGE_AGAINST_OK;
}

usage_against_rc usage_against_theirs(usage_against *against, core_str_t text) {
    static const core_str_t line_end = {"\n", 1};
    usage_against_rc result = USAGE_AGAINST_OK;
    against->line = 0;
    while (result == USAGE_AGAINST_OK && text.len > 0) {
        core_str_t line;
        against->line++;
        if (!core_str_split_once(text, line_end, &line, &text)) return USAGE_AGAINST_TABLE;
        result = take_line(against, line);
    }
    return result;
}
