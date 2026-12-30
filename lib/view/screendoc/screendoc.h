#ifndef LIB_VIEW_SCREENDOC_SCREENDOC_H
#define LIB_VIEW_SCREENDOC_SCREENDOC_H

#include "lib/view/screendoc/judge/screendoc_judge.h"

__attribute__((warn_unused_result)) bool screendoc_rules_sound(const screendoc_rules *rules);
__attribute__((warn_unused_result)) bool screendoc_text_stands(const json_value_t *part);
__attribute__((warn_unused_result)) core_str_t screendoc_link_of(const json_value_t *action);
__attribute__((warn_unused_result)) bool screendoc_check(screendoc *doc, const screendoc_input *input, core_buf_t *reasons);
__attribute__((warn_unused_result)) bool screendoc_again(screendoc *doc, const screendoc *checked, core_arena_t *arena);
__attribute__((warn_unused_result)) size_t screendoc_drawn(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) size_t screendoc_stored(screendoc *doc, const screendoc_feed *feed);
extern const char screendoc_answers[];
extern const char screendoc_form[];
__attribute__((warn_unused_result)) size_t screendoc_computed(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) size_t screendoc_spoken(screendoc *doc, const screendoc_feed *feed);
__attribute__((warn_unused_result)) core_str_t screendoc_form_named(const screendoc *doc, core_str_t name);
void screendoc_found(screendoc *doc, const screendoc_feed *feed, core_str_t read, uint64_t found[SCREENDOC_SOURCES_MAX]);

#endif
