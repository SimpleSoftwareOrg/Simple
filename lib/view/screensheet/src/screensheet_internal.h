#ifndef LIB_VIEW_SCREENSHEET_SRC_SCREENSHEET_INTERNAL_H
#define LIB_VIEW_SCREENSHEET_SRC_SCREENSHEET_INTERNAL_H

#include "lib/view/screensheet/screensheet.h"

typedef struct screensheet_work {
    const screensheet_asked *asked;
    const screenline *line;
    screensheet_room *room;
    uint16_t strain;
    uint8_t stood;
    uint8_t reserved[5];
} screensheet_work;

typedef enum screensheet_line {
    SCREENSHEET_TITLE_LINE = 0,
    SCREENSHEET_ORDER_LINE,
    SCREENSHEET_CLOSED_LINE,
    SCREENSHEET_ADDED_LINE,
    SCREENSHEET_SET_LINE,
    SCREENSHEET_SIZE_LINE,
    SCREENSHEET_UNKNOWN_LINE
} screensheet_line;

__attribute__((warn_unused_result)) core_str_t screensheet_line_word(screensheet_line line);
__attribute__((warn_unused_result)) screensheet_line screensheet_line_kind(core_str_t line, core_str_t *rest);
__attribute__((warn_unused_result)) core_str_t screensheet_width_word(uint8_t width);
__attribute__((warn_unused_result)) core_str_t screensheet_text(const char *bytes, size_t room);
__attribute__((warn_unused_result)) bool screensheet_normal(const screensheet *sheet);
__attribute__((warn_unused_result)) int8_t screensheet_compare(core_str_t first, core_str_t second);
__attribute__((warn_unused_result)) uint8_t screensheet_width_of(core_str_t word);
__attribute__((warn_unused_result)) bool screensheet_free_page(const screenblock_page *page, const screensheet *club);
void screensheet_put_text(char *into, size_t room, core_str_t word);
__attribute__((warn_unused_result)) uint8_t screensheet_find(const screensheet_name *names, uint8_t count, core_str_t name);
__attribute__((warn_unused_result)) bool screensheet_insert(screensheet_name *names, uint8_t *count, uint8_t place, core_str_t name);
__attribute__((warn_unused_result)) bool screensheet_insert_sorted(screensheet_name *names, uint8_t *count, uint8_t most, core_str_t name);
__attribute__((warn_unused_result)) bool screensheet_drop_name(screensheet_name *names, uint8_t *count, core_str_t name);
__attribute__((warn_unused_result)) uint8_t screensheet_behind(const screensheet_name *names, uint8_t index, const screensheet_name *into, uint8_t count);
__attribute__((warn_unused_result)) bool screensheet_open(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_run(screensheet_work *work, core_buf_t *text);
__attribute__((warn_unused_result)) uint8_t screensheet_way_out(screensheet_work *work, uint16_t reason, core_buf_t *text);
void screensheet_remember(screensheet_work *work);
void screensheet_write_order(screensheet_work *work);
void screensheet_leave_new(screensheet_work *work);
void screensheet_leave_missing(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_most(const screenblock_page *page);
__attribute__((warn_unused_result)) uint16_t screensheet_refuse_count(screensheet_work *work, uint16_t reason, uint16_t most);
__attribute__((warn_unused_result)) uint16_t screensheet_move(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_add(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_close(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_change_set(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_change_size(screensheet_work *work);
__attribute__((warn_unused_result)) uint16_t screensheet_change_title(screensheet_work *work);

#endif
