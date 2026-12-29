#ifndef LIB_VIEW_SCREENMERGE_SCREENMERGE_H
#define LIB_VIEW_SCREENMERGE_SCREENMERGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/screenblock/screenblock.h"
#include "lib/view/screensheet/screensheet.h"

enum { SCREENMERGE_BLOCKS = 12, SCREENMERGE_VALUES = 8, SCREENMERGE_READS = 12 };

typedef struct screenmerge_asker {
    const void *person;
    bool (*sees)(const void *person, const screenblock_need *need);
} screenmerge_asker;

typedef struct screenmerge_value {
    const screenblock_setting *setting;
    core_str_t text;
} screenmerge_value;

typedef struct screenmerge_block {
    const screenblock_row *row;
    screensheet_name name;
    uint8_t copy;
    uint8_t width;
    uint8_t value_count;
    uint8_t reserved[5];
    screenmerge_value values[SCREENMERGE_VALUES];
} screenmerge_block;

typedef struct screenmerge_page {
    core_str_t title;
    uint8_t count;
    uint8_t reads;
    uint8_t left_out_count;
    uint8_t club_unreadable;
    uint8_t reserved[4];
    screenmerge_block blocks[SCREENMERGE_BLOCKS];
    screensheet_name left_out[SCREENSHEET_NAMES];
} screenmerge_page;

typedef struct screenmerge_menu {
    screensheet_name names[SCREENSHEET_NAMES];
    uint8_t count;
    uint8_t reserved[7];
} screenmerge_menu;

typedef struct screenmerge_input {
    const screenblock_table *table;
    const screenblock_page *page;
    core_str_t club_sheet;
    size_t sheet_max;
    screenmerge_asker asker;
} screenmerge_input;

typedef struct screenmerge_room {
    screensheet compiled;
    screensheet club;
    screensheet_laid laid;
} screenmerge_room;

__attribute__((warn_unused_result)) bool screenmerge_lay(screenmerge_page *page, const screenmerge_input *input, screenmerge_room *room);
__attribute__((warn_unused_result)) bool screenmerge_names(screenmerge_menu *menu, const screenmerge_input *input, screenmerge_room *room);

#endif
