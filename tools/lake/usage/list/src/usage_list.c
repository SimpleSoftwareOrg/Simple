#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/usage/list/usage_list.h"
#include "tools/lake/usage/record/usage_record.h"

typedef struct list_reader {
    usage_list *list;
    const usage_list_kinds *kinds;
} list_reader;

static bool printable(core_str_t text, unsigned char last) {
    size_t index;
    for (index = 0; index < text.len; index++) {
        unsigned char character = (unsigned char)text.ptr[index];
        if (character < 0x20u || character == 0x7fu || character > last) return false;
    }
    return true;
}

static bool take_field(core_str_t *rest, core_str_t *field) {
    static const core_str_t tab = {"\t", 1};
    core_str_t line = *rest;
    return core_str_split_once(line, tab, field, rest) && field->len > 0;
}

static bool take_name(core_str_t *rest, size_t most, core_str_t *name) {
    static const core_str_t none = {"-", 1};
    if (!take_field(rest, name) || name->len > most || !printable(*name, 0x7eu)) return false;
    if (core_str_eq(*name, none)) *name = (core_str_t){NULL, 0};
    return true;
}

static bool take_number(core_str_t *rest, uint64_t most, uint64_t *number) {
    core_str_t field;
    if (!take_field(rest, &field) || (field.len > 1 && field.ptr[0] == '0')) return false;
    return core_parse_u64(field, number) && *number <= most;
}

static bool take_kind(core_str_t *rest, const usage_list_kinds *kinds, uint32_t *kind) {
    core_str_t field;
    if (!take_field(rest, &field)) return false;
    for (*kind = 0; *kind < kinds->count; ++*kind) {
        if (core_str_eq(field, core_str_from_cstr(kinds->kinds[*kind].word))) return true;
    }
    return false;
}

static bool take_source(core_str_t line, const usage_list_kinds *kinds, usage_source *source) {
    uint64_t changed = 0;
    if (!take_kind(&line, kinds, &source->kind)) return false;
    if (!take_name(&line, USAGE_ACCOUNT_BYTES, &source->account)) return false;
    if (!take_name(&line, USAGE_TEXT_BYTES, &source->model)) return false;
    if (!take_number(&line, UINT64_MAX, &source->inode) || !take_number(&line, UINT64_MAX, &source->size)) return false;
    if (!take_number(&line, INT64_MAX, &changed)) return false;
    source->changed_us = (int64_t)changed;
    source->path = line;
    return line.len > 0 && line.len <= USAGE_SOURCE_PATH_BYTES && printable(line, UINT8_MAX);
}

static int order_of_paths(core_str_t first, core_str_t second) {
    size_t shorter = first.len < second.len ? first.len : second.len;
    int order = memcmp(first.ptr, second.ptr, shorter);
    if (order != 0) return order;
    return (first.len > second.len) - (first.len < second.len);
}

static bool in_order(const list_reader *reader, const usage_source *before, const usage_source *source) {
    uint32_t rank_before = reader->kinds->kinds[before->kind].rank;
    uint32_t rank = reader->kinds->kinds[source->kind].rank;
    if (rank != rank_before) return rank > rank_before;
    if (source->changed_us != before->changed_us) return source->changed_us > before->changed_us;
    return order_of_paths(before->path, source->path) <= 0;
}

static bool add_path(usage_list *list, core_str_t path) {
    uint32_t bucket = slotindex_of_bytes((const unsigned char *)path.ptr, (uint32_t)path.len);
    uint32_t slot = slotindex_first(list->index, bucket);
    while (slot != SLOTINDEX_NONE) {
        if (core_str_eq(list->sources[slot].path, path)) return false;
        slot = slotindex_next(list->index, slot);
    }
    slotindex_add(list->index, bucket, list->count);
    return true;
}

static usage_list_rc add_line(const list_reader *reader, core_str_t line) {
    usage_list *list = reader->list;
    usage_source *source;
    if (list->count >= list->capacity || list->count >= SLOTINDEX_SLOTS) return USAGE_LIST_FULL;
    source = &list->sources[list->count];
    if (!take_source(line, reader->kinds, source)) return USAGE_LIST_MALFORMED;
    if (list->count > 0 && !in_order(reader, source - 1, source)) return USAGE_LIST_UNSORTED;
    if (!add_path(list, source->path)) return USAGE_LIST_REPEATED;
    list->count++;
    return USAGE_LIST_OK;
}

static usage_list_rc add_lines(const list_reader *reader, core_str_t text) {
    static const core_str_t end = {"\n", 1};
    usage_list_rc result = USAGE_LIST_OK;
    while (result == USAGE_LIST_OK && text.len > 0) {
        core_str_t line;
        core_str_t rest;
        bool whole = core_str_split_once(text, end, &line, &rest);
        reader->list->line++;
        result = whole ? add_line(reader, line) : USAGE_LIST_MALFORMED;
        text = rest;
    }
    return result;
}

usage_list_rc usage_list_read(usage_list *list, core_str_t text, const usage_list_kinds *kinds) {
    list_reader reader = {list, kinds};
    usage_list_rc result;
    list->count = 0;
    list->line = 0;
    memset(list->index, 0, sizeof *list->index);
    result = add_lines(&reader, text);
    if (result != USAGE_LIST_OK) list->count = 0;
    return result;
}
