#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buckread/src/buckread_internal.h"

static buckread_field field_of(core_str_t name) {
    static const char *const fields[] = {"srcs", "headers", "deps", "exported_deps"};
    buckread_field field = BUCKREAD_SRCS;
    while (field != BUCKREAD_OTHER && !buckread_is(name, fields[field])) {
        field++;
    }
    return field;
}

static const buckread_argument *argument_named(const buckread_reader *reader, uint32_t first, core_str_t name) {
    for (uint32_t index = first; index < reader->answer.arguments; index++) {
        if (core_str_eq(reader->memory->arguments[index].name, name)) {
            return &reader->memory->arguments[index];
        }
    }
    return NULL;
}

static bool make_labels(buckread_reader *reader, const buckread_argument *row) {
    if (row->field != BUCKREAD_DEPS && row->field != BUCKREAD_EXPORTED_DEPS) {
        return true;
    }
    for (uint32_t index = 0; index < row->item_count; index++) {
        buckread_item *item = &reader->memory->items[row->first_item + index];
        if (item->sort != BUCKREAD_TEXT || !buckread_label(item->text, reader->package, item)) {
            return buckread_refuse(reader, BUCKREAD_BAD_LABEL, item->text, row->line);
        }
    }
    return true;
}

static bool read_items(buckread_reader *reader, buckread_argument *row) {
    core_str_t word;
    uint32_t line;
    line = buckread_line(reader);
    word = buckread_here(reader);
    row->first_item = reader->answer.items;
    if (!buckread_value(reader, &row->list)) {
        return false;
    }
    row->item_count = reader->answer.items - row->first_item;
    if (row->field != BUCKREAD_OTHER && !row->list) {
        return buckread_refuse(reader, BUCKREAD_NOT_OURS, word, line);
    }
    return make_labels(reader, row);
}

static bool read_argument(buckread_reader *reader, uint32_t first) {
    buckread_argument row = {.field = BUCKREAD_OTHER};
    row.line = buckread_line(reader);
    if (!buckread_word(reader, &row.name)) {
        return false;
    }
    if (argument_named(reader, first, row.name) != NULL) {
        return buckread_refuse(reader, BUCKREAD_TWICE, row.name, row.line);
    }
    row.field = field_of(row.name);
    if (!buckread_expect(reader, '=') || !read_items(reader, &row)) {
        return false;
    }
    if (reader->answer.arguments == reader->memory->argument_room) {
        return buckread_refuse_full(reader);
    }
    reader->memory->arguments[reader->answer.arguments] = row;
    reader->answer.arguments++;
    return true;
}

static bool read_arguments(buckread_reader *reader, uint32_t first) {
    if (!buckread_open(reader, '(')) {
        return false;
    }
    for (uint32_t index = 0; buckread_goes_on(reader, ')', index); index++) {
        if (!read_argument(reader, first)) {
            return false;
        }
    }
    return reader->answer.code == BUCKREAD_READ;
}

static core_str_t name_of(const buckread_reader *reader, uint32_t first) {
    const buckread_argument *row = argument_named(reader, first, core_str_from_cstr("name"));
    if (row == NULL || row->list || reader->memory->items[row->first_item].sort != BUCKREAD_TEXT) {
        return (core_str_t){NULL, 0};
    }
    return reader->memory->items[row->first_item].text;
}

static bool name_is_taken(const buckread_reader *reader, core_str_t name) {
    for (uint32_t index = 0; index < reader->answer.targets; index++) {
        if (core_str_eq(reader->memory->targets[index].name, name)) {
            return true;
        }
    }
    return false;
}

bool buckread_target_row(buckread_reader *reader, buckread_kind kind, core_str_t word, uint32_t line) {
    buckread_target row = {.kind = kind, .line = line, .first_argument = reader->answer.arguments};
    if (reader->answer.targets == reader->memory->target_room || reader->answer.targets == BUCKREAD_TARGETS) {
        return buckread_refuse_full(reader);
    }
    if (!read_arguments(reader, row.first_argument)) {
        return false;
    }
    row.argument_count = reader->answer.arguments - row.first_argument;
    row.name = name_of(reader, row.first_argument);
    if (row.name.len == 0u) {
        return buckread_refuse(reader, BUCKREAD_NO_NAME, word, line);
    }
    if (name_is_taken(reader, row.name)) {
        return buckread_refuse(reader, BUCKREAD_TWICE, row.name, line);
    }
    reader->memory->targets[reader->answer.targets] = row;
    reader->answer.targets++;
    return true;
}

const buckread_argument *buckread_find(const buckread_memory *memory, const buckread_target *target, buckread_field field) {
    for (uint32_t index = 0; index < target->argument_count; index++) {
        const buckread_argument *argument = &memory->arguments[target->first_argument + index];
        if (argument->field == field) {
            return argument;
        }
    }
    return NULL;
}
