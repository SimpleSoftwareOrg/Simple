#ifndef LIB_VIEW_SCREENFRAME_SRC_SCREENFRAME_WORK_H
#define LIB_VIEW_SCREENFRAME_SRC_SCREENFRAME_WORK_H

#include "lib/view/screenframe/screenframe.h"
#include "lib/view/screenframe/screenframe_put.h"

typedef struct frame_work {
    const screenframe_page *page;
    core_buf_t *out;
    core_arena_t *arena;
    const json_value_t *data;
    core_buf_t words;
    screendoc_feed feed;
    uint32_t missing;
    uint32_t pictures;
    bool failed;
    uint8_t reserved[7];
} frame_work;

void frame_begin_words(frame_work *work, const char *pattern, core_str_t name);
__attribute__((warn_unused_result)) core_str_t frame_words(frame_work *work, const char *pattern, core_str_t name);

__attribute__((warn_unused_result)) bool frame_asks_may(const screendoc *doc, core_str_t source);
__attribute__((warn_unused_result)) bool frame_nothing(const screenframe_page *page);
__attribute__((warn_unused_result)) bool frame_says_denied(const screenframe_page *page, uint32_t index);
__attribute__((warn_unused_result)) bool frame_says_failed(const screenframe_page *page, uint32_t index);
__attribute__((warn_unused_result)) bool frame_alerts_unsure(const screenframe_page *page);
__attribute__((warn_unused_result)) uint32_t frame_alerts_missing(frame_work *work);

void frame_data(frame_work *work);
__attribute__((warn_unused_result)) bool frame_list_more(const frame_work *work, uint32_t index);
__attribute__((warn_unused_result)) bool frame_list_next(const frame_work *work, uint32_t index);
__attribute__((warn_unused_result)) bool frame_list_head(const frame_work *work, uint32_t index);
void frame_list_words(frame_work *work);
void frame_list_part(frame_work *work, const screendoc_part *part, uint32_t index);

__attribute__((warn_unused_result)) bool frame_notes_sound(const screenframe_page *page);
void frame_notes_words(frame_work *work);
void frame_notes_ids(frame_work *work);
void frame_notes_parts(frame_work *work);
__attribute__((warn_unused_result)) bool frame_head_sound(const screenframe_page *page);
void frame_head_words(frame_work *work);
void frame_head_parts(frame_work *work);
void frame_links_parts(frame_work *work);
void frame_parts(frame_work *work);

#endif
