#ifndef LIB_VIEW_PAGEDIFF_SRC_PAGEDIFF_INTERNAL_H
#define LIB_VIEW_PAGEDIFF_SRC_PAGEDIFF_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/mockup/mockup_places.h"
#include "lib/view/pagediff/pagediff.h"

typedef struct pagediff_cursor {
    uint32_t lists[PAGEDIFF_LISTS_MOST];
    uint32_t rows[PAGEDIFF_LISTS_MOST];
    uint32_t count;
    uint32_t depth;
    bool started;
    uint8_t reserved[3];
} pagediff_cursor;

typedef struct pagediff_pair {
    pagediff_room *room;
    core_str_t key;
    uint32_t parts[2];
    uint32_t values[2];
} pagediff_pair;

__attribute__((warn_unused_result)) core_str_t pagediff_text_of(const char *words);
__attribute__((warn_unused_result)) bool pagediff_is(core_str_t text, const char *other);
void pagediff_mark(pagediff_side *side, pagediff_state state);
__attribute__((warn_unused_result)) bool pagediff_fail(pagediff_side *side, pagediff_state state);
__attribute__((warn_unused_result)) int32_t pagediff_order(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) core_str_t pagediff_keep(pagediff_side *side, core_str_t text);
__attribute__((warn_unused_result)) uint32_t pagediff_add(pagediff_side *side, jpull_kind_t kind, core_str_t text);
void pagediff_put(pagediff_side *side, uint32_t object, uint32_t value);
void pagediff_drop(pagediff_side *side, uint32_t object, uint32_t value);
__attribute__((warn_unused_result)) bool pagediff_index_of(core_str_t text, uint32_t *out);
__attribute__((warn_unused_result)) uint32_t pagediff_child(pagediff_side *side, uint32_t place, core_str_t name);
__attribute__((warn_unused_result)) uint32_t pagediff_parse(pagediff_room *room, pagediff_side *side, core_str_t line);

__attribute__((warn_unused_result)) uint32_t pagediff_find(pagediff_side *side, uint32_t base, core_str_t path);
__attribute__((warn_unused_result)) bool pagediff_set(pagediff_side *side, core_str_t path, uint32_t value);

void pagediff_load(pagediff_room *room, pagediff_side *side, core_str_t page);

__attribute__((warn_unused_result)) uint32_t pagediff_component(core_str_t name);
__attribute__((warn_unused_result)) mockup_kind pagediff_kind(uint32_t row, core_str_t key);
__attribute__((warn_unused_result)) mockup_kind pagediff_inner(uint32_t row, core_str_t key, core_str_t member);
__attribute__((warn_unused_result)) pagediff_sort pagediff_sort_of(uint32_t row, core_str_t key);

void pagediff_link(pagediff_side *side);
void pagediff_cursor_of(const pagediff_side *side, uint32_t part, pagediff_cursor *cursor);
__attribute__((warn_unused_result)) bool pagediff_next_row(pagediff_side *side, pagediff_cursor *cursor);
__attribute__((warn_unused_result)) uint32_t pagediff_base(const pagediff_side *side, const pagediff_cursor *cursor);
void pagediff_match(pagediff_side *agreed, pagediff_side *finished);

__attribute__((warn_unused_result)) core_str_t pagediff_shown(const pagediff_side *side, uint32_t value);
__attribute__((warn_unused_result)) core_str_t pagediff_fill_in(const pagediff_pair *pair, uint32_t index, uint32_t base);
__attribute__((warn_unused_result)) bool pagediff_same(const pagediff_pair *pair);

void pagediff_put_text(pagediff_fill *fill, core_str_t pattern);

#endif
