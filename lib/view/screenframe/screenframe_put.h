#ifndef LIB_VIEW_SCREENFRAME_SCREENFRAME_PUT_H
#define LIB_VIEW_SCREENFRAME_SCREENFRAME_PUT_H

#include "lib/view/screenframe/screenframe.h"

void frame_put(core_buf_t *out, const char *pattern, core_str_t name);
void frame_answers(core_buf_t *out);
void frame_put_string(core_buf_t *out, core_str_t text);
void frame_put_value(core_buf_t *out, const json_value_t *value);
void frame_name(core_buf_t *out, core_str_t name);
__attribute__((warn_unused_result)) core_str_t frame_key(const json_value_t *part, const char *key);
__attribute__((warn_unused_result)) bool frame_text_stands(const json_value_t *part);

__attribute__((warn_unused_result)) screenframe_state frame_state(const screenframe_source *source);
__attribute__((warn_unused_result)) bool frame_all_denied(const screenframe_page *page);
__attribute__((warn_unused_result)) bool frame_source_words(core_buf_t *words, const screenframe_page *page, uint32_t index);
__attribute__((warn_unused_result)) uint32_t frame_list_of(const screendoc *doc, const json_value_t *part);
void frame_more_words(core_buf_t *words, const screenframe_source *source, uint32_t shown, bool next);
void frame_place_words(core_buf_t *words, const screenframe_source *source, uint32_t shown);
__attribute__((warn_unused_result)) uint32_t frame_picture_cost(const screendoc *doc);
__attribute__((warn_unused_result)) bool frame_has_pictures(const json_value_t *row);
void frame_row(core_buf_t *out, const json_value_t *row, bool pictures);
__attribute__((warn_unused_result)) uint8_t frame_wanted(const screendoc_source *source, const screenframe_source *rows);

#endif
