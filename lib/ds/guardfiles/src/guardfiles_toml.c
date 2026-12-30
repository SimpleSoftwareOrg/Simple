#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/src/guardfiles_internal.h"

typedef struct guardfiles_reader {
    guardfiles_side *side;
    uint32_t at;
    uint32_t key;
} guardfiles_reader;

static char peek(const guardfiles_reader *reader) {
    if (reader->at >= reader->side->size) return '\0';
    return reader->side->bytes[reader->at];
}

static bool eat(guardfiles_reader *reader, char byte) {
    if (peek(reader) != byte) return false;
    reader->at++;
    return true;
}

static void skip_blanks(guardfiles_reader *reader) {
    while (guardfiles_blank(peek(reader))) reader->at++;
}

static void skip_comment(guardfiles_reader *reader) {
    if (peek(reader) != '#') return;
    while (peek(reader) != '\n') reader->at++;
}

static void skip_space(guardfiles_reader *reader) {
    do {
        skip_blanks(reader);
        skip_comment(reader);
    } while (eat(reader, '\n'));
}

static bool skip_line_end(guardfiles_reader *reader) {
    skip_blanks(reader);
    skip_comment(reader);
    return eat(reader, '\n');
}

static void push(guardfiles_reader *reader, guardfiles_kind kind, uint32_t start) {
    guardfiles_side *side = reader->side;
    guardfiles_push(side, (guardfiles_row){.at = start,
                                           .size = reader->at - start,
                                           .key = reader->key,
                                           .table = side->table_count - 1,
                                           .kind = (uint32_t)kind});
}

enum { EMPTY_STRING = sizeof "''" - 1 };

static bool read_string(guardfiles_reader *reader) {
    char quote = peek(reader);
    uint32_t start = reader->at;
    if (quote != '"' && quote != '\'') return false;
    reader->at++;
    while (peek(reader) != quote) {
        if (quote == '"' && peek(reader) == '\\') reader->at++;
        if (peek(reader) == '\n') return false;
        reader->at++;
    }
    reader->at++;
    return reader->at - start != EMPTY_STRING || peek(reader) != quote;
}

static bool read_entries(guardfiles_reader *reader) {
    uint32_t start;
    reader->at++;
    for (skip_space(reader); !eat(reader, ']'); skip_space(reader)) {
        start = reader->at;
        if (!read_string(reader)) return false;
        push(reader, GUARDFILES_ENTRY, start);
        skip_space(reader);
        if (!eat(reader, ',') && peek(reader) != ']') return false;
    }
    return true;
}

static bool step_in_value(guardfiles_reader *reader, uint32_t *depth) {
    char byte = peek(reader);
    if (byte == '\0') return false;
    if (byte == '"' || byte == '\'') return read_string(reader);
    if (byte == '#') {
        skip_comment(reader);
        return true;
    }
    if (byte == '[' || byte == '{') (*depth)++;
    if (byte == ']' || byte == '}') {
        if (*depth == 0) return false;
        (*depth)--;
    }
    reader->at++;
    return true;
}

static bool read_other(guardfiles_reader *reader) {
    uint32_t start = reader->at;
    uint32_t depth = 0;
    while (depth != 0 || (peek(reader) != '\n' && peek(reader) != '#')) {
        if (!step_in_value(reader, &depth)) return false;
    }
    while (reader->at > start && guardfiles_blank(reader->side->bytes[reader->at - 1])) reader->at--;
    push(reader, GUARDFILES_VALUE, start);
    return reader->at != start;
}

static bool read_value(guardfiles_reader *reader) {
    uint32_t start = reader->at;
    uint32_t rows = reader->side->row_count;
    if (peek(reader) == '[' && read_entries(reader)) return true;
    reader->at = start;
    reader->side->row_count = rows;
    return read_other(reader);
}

static void skip_bare(guardfiles_reader *reader, bool dots) {
    while (guardfiles_bare(peek(reader)) || (dots && peek(reader) == '.')) reader->at++;
}

