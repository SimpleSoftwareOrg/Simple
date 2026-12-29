#ifndef LIB_VIEW_PAGEBLOCKS_SRC_PAGEBLOCKS_INTERNAL_H
#define LIB_VIEW_PAGEBLOCKS_SRC_PAGEBLOCKS_INTERNAL_H

#include "lib/view/pageblocks/pageblocks.h"

enum { PAGEBLOCKS_HANDED_LONG = 255 };

typedef enum { PAGEBLOCKS_CLOSED = 0, PAGEBLOCKS_WAITING, PAGEBLOCKS_ASKED, PAGEBLOCKS_OVER } pageblocks_phase;

typedef enum { PAGEBLOCKS_TIME_SAME = 0, PAGEBLOCKS_TIME_CHANGED, PAGEBLOCKS_TIME_OVER } pageblocks_time;

void pageblocks_own_ask(pageblocks *look, const pageblocks_ask *ask);
__attribute__((warn_unused_result)) bool pageblocks_own_plan(pageblocks *look);
__attribute__((warn_unused_result)) pageblocks_time pageblocks_moment_take(pageblocks *look, bool planned);
__attribute__((warn_unused_result)) bool pageblocks_own_change(pageblocks *look);
__attribute__((warn_unused_result)) bool pageblocks_record(pageblocks *look, const pageblocks_source *source);

__attribute__((warn_unused_result)) bool pageblocks_viewing(const pageblocks *look);
__attribute__((warn_unused_result)) bool pageblocks_class_open(const pageblocks *look, uint32_t class);
__attribute__((warn_unused_result)) bool pageblocks_may(const pageblocks *look, const pageblocks_bound *bound, uint32_t place);

__attribute__((warn_unused_result)) const pageblocks_part *pageblocks_part_of(const pageblocks_block *block);
void pageblocks_form_block(pageblocks *look, uint32_t index);
__attribute__((warn_unused_result)) uint32_t pageblocks_classes_shown(const pageblocks_bound *bound, uint32_t place);

__attribute__((warn_unused_result)) bool pageblocks_link_open(pageblocks *look, const rows_field *column);
__attribute__((warn_unused_result)) core_str_t pageblocks_link_led(void *context, core_str_t link);
__attribute__((warn_unused_result)) uint64_t pageblocks_link_plain(pageblocks *look, const pageblocks_bound *bound, const screendoc *doc);

__attribute__((warn_unused_result)) core_str_t pageblocks_after(const pageblocks *look, uint32_t index);
void pageblocks_after_plan(pageblocks *look);
__attribute__((warn_unused_result)) bool pageblocks_make_plan(pageblocks *look);
void pageblocks_place(const pageblocks *look, blockpage_page *page);

__attribute__((warn_unused_result)) const pageblocks_bound *pageblocks_bound_of(const pageblocks *look, uint32_t index);
__attribute__((warn_unused_result)) bool pageblocks_value_of(const pageblocks *look, uint32_t block, const char *parameter, core_str_t *value);
__attribute__((warn_unused_result)) bool pageblocks_ask_text(const pageblocks *look, uint32_t index, core_buf_t *out);
__attribute__((warn_unused_result)) bool pageblocks_handed(const pageblocks *look, uint32_t index, uint8_t *state);
void pageblocks_hand_on(pageblocks *look, uint32_t index, const rows_data *data, uint64_t kept);

void pageblocks_read_one(pageblocks *look);
__attribute__((warn_unused_result)) bool pageblocks_put_rows(pageblocks *look, uint32_t index, const rows_data *data, uint64_t kept);
__attribute__((warn_unused_result)) core_str_t pageblocks_whole_clean(pageblocks *look, core_str_t text, pageblocks_slot *slot);
void pageblocks_keep_raw(pageblocks *look, uint32_t index, const rows_data *data);
void pageblocks_join(pageblocks *look, uint32_t block);

__attribute__((warn_unused_result)) bool pageblocks_write_block(pageblocks *look, uint32_t index);
__attribute__((warn_unused_result)) bool pageblocks_page_open(pageblocks *look);
__attribute__((warn_unused_result)) pageblocks_turn pageblocks_close(pageblocks *look, core_buf_t *lines);

#endif
