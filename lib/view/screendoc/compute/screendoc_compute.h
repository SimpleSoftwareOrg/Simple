#ifndef LIB_VIEW_SCREENDOC_COMPUTE_SCREENDOC_COMPUTE_H
#define LIB_VIEW_SCREENDOC_COMPUTE_SCREENDOC_COMPUTE_H

#include "lib/view/screendoc/judge/screendoc_judge.h"

typedef struct screendoc_bound {
    size_t bytes;
    size_t breaks;
    size_t copied;
} screendoc_bound;

__attribute__((warn_unused_result)) uint32_t screendoc_type(const screendoc_column *column);
__attribute__((warn_unused_result)) bool screendoc_compute_room(screendoc *doc, core_arena_t *arena);
__attribute__((warn_unused_result)) bool screendoc_compute_begin(screendoc_judge *judge, core_arena_t *arena);
void screendoc_day(const screendoc_spot *spot, const json_value_t *given);
void screendoc_shown_when(const screendoc_spot *spot, const json_value_t *given);
void screendoc_chosen(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given);
void screendoc_words(const screendoc_spot *spot, const json_value_t *given);
__attribute__((warn_unused_result)) core_str_t screendoc_value_words(const json_value_t *row, core_str_t path);
__attribute__((warn_unused_result)) screendoc_bound screendoc_call_bound(const screendoc *doc, const json_value_t *call, const json_value_t *row);
__attribute__((warn_unused_result)) screendoc_bound screendoc_inline_bound(const screendoc *doc, core_str_t expression, const json_value_t *row);
__attribute__((warn_unused_result)) bool screendoc_hidden(const screendoc *doc, const json_value_t *given, const json_value_t *row);

#endif
