#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/ds/linematch/src/linematch_internal.h"

enum { RANGES = 4, ASCII_WORDS = 4, UPPER_WORD = 2, LOWER_WORD = 3, LETTER_BITS = 0x07FFFFFE };
enum { LEAD_WORD = LINEMATCH_SIGN_BEGIN / CORE_BITS_OF_32, LAST_LEAD_WORD = LEAD_WORD + 1 };
enum { NAME_OPEN = sizeof "[:" - 1, NAME_FRAME = NAME_OPEN + sizeof ":]" - 1 };

typedef struct sign_range {
    unsigned char first;
    unsigned char last;
} sign_range;

typedef struct sign_class {
    const char *name;
    sign_range ranges[RANGES];
} sign_class;

typedef struct sign_shape {
    char sign;
    bool others;
    bool beyond;
    sign_range ranges[RANGES];
} sign_shape;

static const sign_class classes[] = {
    {"alpha", {{'A', 'Z'}, {'a', 'z'}}},
    {"digit", {{'0', '9'}}},
    {"upper", {{'A', 'Z'}}},
    {"lower", {{'a', 'z'}}},
    {"alnum", {{'0', '9'}, {'A', 'Z'}, {'a', 'z'}}},
    {"blank", {{'\t', '\t'}, {' ', ' '}}},
    {"space", {{'\t', '\r'}, {' ', ' '}}},
    {"xdigit", {{'0', '9'}, {'A', 'F'}, {'a', 'f'}}},
    {"cntrl", {{0x00, 0x1F}, {0x7F, 0x7F}}},
    {"print", {{0x20, 0x7E}}},
    {"graph", {{0x21, 0x7E}}},
    {"punct", {{'!', '/'}, {':', '@'}, {'[', '`'}, {'{', '~'}}},
};

static const sign_shape shapes[] = {
    {'.', true, true, {{'\n', '\n'}}},
    {'w', false, true, {{'0', '9'}, {'A', 'Z'}, {'a', 'z'}, {'_', '_'}}},
    {'W', true, false, {{'0', '9'}, {'A', 'Z'}, {'a', 'z'}, {'_', '_'}}},
    {'s', false, false, {{'\t', '\r'}, {' ', ' '}}},
    {'S', true, true, {{'\t', '\r'}, {' ', ' '}}},
    {'d', false, false, {{'0', '9'}}},
    {'D', true, true, {{'0', '9'}}},
};

static void put_range(linematch_set *members, uint32_t first, uint32_t last) {
    for (uint32_t sign = first; sign <= last; sign++) {
        members->words[sign / CORE_BITS_OF_32] |= 1u << (sign % CORE_BITS_OF_32);
    }
}

static void put_ranges(linematch_set *members, const sign_range *ranges) {
    for (size_t place = 0; place < RANGES; place++) {
        if (ranges[place].last != 0) {
            put_range(members, ranges[place].first, ranges[place].last);
        }
    }
}

static void put_both_cases(linematch_set *members) {
    uint32_t letters = (members->words[UPPER_WORD] | members->words[LOWER_WORD]) & LETTER_BITS;
    members->words[UPPER_WORD] |= letters;
    members->words[LOWER_WORD] |= letters;
}

static void turn_round(linematch_set *members) {
    for (size_t place = 0; place < ASCII_WORDS; place++) {
        members->words[place] = ~members->words[place];
    }
}

static uint32_t number_of(const linematch_program *program, const linematch_set *members) {
    uint32_t number = 0;
    while (number < program->set_count && memcmp(&program->sets[number], members, sizeof *members) != 0) {
        number++;
    }
    return number;
}

static bool add_set(linematch_reader *reader, linematch_set *members, bool beyond) {
    linematch_program *program = reader->program;
    uint32_t number;
    if (beyond) {
        members->words[LEAD_WORD] = UINT32_MAX;
        members->words[LAST_LEAD_WORD] = UINT32_MAX;
    }
    number = number_of(program, members);
    if (number == LINEMATCH_SETS) {
        return linematch_refuse(reader, LINEMATCH_TOO_LARGE);
    }
    if (number == program->set_count) {
        program->sets[number] = *members;
        program->set_count++;
    }
    return linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_SET, .value = number}) &&
           (!beyond || linematch_add(reader, (linematch_step){.kind = LINEMATCH_STEP_REST}));
}

