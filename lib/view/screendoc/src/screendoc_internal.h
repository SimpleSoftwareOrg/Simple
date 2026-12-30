#ifndef LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H
#define LIB_VIEW_SCREENDOC_SRC_SCREENDOC_INTERNAL_H

#include "lib/view/screendoc/chart/screendoc_chart.h"
#include "lib/view/screendoc/compute/screendoc_compute.h"
#include "lib/view/screendoc/screendoc.h"

void screendoc_about(screendoc_judge *judge, const json_value_t *root);
void screendoc_source_judge(screendoc_judge *judge, screendoc_source *source);
void screendoc_argument_judge(screendoc_judge *judge, screendoc_where where, const screendoc_argument *argument, const json_value_t *given);

__attribute__((warn_unused_result)) const screendoc_kind *screendoc_kind_of(const json_value_t *part);
void screendoc_buttons(screendoc_judge *judge);
__attribute__((warn_unused_result)) const screendoc_press *screendoc_press_named(const screendoc_rules *rules, core_str_t name);
void screendoc_crowd(screendoc_judge *judge);
void screendoc_with(screendoc_judge *judge);
void screendoc_parts(screendoc_judge *judge, const json_value_t *list);
__attribute__((warn_unused_result)) bool screendoc_forms(screendoc *doc, core_arena_t *arena);
void screendoc_place(const screendoc_spot *spot, const json_value_t *given, const screendoc_column *under);
void screendoc_setting_judge(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given);
void screendoc_verbatim(const screendoc_spot *spot);
void screendoc_press_judge(const screendoc_spot *spot, const json_value_t *given);
__attribute__((warn_unused_result)) bool screendoc_field_of(const json_value_t *given, core_str_t *name);
__attribute__((warn_unused_result)) const json_value_t *screendoc_field_input(const screendoc *doc, core_str_t name);
void screendoc_field_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_fault_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_written_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_at_once_named(const screendoc_spot *spot, const screendoc_press *press);
__attribute__((warn_unused_result)) const screendoc_press *screendoc_at_once_of(const screendoc_judge *judge, const screendoc_part *button);
void screendoc_at_once_judge(screendoc_judge *judge, uint32_t place, const screendoc_press *press);
void screendoc_takes_judge(const screendoc_spot *spot, const screendoc_press *press, const json_value_t *context);
void screendoc_press_busy(const screendoc_spot *spot);
void screendoc_checks_judge(const screendoc_spot *spot, const json_value_t *given);

enum { SCREENDOC_NO_SOURCE = 255 };

void screendoc_walk_begin(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) const screendoc_stop *screendoc_walk_next(screendoc *doc);

typedef struct screendoc_size {
    size_t bytes;
    size_t lines;
    size_t letters;
    size_t width;
    size_t copied;
} screendoc_size;

enum { SCREENDOC_LINE_LETTERS = 40 };

__attribute__((warn_unused_result)) screendoc_size screendoc_words_size(const screendoc *doc, const json_value_t *words, const screendoc_stop *stop);

#endif
