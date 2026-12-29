#ifndef LIB_VIEW_SCREENSHEET_TESTS_SHEET_KIT_H
#define LIB_VIEW_SCREENSHEET_TESTS_SHEET_KIT_H

#include "lib/view/screensheet/screensheet.h"

enum { SHEET_KIT_TEXT = 8192 };

typedef struct sheet_kit_page {
    const char *compiled;
    const char *club;
    const char *own;
    const char *without;
} sheet_kit_page;

typedef struct sheet_kit_try {
    const char *compiled;
    const char *club;
    const char *without;
    const char *present;
    const char *before;
    const char *instruction;
    size_t sheet_max;
    uint16_t most;
    bool is_own_page;
    size_t kept_room;
} sheet_kit_try;

__attribute__((warn_unused_result)) const char *sheet_kit_shown(const sheet_kit_page *page);
__attribute__((warn_unused_result)) uint16_t sheet_kit_apply(const sheet_kit_try *how);
__attribute__((warn_unused_result)) const char *sheet_kit_block(size_t index);
__attribute__((warn_unused_result)) const char *sheet_kit_out(void);
__attribute__((warn_unused_result)) const char *sheet_kit_sentence(void);
__attribute__((warn_unused_result)) const screensheet_room *sheet_kit_room(void);

#endif
