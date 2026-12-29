#ifndef LIB_VIEW_SCREENSHEET_SCREENSHEET_H
#define LIB_VIEW_SCREENSHEET_SCREENSHEET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenblock/screenblock.h"
#include "lib/view/screenline/screenline.h"

enum { SCREENSHEET_BLOCKS = 12, SCREENSHEET_NAMES = 40, SCREENSHEET_SETS = 32, SCREENSHEET_SIZES = 40 };
enum { SCREENSHEET_TEXT_MOST = 4096 };
enum { SCREENSHEET_FULL = 1, SCREENSHEET_HALF = 2, SCREENSHEET_THIRD = 3 };
enum {
    SCREENSHEET_WAY_USUAL = 0,
    SCREENSHEET_WAY_CLOSE,
    SCREENSHEET_WAY_STANDARD,
    SCREENSHEET_WAY_ONLY_STANDARD,
    SCREENSHEET_WAY_ONLY_UNDO,
    SCREENSHEET_WAY_NONE
};

typedef struct screensheet_name {
    char text[SCREENLINE_NAME_MAX];
} screensheet_name;

typedef struct screensheet_set {
    screensheet_name block;
    screensheet_name key;
    char value[SCREENLINE_VALUE_MAX];
} screensheet_set;

typedef struct screensheet_size {
    screensheet_name block;
    uint8_t width;
    uint8_t reserved[7];
} screensheet_size;

typedef struct screensheet {
    char title[SCREENLINE_TITLE_BYTES];
    uint8_t title_bytes;
    uint8_t has_order;
    uint8_t order_count;
    uint8_t closed_count;
    uint8_t added_count;
    uint8_t set_count;
    uint8_t size_count;
    uint8_t kept_over;
    uint16_t kept_bytes;
    uint8_t reserved[6];
    core_buf_t kept;
    screensheet_name order[SCREENSHEET_NAMES];
    screensheet_name closed[SCREENSHEET_NAMES];
    screensheet_name added[SCREENSHEET_BLOCKS];
    screensheet_set sets[SCREENSHEET_SETS];
    screensheet_size sizes[SCREENSHEET_SIZES];
} screensheet;

typedef struct screensheet_shown {
    screensheet_name names[SCREENSHEET_NAMES];
    uint8_t is_new[SCREENSHEET_NAMES];
    uint8_t count;
    uint8_t over;
    uint8_t reserved[6];
} screensheet_shown;

typedef struct screensheet_laid {
    screensheet_shown base;
    screensheet_shown shown;
} screensheet_laid;

typedef struct screensheet_stand {
    const screenblock_table *blocks;
    const screenblock_page *page;
    const screensheet *club;
    const screensheet *own;
    uint8_t whose;
    uint8_t is_list;
    uint8_t reserved[6];
} screensheet_stand;

typedef struct screensheet_asked {
    const screenblock_table *blocks;
    const screenblock_page *page;
    const screensheet *club;
    const screenline_limits *limits;
    const core_str_t *before;
    core_str_t present;
    size_t sheet_max;
} screensheet_asked;

typedef struct screensheet_fault {
    const screenblock_row *row;
    const screenblock_setting *setting;
    core_str_t name;
    core_str_t key;
    uint16_t reason;
    uint16_t most;
    uint8_t way;
    uint8_t reserved[3];
} screensheet_fault;

typedef struct screensheet_old {
    screensheet_name order[SCREENSHEET_NAMES];
    screensheet_name added[SCREENSHEET_BLOCKS];
    uint8_t has_order;
    uint8_t order_count;
    uint8_t added_count;
    uint8_t reserved[5];
} screensheet_old;

typedef struct screensheet_room {
    screensheet sheet;
    screensheet_old old;
    screensheet_laid laid;
    screensheet_fault fault;
} screensheet_room;

_Static_assert(sizeof(screensheet) == sizeof(core_buf_t) + 6664, "screensheet size");
_Static_assert(sizeof(screensheet_shown) == 1008, "screensheet_shown size");

__attribute__((warn_unused_result)) bool screensheet_read(screensheet *sheet, core_str_t text, size_t sheet_max);
__attribute__((warn_unused_result)) bool screensheet_write(const screensheet *sheet, size_t sheet_max, core_buf_t *text);
void screensheet_lay(const screensheet_stand *stand, screensheet_laid *laid);
__attribute__((warn_unused_result)) bool screensheet_apply(const screensheet_asked *asked, core_str_t instruction, screensheet_room *room, core_buf_t *text);
__attribute__((warn_unused_result)) bool screensheet_says(const screensheet_fault *fault, core_buf_t *text);
__attribute__((warn_unused_result)) const screenblock_row *screensheet_row_of(const screenblock_table *blocks, core_str_t name);
__attribute__((warn_unused_result)) const screenblock_setting *screensheet_setting_of(const screenblock_row *row, core_str_t key);
__attribute__((warn_unused_result)) bool screensheet_value_fits(const screenblock_setting *setting, core_str_t value);
__attribute__((warn_unused_result)) core_str_t screensheet_name_text(const screensheet_name *name);
__attribute__((warn_unused_result)) core_str_t screensheet_value_text(const screensheet_set *set);

#endif
