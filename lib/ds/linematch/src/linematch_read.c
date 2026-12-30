#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "lib/ds/linematch/src/linematch_internal.h"

enum { NUMBER_MOST = 1000, CONTROL_END = 0x20, DELETE_SIGN = 0x7F };

uint32_t linematch_byte(core_str_t text, size_t place) {
    return place < text.len ? (unsigned char)text.ptr[place] : linematch_none;
}

uint32_t linematch_look(const linematch_reader *reader, size_t ahead) {
    return linematch_byte(reader->text, reader->place + ahead);
}

bool linematch_one_of(uint32_t sign, const char *signs) {
    for (const char *each = signs; *each != '\0'; each++) {
        if ((unsigned char)*each == sign) {
            return true;
        }
    }
    return false;
}

bool linematch_is_rest(uint32_t sign) {
    return sign >= LINEMATCH_ASCII_END && sign < LINEMATCH_SIGN_BEGIN;
}

bool linematch_is_letter(uint32_t sign) {
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z');
}

static bool is_extended(const linematch_reader *reader) {
    return reader->options->spelling == LINEMATCH_EXTENDED;
}

static bool is_digit(uint32_t sign) {
    return sign >= '0' && sign <= '9';
}

static bool read_number(core_str_t text, size_t *place, uint32_t *number) {
    size_t begin = *place;
    uint32_t value = 0;
    for (uint32_t sign = linematch_byte(text, *place); is_digit(sign); sign = linematch_byte(text, *place)) {
        value = value * CORE_DECIMAL_BASE + sign - '0';
        value = value < NUMBER_MOST ? value : NUMBER_MOST;
        ++*place;
    }
    *number = value;
    return *place != begin;
}

static bool scan_count(const linematch_reader *reader, linematch_count *count) {
    core_str_t end = core_str_from_cstr(is_extended(reader) ? "}" : "\\}");
    size_t place = reader->place;
    bool has_least = read_number(reader->text, &place, &count->least);
    count->most = count->least;
    if (linematch_byte(reader->text, place) == ',') {
        place++;
        if (!read_number(reader->text, &place, &count->most)) {
            count->most = linematch_none;
        }
    } else if (!has_least) {
        count->is_broken = linematch_byte(reader->text, place) == '}';
        return false;
    }
    count->is_broken = linematch_byte(reader->text, place) == ',';
    count->end = place + end.len;
    return core_str_starts_with((core_str_t){reader->text.ptr + place, reader->text.len - place}, end);
}

static bool counted(linematch_reader *reader) {
    linematch_count count = {0};
    if (!scan_count(reader, &count) || count.least > count.most) {
        return linematch_refuse(reader, LINEMATCH_BAD_COUNT);
    }
    if (count.least > LINEMATCH_REPEATS || (count.most > LINEMATCH_REPEATS && count.most != linematch_none)) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    reader->place = count.end;
    return linematch_repeat(reader, count);
}

static bool open_group(linematch_reader *reader) {
    if (is_extended(reader) && linematch_look(reader, 0) == '?') {
        return linematch_refuse(reader, LINEMATCH_LOOK_AROUND);
    }
    return linematch_open(reader);
}

static bool operate(linematch_reader *reader, uint32_t sign) {
    switch (sign) {
    case '(':
        return open_group(reader);
    case ')':
        return linematch_close(reader);
    case '|':
        return linematch_bar(reader);
    case '{':
        return counted(reader);
    case '*':
        return linematch_repeat(reader, (linematch_count){.least = 0, .most = linematch_none});
    case '+':
        return linematch_repeat(reader, (linematch_count){.least = 1, .most = linematch_none});
    default:
        return linematch_repeat(reader, (linematch_count){.least = 0, .most = 1});
    }
}

static bool operates(const linematch_reader *reader, uint32_t sign) {
    linematch_count count = {0};
    if (!is_extended(reader)) {
        return sign == '*' && reader->state == LINEMATCH_INSIDE;
    }
    if (sign == ')') {
        return reader->depth > 0 || reader->options->whole_word || reader->options->whole_line;
    }
    if (sign == '{') {
        return scan_count(reader, &count) || count.is_broken || reader->atom == linematch_none;
    }
    return linematch_one_of(sign, "*(|+?");
}

