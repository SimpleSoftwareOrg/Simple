#include "lib/base/core/narrow.h"
#include "lib/fmt/reldecl/src/reldecl_internal.h"

static bool read_name(reldecl_cursor *cursor, size_t most, core_str_t *name) {
    if (!reldecl_next_word(cursor, name)) return false;
    return reldecl_name_valid(*name, most) || reldecl_refuse(cursor, RELDECL_BAD_NAME, *name);
}

static bool read_field(reldecl_cursor *cursor, core_str_t *field) {
    if (!reldecl_next_word(cursor, field)) return false;
    return reldecl_field_valid(*field) || reldecl_refuse(cursor, RELDECL_BAD_NAME, *field);
}

static bool read_text(reldecl_cursor *cursor, size_t most, core_str_t *text) {
    *text = cursor->rest;
    cursor->rest = (core_str_t){0};
    if (text->len == 0) return reldecl_refuse(cursor, RELDECL_MISSING, *text);
    return (text->len <= most && text->ptr[0] != ' ') || reldecl_refuse(cursor, RELDECL_BAD_TEXT, *text);
}

static bool read_where(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t pair;
    core_str_t digits;
    reldecl_number number;
    if (!reldecl_next_word(cursor, &pair)) return false;
    if (row->where_count == RELDECL_WHERES) return reldecl_refuse(cursor, RELDECL_TOO_MANY, pair);
    reldecl_where *where = &row->wheres[row->where_count];
    if (!core_str_split_once(pair, core_str_from_cstr("="), &where->field, &digits) || !reldecl_field_valid(where->field)) {
        return reldecl_refuse(cursor, RELDECL_BAD_NAME, pair);
    }
    if (!reldecl_take_number(digits, &number) || number.share || digits.ptr[0] == '+') {
        return reldecl_refuse(cursor, RELDECL_BAD_NUMBER, pair);
    }
    where->value = number.value;
    row->where_count++;
    return true;
}

static bool read_edge(reldecl_cursor *cursor, core_str_t *word, reldecl_number *edge) {
    if (!reldecl_next_word(cursor, word)) return false;
    return (reldecl_take_number(*word, edge) && edge->sign) || reldecl_refuse(cursor, RELDECL_BAD_NUMBER, *word);
}

static bool read_range(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    reldecl_number low;
    reldecl_number high;
    if (!read_edge(cursor, &word, &low) || !reldecl_expect(cursor, "to") || !read_edge(cursor, &word, &high)) return false;
    if (low.share != high.share) return reldecl_refuse(cursor, RELDECL_BAD_NUMBER, word);
    if (low.value > high.value) return reldecl_refuse(cursor, RELDECL_BACKWARDS, word);
    row->low = low.value;
    row->high = high.value;
    row->range = low.share ? RELDECL_RANGE_SHARE : RELDECL_RANGE_NUMBER;
    return !low.share || (reldecl_expect(cursor, "of") && read_field(cursor, &row->share_of));
}

static bool read_change(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    if (!read_name(cursor, RELDECL_NAME_BYTES, &row->name) || !read_field(cursor, &row->field)) return false;
    if (!reldecl_next_word(cursor, &word)) return false;
    while (reldecl_same(word, "where")) {
        if (!read_where(cursor, row) || !reldecl_next_word(cursor, &word)) return false;
    }
    if (reldecl_same(word, "from")) return read_range(cursor, row);
    if (!reldecl_same(word, "any")) return reldecl_refuse(cursor, RELDECL_UNKNOWN_WORD, word);
    row->range = RELDECL_RANGE_ANY;
    return true;
}

static bool read_times(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    core_str_t digits;
    core_str_t behind;
    uint64_t times = 0;
    if (!reldecl_next_word(cursor, &word)) return false;
    bool marked = core_str_split_once(word, core_str_from_cstr("x"), &digits, &behind) && behind.len == 0;
    if (!marked || !reldecl_take_whole(digits, RELDECL_TIMES_MOST, &times) || times == 0 || !core_narrow_u32(times, &row->times)) {
        return reldecl_refuse(cursor, RELDECL_BAD_NUMBER, word);
    }
    return true;
}

static bool read_alarm(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    reldecl_number alarm;
    if (!reldecl_expect(cursor, "alarm") || !reldecl_next_word(cursor, &word)) return false;
    if (!reldecl_take_number(word, &alarm) || alarm.sign || alarm.share != (row->unit == RELDECL_UNIT_SHARE)) {
        return reldecl_refuse(cursor, RELDECL_BAD_NUMBER, word);
    }
    row->alarm = alarm.value;
    return !alarm.share || alarm.value <= RELDECL_WHOLE || reldecl_refuse(cursor, RELDECL_BAD_NUMBER, word);
}

static bool read_unit(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    if (!reldecl_next_word(cursor, &word)) return false;
    for (row->unit = RELDECL_UNIT_COUNT; row->unit < RELDECL_UNITS; row->unit++) {
        if (reldecl_same(word, reldecl_unit_words.words[row->unit])) return true;
    }
    return reldecl_refuse(cursor, RELDECL_UNKNOWN_WORD, word);
}

static bool read_worse(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    if (!reldecl_next_word(cursor, &word)) return false;
    for (row->worse = RELDECL_WORSE_UP; row->worse < RELDECL_WORSES; row->worse++) {
        if (reldecl_same(word, reldecl_worse_words.words[row->worse])) return true;
    }
    return reldecl_refuse(cursor, RELDECL_UNKNOWN_WORD, word);
}

static bool read_figure(reldecl_cursor *cursor, reldecl_row *row) {
    if (!read_name(cursor, RELDECL_FIGURE_BYTES, &row->name)) return false;
    if (!read_unit(cursor, row) || !reldecl_expect(cursor, "worse") || !read_worse(cursor, row)) return false;
    return read_alarm(cursor, row);
}

static bool read_word(reldecl_cursor *cursor, reldecl_row *row) {
    core_str_t word;
    if (!reldecl_next_word(cursor, &word)) return false;
    for (row->word = RELDECL_CHANGE; row->word < RELDECL_WORDS; row->word++) {
        if (reldecl_same(word, reldecl_row_words.words[row->word])) return true;
    }
    return reldecl_refuse(cursor, RELDECL_UNKNOWN_WORD, word);
}

static bool read_parts(reldecl_cursor *cursor, reldecl_row *row) {
    switch (row->word) {
    case RELDECL_CHANGE: return read_change(cursor, row);
    case RELDECL_TIME: return read_times(cursor, row);
    case RELDECL_PERSON: return reldecl_expect(cursor, "no") && read_text(cursor, RELDECL_REASON_BYTES, &row->text);
    case RELDECL_SAYS: return read_text(cursor, RELDECL_SAYS_BYTES, &row->text);
    case RELDECL_FIGURE: return read_figure(cursor, row);
    default: return read_name(cursor, RELDECL_NAME_BYTES, &row->name);
    }
}

bool reldecl_read_row(reldecl_cursor *cursor, reldecl_row *row) {
    *row = (reldecl_row){.line = cursor->line};
    if (!read_word(cursor, row) || !read_parts(cursor, row)) return false;
    return cursor->rest.len == 0 || reldecl_refuse(cursor, RELDECL_EXTRA, cursor->rest);
}
