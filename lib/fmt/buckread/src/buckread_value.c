#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "lib/fmt/buckread/src/buckread_internal.h"

enum { GLOB_PATTERNS, GLOB_LEFT_OUT, GLOB_WORDS };

static bool add_item(buckread_reader *reader, const buckread_item *item) {
    if (reader->answer.items == reader->memory->item_room) {
        return buckread_refuse_full(reader);
    }
    reader->memory->items[reader->answer.items] = *item;
    reader->answer.items++;
    return true;
}

static bool read_strings(buckread_reader *reader, buckread_sort sort, uint32_t glob) {
    if (!buckread_open(reader, '[')) {
        return false;
    }
    for (uint32_t index = 0; buckread_goes_on(reader, ']', index); index++) {
        buckread_item item = {.sort = sort, .glob = glob};
        if (!buckread_string(reader, &item.text) || !add_item(reader, &item)) {
            return false;
        }
    }
    return reader->answer.code == BUCKREAD_READ;
}

static bool read_left_out(buckread_reader *reader, uint32_t glob) {
    core_str_t word;
    uint32_t line;
    line = buckread_line(reader);
    if (!buckread_word(reader, &word)) {
        return false;
    }
    if (!buckread_is(word, "exclude")) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
    }
    return buckread_expect(reader, '=') && read_strings(reader, BUCKREAD_LEFT_OUT, glob);
}

static bool read_glob(buckread_reader *reader) {
    uint32_t glob;
    reader->globs++;
    glob = reader->globs;
    if (!buckread_open(reader, '(') || !read_strings(reader, BUCKREAD_PATTERN, glob)) {
        return false;
    }
    if (buckread_goes_on(reader, ')', GLOB_LEFT_OUT) && read_left_out(reader, glob) && buckread_goes_on(reader, ')', GLOB_WORDS)) {
        return buckread_refuse_here(reader);
    }
    return reader->answer.code == BUCKREAD_READ;
}

const buckread_named *buckread_named_list(const buckread_reader *reader, core_str_t name) {
    for (uint32_t index = 0; index < reader->names; index++) {
        if (core_str_eq(reader->memory->names[index].name, name)) {
            return &reader->memory->names[index];
        }
    }
    return NULL;
}

static bool copy_named(buckread_reader *reader, const buckread_named *named) {
    for (uint32_t index = 0; index < named->item_count; index++) {
        buckread_item item = reader->memory->items[named->first_item + index];
        if (!add_item(reader, &item)) {
            return false;
        }
    }
    return true;
}

static bool read_part(buckread_reader *reader) {
    const buckread_named *named;
    core_str_t word;
    uint32_t line;
    if (buckread_sign(reader) == '[') {
        return read_strings(reader, BUCKREAD_TEXT, 0);
    }
    line = reader->line;
    if (!buckread_word(reader, &word)) {
        return false;
    }
    if (buckread_is(word, "glob")) {
        return read_glob(reader);
    }
    named = buckread_named_list(reader, word);
    return named != NULL ? copy_named(reader, named) : buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
}

bool buckread_list(buckread_reader *reader) {
    if (!read_part(reader)) {
        return false;
    }
    while (buckread_sign(reader) == '+') {
        buckread_take(reader);
        if (!read_part(reader)) {
            return false;
        }
    }
    return true;
}

static bool add_digit(uint64_t *number, char byte) {
    uint64_t digit;
    if (!buckread_is_digit(byte)) {
        return false;
    }
    digit = (uint8_t)byte - (uint64_t)'0';
    if (*number > (UINT64_MAX - digit) / CORE_DECIMAL_BASE) {
        return false;
    }
    *number = *number * CORE_DECIMAL_BASE + digit;
    return true;
}

static bool read_number(buckread_reader *reader) {
    core_str_t word = buckread_here(reader);
    buckread_item item = {.sort = BUCKREAD_NUMBER};
    bool whole = word.len == 1u || word.ptr[0] != '0';
    for (size_t place = 0; whole && place < word.len; place++) {
        whole = add_digit(&item.number, word.ptr[place]);
    }
    if (!whole) {
        return buckread_refuse_here(reader);
    }
    reader->cur += word.len;
    return add_item(reader, &item);
}

static bool read_one_string(buckread_reader *reader) {
    buckread_item item = {.sort = BUCKREAD_TEXT};
    return buckread_string(reader, &item.text) && add_item(reader, &item);
}

bool buckread_value(buckread_reader *reader, bool *list) {
    char sign = buckread_sign(reader);
    core_str_t word = buckread_here(reader);
    bool truth = buckread_is(word, "True");
    *list = false;
    if (sign == '"') {
        return read_one_string(reader);
    }
    if (buckread_is_digit(sign)) {
        return read_number(reader);
    }
    if (truth || buckread_is(word, "False")) {
        buckread_item item = {.sort = BUCKREAD_TRUTH, .number = truth ? 1u : 0u};
        reader->cur += word.len;
        return add_item(reader, &item);
    }
    *list = true;
    return buckread_list(reader);
}
