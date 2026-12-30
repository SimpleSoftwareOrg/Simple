#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buckread/src/buckread_internal.h"

static buckread_kind kind_of(core_str_t word) {
    static const char *const kinds[] = {"c_library", "c_test", "c_fuzz", "c_embed", "c_binary"};
    buckread_kind kind = BUCKREAD_LIBRARY;
    while (kind != BUCKREAD_KINDS && !buckread_is(word, kinds[kind])) {
        kind++;
    }
    return kind;
}

static bool load_kind(buckread_reader *reader) {
    core_str_t word;
    buckread_kind kind;
    uint32_t line;
    line = buckread_line(reader);
    if (!buckread_string(reader, &word)) {
        return false;
    }
    kind = kind_of(word);
    if (kind == BUCKREAD_KINDS) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
    }
    reader->loaded |= 1u << kind;
    return true;
}

static bool read_load(buckread_reader *reader) {
    core_str_t file;
    uint32_t line;
    if (!buckread_open(reader, '(')) {
        return false;
    }
    line = buckread_line(reader);
    if (!buckread_string(reader, &file)) {
        return false;
    }
    if (!buckread_is(file, "@gate//rules:c.bzl")) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, file, line);
    }
    while (buckread_goes_on(reader, ')', 1)) {
        if (!load_kind(reader)) {
            return false;
        }
    }
    return reader->answer.code == BUCKREAD_READ;
}

static bool read_named(buckread_reader *reader, core_str_t word, uint32_t line) {
    uint32_t first = reader->answer.items;
    if (buckread_sign(reader) != '=' || buckread_is(word, "glob") || buckread_is(word, "True") || buckread_is(word, "False")) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
    }
    buckread_take(reader);
    if (buckread_named_list(reader, word) != NULL) {
        return buckread_refuse(reader, BUCKREAD_TWICE, word, line);
    }
    if (reader->names == reader->memory->name_room) {
        return buckread_refuse_full(reader);
    }
    if (!buckread_list(reader)) {
        return false;
    }
    reader->memory->names[reader->names] = (buckread_named){.name = word, .first_item = first, .item_count = reader->answer.items - first};
    reader->names++;
    return true;
}

static bool read_known(buckread_reader *reader, core_str_t word, uint32_t line) {
    buckread_kind kind = kind_of(word);
    if (buckread_is(word, "load")) {
        return read_load(reader);
    }
    if (kind == BUCKREAD_KINDS) {
        return read_named(reader, word, line);
    }
    if ((reader->loaded >> kind & 1u) == 0u) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
    }
    return buckread_target_row(reader, kind, word, line);
}

static bool read_statement(buckread_reader *reader) {
    uint32_t line = reader->line;
    core_str_t word;
    if (!buckread_word(reader, &word) || !read_known(reader, word, line)) {
        return false;
    }
    return buckread_sign(reader) == '\n' || reader->cur == reader->stop || buckread_refuse_here(reader);
}

static void read_all(buckread_reader *reader) {
    bool more = true;
    while (more) {
        size_t start = reader->cur;
        char sign = buckread_sign(reader);
        if (reader->cur == reader->stop) {
            more = false;
        } else if (sign == '\n') {
            buckread_take(reader);
        } else if (reader->cur != start) {
            more = buckread_refuse_here(reader);
        } else {
            more = read_statement(reader);
        }
    }
}

buckread_answer buckread_read(core_str_t text, core_str_t package, const buckread_memory *memory) {
    buckread_reader reader = {.bytes = text.ptr, .stop = text.len, .package = package, .memory = memory, .line = 1};
    if (text.len > BUCKREAD_BYTES) {
        return (buckread_answer){.code = BUCKREAD_TOO_LARGE};
    }
    read_all(&reader);
    return reader.answer;
}