static bool read_key(guardfiles_reader *reader) {
    uint32_t start = reader->at;
    reader->key = start;
    skip_bare(reader, false);
    if (reader->at == start || reader->at - start > GUARDFILES_NAME_BYTES) return false;
    push(reader, GUARDFILES_KEY, start);
    skip_blanks(reader);
    if (!eat(reader, '=')) return false;
    skip_blanks(reader);
    return read_value(reader);
}

static core_str_t table_name(const guardfiles_side *side, uint32_t index) {
    return (core_str_t){side->bytes + side->tables[index].at, side->tables[index].size};
}

static bool may_follow(const guardfiles_side *side, guardfiles_table *table) {
    core_str_t name = {side->bytes + table->at, table->size};
    for (uint32_t index = 0; index < side->table_count; index++) {
        core_str_t earlier = table_name(side, index);
        bool many = side->tables[index].many;
        if (core_str_eq(earlier, name)) {
            if (!many || !table->many) return false;
            table->place++;
        } else if (many && core_str_starts_with(name, earlier) && name.ptr[earlier.len] == '.') {
            return false;
        }
    }
    return true;
}

static bool add_table(guardfiles_side *side, guardfiles_table table) {
    if (side->table_count == GUARDFILES_TABLES || !may_follow(side, &table)) return false;
    side->tables[side->table_count] = table;
    side->table_count++;
    return true;
}

static bool read_header(guardfiles_reader *reader) {
    guardfiles_table table = {.at = 0};
    reader->at++;
    table.many = eat(reader, '[');
    table.at = reader->at;
    skip_bare(reader, true);
    table.size = reader->at - table.at;
    if (table.size == 0 || table.size > GUARDFILES_NAME_BYTES) return false;
    if (!eat(reader, ']') || (table.many && !eat(reader, ']'))) return false;
    if (!add_table(reader->side, table)) return false;
    reader->key = reader->at;
    if (table.many) push(reader, GUARDFILES_KEY, reader->at);
    return true;
}

void guardfiles_read_toml(guardfiles_side *side) {
    guardfiles_reader reader = {.side = side};
    side->tables[0] = (guardfiles_table){.at = 0};
    side->table_count = 1;
    for (skip_space(&reader); !side->broken && reader.at < side->size; skip_space(&reader)) {
        bool good = peek(&reader) == '[' ? read_header(&reader) : read_key(&reader);
        if (!good || !skip_line_end(&reader)) side->broken = true;
    }
}

static core_str_t key_of(guardfiles_item item) {
    uint32_t end = item.row->key;
    while (guardfiles_bare(item.side->bytes[end])) end++;
    return (core_str_t){item.side->bytes + item.row->key, end - item.row->key};
}

static int32_t place_order(uint32_t left, uint32_t right) {
    return (left > right) - (left < right);
}

static int32_t key_order(guardfiles_item left, guardfiles_item right) {
    if (left.side == right.side && left.row->key == right.row->key) return 0;
    return guardfiles_text_order(key_of(left), key_of(right));
}

int32_t guardfiles_toml_order(guardfiles_item left, guardfiles_item right) {
    int32_t order = guardfiles_text_order(table_name(left.side, left.row->table), table_name(right.side, right.row->table));
    if (order == 0) order = place_order(left.side->tables[left.row->table].place, right.side->tables[right.row->table].place);
    if (order == 0) order = key_order(left, right);
    if (order == 0) order = place_order(left.row->kind, right.row->kind);
    return order == 0 ? guardfiles_text_order(guardfiles_text_of(left), guardfiles_text_of(right)) : order;
}

guardfiles_answer guardfiles_toml_single(const guardfiles_rule *rule, guardfiles_item item, bool added) {
    guardfiles_direction direction = guardfiles_direction_of(rule->keys, table_name(item.side, item.row->table), key_of(item));
    if (direction == GUARDFILES_FREE) return GUARDFILES_EQUAL;
    if (direction == GUARDFILES_NO_DIRECTION || item.row->kind == GUARDFILES_VALUE) return GUARDFILES_NOT_KNOWN;
    if (item.row->kind == GUARDFILES_KEY) return GUARDFILES_EQUAL;
    return added == (direction == GUARDFILES_OPEN) ? GUARDFILES_LOOSER : GUARDFILES_STRICTER;
}