bool linematch_named_set(linematch_reader *reader, uint32_t sign) {
    linematch_set members = {0};
    const sign_shape *shape = shapes;
    while ((unsigned char)shape->sign != sign) {
        shape++;
    }
    if (sign == 'd' || sign == 'D') {
        reader->program->digit_escape = true;
    }
    put_ranges(&members, shape->ranges);
    if (shape->others) {
        turn_round(&members);
    }
    linematch_begin_atom(reader);
    return add_set(reader, &members, shape->beyond);
}

static bool opens_name(const linematch_reader *reader) {
    return linematch_look(reader, 0) == '[' && linematch_one_of(linematch_look(reader, 1), ".=:");
}

static bool take_name(linematch_reader *reader, linematch_set *members) {
    core_str_t rest = {reader->text.ptr + reader->place + NAME_OPEN, reader->text.len - reader->place - NAME_OPEN};
    core_str_t name = {0};
    if (linematch_look(reader, 1) != ':' || !core_str_split_once(rest, core_str_from_cstr(":]"), &name, NULL)) {
        return linematch_refuse(reader, LINEMATCH_BAD_SET);
    }
    for (size_t place = 0; place < sizeof classes / sizeof classes[0]; place++) {
        if (core_str_eq(name, core_str_from_cstr(classes[place].name))) {
            put_ranges(members, classes[place].ranges);
            reader->place += name.len + NAME_FRAME;
            return true;
        }
    }
    return linematch_refuse(reader, LINEMATCH_BAD_SET);
}

static bool take_member(linematch_reader *reader, uint32_t *sign) {
    *sign = linematch_look(reader, 0);
    if (*sign == linematch_none || *sign == '\n') {
        return linematch_refuse(reader, LINEMATCH_BAD_SET);
    }
    if (*sign >= LINEMATCH_ASCII_END) {
        return linematch_refuse(reader, LINEMATCH_OUTSIDE_ASCII);
    }
    if (*sign == '\\') {
        reader->program->backslash_in_set = true;
    }
    reader->place++;
    return true;
}

static bool begins_range(const linematch_reader *reader) {
    uint32_t next = linematch_look(reader, 1);
    return linematch_look(reader, 0) == '-' && next != ']' && next != linematch_none;
}

static bool cuts_letters(uint32_t first, uint32_t last) {
    bool has_none = last < 'a' || first > 'z';
    bool has_only = first >= 'a' && last <= 'z';
    bool has_all = first <= 'A' && last > 'z';
    return !has_none && !has_only && !has_all;
}

static bool take_last(linematch_reader *reader, uint32_t first, uint32_t *last) {
    reader->place++;
    if (opens_name(reader)) {
        return linematch_refuse(reader, LINEMATCH_BAD_SET);
    }
    if (!take_member(reader, last)) {
        return false;
    }
    if (*last < first || (reader->options->ignore_case && cuts_letters(first, *last))) {
        return linematch_refuse(reader, LINEMATCH_BAD_SET);
    }
    return true;
}

static bool take_item(linematch_reader *reader, linematch_set *members) {
    uint32_t first = 0;
    uint32_t last = 0;
    if (opens_name(reader)) {
        return take_name(reader, members) && (!begins_range(reader) || linematch_refuse(reader, LINEMATCH_BAD_SET));
    }
    if (!take_member(reader, &first)) {
        return false;
    }
    if (!begins_range(reader)) {
        put_range(members, first, first);
        return true;
    }
    if (!take_last(reader, first, &last)) {
        return false;
    }
    put_range(members, first, last);
    return !begins_range(reader) || linematch_refuse(reader, LINEMATCH_BAD_SET);
}

static bool is_name_alone(const linematch_reader *reader, size_t start) {
    return reader->place - start > 1u && linematch_byte(reader->text, start) == ':' && linematch_byte(reader->text, reader->place - 1u) == ':';
}

static bool take_items(linematch_reader *reader, linematch_set *members) {
    size_t start = reader->place + (linematch_look(reader, 0) == '^' ? 1u : 0u);
    reader->place = start;
    do {
        if (!take_item(reader, members)) {
            return false;
        }
    } while (linematch_look(reader, 0) != ']');
    if (is_name_alone(reader, start)) {
        return linematch_refuse(reader, LINEMATCH_BAD_SET);
    }
    reader->place++;
    return true;
}

bool linematch_bracket(linematch_reader *reader) {
    linematch_set members = {0};
    bool others = linematch_look(reader, 0) == '^';
    linematch_begin_atom(reader);
    if (!take_items(reader, &members)) {
        return false;
    }
    if (reader->options->ignore_case) {
        put_both_cases(&members);
    }
    if (others) {
        turn_round(&members);
    }
    return add_set(reader, &members, others);
}
