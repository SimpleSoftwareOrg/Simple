#ifndef LIB_VIEW_PAGEBLOCKS_SRC_PAGEBLOCKS_INTERNAL_H
#define LIB_VIEW_PAGEBLOCKS_SRC_PAGEBLOCKS_INTERNAL_H

#include "lib/view/pageblocks/pageblocks.h"

enum { PAGEBLOCKS_HANDED_LONG = 255 };

typedef enum { PAGEBLOCKS_CLOSED = 0, PAGEBLOCKS_WAITING, PAGEBLOCKS_ASKED, PAGEBLOCKS_OVER } pageblocks_phase;

typedef enum { PAGEBLOCKS_TIME_SAME = 0, PAGEBLOCKS_TIME_CHANGED, PAGEBLOCKS_TIME_OVER } pageblocks_time;

void pageblocks_own_ask(pageblocks *look, const pageblocks_ask *ask);
bool pageblocks_own_plan(pageblocks *look);
pageblocks_time pageblocks_moment_take(pageblocks *look, bool planned);
bool pageblocks_own_change(pageblocks *look);
bool pageblocks_record(pageblocks *look, const pageblocks_source *source);

bool pageblocks_viewing(const pageblocks *look);
bool pageblocks_class_open(const pageblocks *look, uint32_t class);
bool pageblocks_may(const pageblocks *look, const pageblocks_bound *bound, uint32_t place);

const pageblocks_part *pageblocks_part_of(const pageblocks_block *block);
void pageblocks_form_block(pageblocks *look, uint32_t index);
uint32_t pageblocks_classes_shown(const pageblocks_bound *bound, uint32_t place);

bool pageblocks_link_open(pageblocks *look, const rows_field *column);
core_str_t pageblocks_link_led(void *context, core_str_t link);
uint64_t pageblocks_link_plain(pageblocks *look, const pageblocks_bound *bound, const screendoc *doc);

core_str_t pageblocks_after(const pageblocks *look, uint32_t index);
void pageblocks_after_plan(pageblocks *look);
bool pageblocks_make_plan(pageblocks *look);
void pageblocks_place(const pageblocks *look, blockpage_page *page);

const pageblocks_bound *pageblocks_bound_of(const pageblocks *look, uint32_t index);
bool pageblocks_value_of(const pageblocks *look, uint32_t block, const char *parameter, core_str_t *value);
bool pageblocks_ask_text(const pageblocks *look, uint32_t index, core_buf_t *out);
bool pageblocks_handed(const pageblocks *look, uint32_t index, uint8_t *state);
void pageblocks_hand_on(pageblocks *look, uint32_t index, const rows_data *data, uint64_t kept);

void pageblocks_read_one(pageblocks *look);
bool pageblocks_put_rows(pageblocks *look, uint32_t index, const rows_data *data, uint64_t kept);
core_str_t pageblocks_whole_clean(pageblocks *look, core_str_t text, pageblocks_slot *slot);
void pageblocks_keep_raw(pageblocks *look, uint32_t index, const rows_data *data);
void pageblocks_join(pageblocks *look, uint32_t block);

bool pageblocks_write_block(pageblocks *look, uint32_t index);
bool pageblocks_page_open(pageblocks *look);
pageblocks_turn pageblocks_close(pageblocks *look, core_buf_t *lines);

#endif