static bool plain(linematch_reader *reader, uint32_t sign) {
    bool ignores = reader->options->ignore_case;
    linematch_begin_atom(reader);
    if (ignores && linematch_is_letter(sign)) {
        return linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_LETTER, .value = sign | LINEMATCH_CASE});
    }
    if (sign >= LINEMATCH_ASCII_END && (ignores || linematch_is_rest(sign))) {
        return linematch_refuse(reader, LINEMATCH_OUTSIDE_ASCII);
    }
    if (!linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_BYTE, .value = sign})) {
        return false;
    }
    while (sign >= LINEMATCH_SIGN_BEGIN && linematch_is_rest(linematch_look(reader, 0))) {
        if (!linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_BYTE, .value = linematch_look(reader, 0)})) {
            return false;
        }
        reader->place++;
    }
    return true;
}

static bool anchor(linematch_reader *reader, linematch_kind kind, linematch_state state) {
    reader->atom = linematch_none;
    reader->state = state;
    return linematch_add(reader, (linematch_step){.kind = kind});
}

static linematch_kind edge_kind(uint32_t sign) {
    switch (sign) {
    case 'b':
        return LINEMATCH_STEP_EDGE;
    case 'B':
        return LINEMATCH_STEP_NO_EDGE;
    case '<':
        return LINEMATCH_STEP_WORD_BEGIN;
    case '>':
        return LINEMATCH_STEP_WORD_END;
    default:
        return LINEMATCH_STEP_NOTHING;
    }
}

static bool is_unknown(uint32_t sign) {
    return sign < CONTROL_END || sign >= DELETE_SIGN || linematch_is_letter(sign) || linematch_one_of(sign, "0'`");
}

static bool escape(linematch_reader *reader, uint32_t sign) {
    linematch_kind kind = edge_kind(sign);
    if (kind != LINEMATCH_STEP_NOTHING) {
        return anchor(reader, kind, LINEMATCH_INSIDE);
    }
    if (linematch_one_of(sign, "wWsSdD")) {
        return linematch_named_set(reader, sign);
    }
    if (is_unknown(sign)) {
        return linematch_refuse(reader, LINEMATCH_UNKNOWN_ESCAPE);
    }
    return is_digit(sign) ? linematch_refuse(reader, LINEMATCH_BACK_REFERENCE) : plain(reader, sign);
}

static bool backslash(linematch_reader *reader) {
    uint32_t sign = linematch_look(reader, 0);
    reader->place++;
    if (!is_extended(reader) && linematch_one_of(sign, "(){|+?")) {
        return operate(reader, sign);
    }
    return escape(reader, sign);
}

static bool dollar_ends(const linematch_reader *reader) {
    uint32_t next = linematch_look(reader, 0);
    if (is_extended(reader) || next == linematch_none || next == '\n') {
        return true;
    }
    return next == '\\' && linematch_one_of(linematch_look(reader, 1), ")|");
}

static bool anchor_or_plain(linematch_reader *reader, uint32_t sign) {
    if (sign == '^' && (is_extended(reader) || reader->state == LINEMATCH_BEGINNING)) {
        return anchor(reader, LINEMATCH_STEP_LINE_BEGIN, LINEMATCH_AFTER_ANCHOR);
    }
    if (sign == '$' && dollar_ends(reader)) {
        return anchor(reader, LINEMATCH_STEP_LINE_END, LINEMATCH_INSIDE);
    }
    return plain(reader, sign);
}

static bool line_feed(linematch_reader *reader) {
    return reader->depth > 0 ? linematch_refuse(reader, LINEMATCH_BAD_GROUP) : linematch_bar(reader);
}

bool linematch_read_sign(linematch_reader *reader, uint32_t sign) {
    if (sign == '\n') {
        return line_feed(reader);
    }
    if (reader->options->spelling == LINEMATCH_FIXED) {
        return plain(reader, sign);
    }
    switch (sign) {
    case '\\':
        return backslash(reader);
    case '[':
        return linematch_bracket(reader);
    case '.':
        return linematch_named_set(reader, sign);
    default:
        return operates(reader, sign) ? operate(reader, sign) : anchor_or_plain(reader, sign);
    }
}
