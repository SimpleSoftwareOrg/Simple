#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/usage/list/usage_list.h"
#include "tools/lake/usage/record/usage_record.h"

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

static bool in_order(const usage_list_kinds *kinds, const usage_source *before, const usage_source *source) {
    uint32_t rank_before = kinds->kinds[before->kind].rank;
    uint32_t rank = kinds->kinds[source->kind].rank;
    if (rank != rank_before) return rank > rank_before;
    if (source->changed_us != before->changed_us) return source->changed_us > before->changed_us;
    return order_of_paths(before->path, source->path) <= 0;
}

const usage_source *usage_list_find(const usage_list *list, core_str_t path) {
    uint32_t bucket = slotindex_of_bytes((const unsigned char *)path.ptr, (uint32_t)path.len);
    uint32_t slot = slotindex_first(list->index, bucket);
    while (slot != SLOTINDEX_NONE) {
        if (core_str_eq(list->sources[slot].path, path)) return &list->sources[slot];
        slot = slotindex_next(list->index, slot);
    }
    return NULL;
}

void usage_list_start(usage_list *list) {
    list->count = 0;
    list->line = 0;
    memset(list->index, 0, sizeof *list->index);
}

usage_list_rc usage_list_add(usage_list *list, core_str_t line, const usage_list_kinds *kinds) {
    usage_source *source;
    if (list->count >= list->capacity || list->count >= SLOTINDEX_SLOTS) return USAGE_LIST_FULL;
    source = &list->sources[list->count];
    if (!take_source(line, kinds, source)) return USAGE_LIST_MALFORMED;
    if (list->count > 0 && !in_order(kinds, source - 1, source)) return USAGE_LIST_UNSORTED;
    if (usage_list_find(list, source->path) != NULL) return USAGE_LIST_REPEATED;
    slotindex_add(list->index, slotindex_of_bytes((const unsigned char *)source->path.ptr, (uint32_t)source->path.len),
                  list->count);
    list->count++;
    return USAGE_LIST_OK;
}

usage_list_rc usage_list_read(usage_list *list, core_str_t text, const usage_list_kinds *kinds) {
    static const core_str_t end = {"\n", 1};
    usage_list_rc result = USAGE_LIST_OK;
    usage_list_start(list);
    while (result == USAGE_LIST_OK && text.len > 0) {
        core_str_t line;
        core_str_t rest;
        bool whole = core_str_split_once(text, end, &line, &rest);
        list->line++;
        result = whole ? usage_list_add(list, line, kinds) : USAGE_LIST_MALFORMED;
        text = rest;
    }
    if (result != USAGE_LIST_OK) list->count = 0;
    return result;
}

static void put_name(core_buf_t *line, core_str_t name) {
    core_buf_put_str(line, name.len == 0 ? core_str_from_cstr("-") : name);
    core_buf_put_char(line, '\t');
}

static void put_number(core_buf_t *line, uint64_t number) {
    core_buf_put_u64(line, number);
    core_buf_put_char(line, '\t');
}

void usage_source_write(const usage_source *source, const usage_list_kinds *kinds, core_buf_t *line) {
    put_name(line, core_str_from_cstr(kinds->kinds[source->kind].word));
    put_name(line, source->account);
    put_name(line, source->model);
    put_number(line, source->inode);
    put_number(line, source->size);
    put_number(line, (uint64_t)source->changed_us);
    core_buf_put_str(line, source->path);
}
