#ifndef LIB_VIEW_SCREENBLOCK_TESTS_DRAWN_KIT_H
#define LIB_VIEW_SCREENBLOCK_TESTS_DRAWN_KIT_H

#include <stdint.h>

#include "lib/view/screenblock/screenblock_drawn.h"

enum { DRAWN_LOANS = 1, DRAWN_FEES = 2, DRAWN_JOINED = 3 };
enum { DRAWN_KEY_ID = 1, DRAWN_KEY_TITLE = 2, DRAWN_KEY_FEE = 3, DRAWN_KEY_READER = 4 };
enum { DRAWN_SHELVES = 1, DRAWN_MONEY = 2, DRAWN_READERS = 3, DRAWN_KEYS = 4 };

extern const rows_table drawn_kit_loans;
extern const rows_table drawn_kit_joined;

typedef struct drawn_kit {
    screenblock_row row;
    screenblock_drawn drawn;
    face_source sources[4];
    screenblock_read_need reads[3];
    screenblock_need classes[SCREENBLOCK_CLASSES];
    screenblock_rights rights;
} drawn_kit;

__attribute__((warn_unused_result)) drawn_kit *drawn_kit_begin(void);
__attribute__((warn_unused_result)) screendoc *drawn_kit_document(uint64_t first, uint64_t second);
__attribute__((warn_unused_result)) screenblock_need drawn_kit_area(uint16_t area, uint8_t level);
__attribute__((warn_unused_result)) screenblock_need drawn_kit_two(uint8_t rule, screenblock_term first, screenblock_term second);

#endif
