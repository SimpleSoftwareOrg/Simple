#ifndef LIB_VIEW_SCREENMERGE_TESTS_MERGE_KIT_H
#define LIB_VIEW_SCREENMERGE_TESTS_MERGE_KIT_H

#include "lib/view/screenmerge/screenmerge.h"

enum { MERGE_KIT_ROWS = 40, MERGE_KIT_PAGE_AREA = 100 };

typedef struct merge_kit_try {
    const char *compiled;
    const char *club;
    uint16_t without;
    uint16_t most;
    uint8_t reads;
    bool nobody;
} merge_kit_try;

bool merge_kit_lay(const merge_kit_try *how);
bool merge_kit_menu(const merge_kit_try *how);
const screenmerge_page *merge_kit_page(void);
const char *merge_kit_names(void);
const char *merge_kit_left_out(void);
const char *merge_kit_menu_names(void);
const char *merge_kit_value(uint8_t block, uint8_t value);

#endif
