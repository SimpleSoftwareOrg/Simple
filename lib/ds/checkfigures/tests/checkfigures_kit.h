#ifndef LIB_DS_CHECKFIGURES_TESTS_CHECKFIGURES_KIT_H
#define LIB_DS_CHECKFIGURES_TESTS_CHECKFIGURES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum {
    CHECKFIGURES_KIT_ROWS = CHECKFIGURES_ROWS_MOST + 1,
    CHECKFIGURES_KIT_CHECK = 77,
    CHECKFIGURES_KIT_CORNER = 5,
    CHECKFIGURES_KIT_VERSION = 900
};

__attribute__((warn_unused_result)) checkfigures_row *checkfigures_kit_begin(uint32_t capacity);
__attribute__((warn_unused_result)) checkfigures_totals checkfigures_kit_month(void);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_kit_put(const checkfigures_totals *totals);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_kit_put_check(uint64_t check, uint32_t corner);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_kit_miss(void);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_kit_back(void);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_kit_leave(uint64_t check);
__attribute__((warn_unused_result)) checkfigures_row checkfigures_kit_row(uint64_t check, uint32_t corner);
__attribute__((warn_unused_result)) checkfigures_row checkfigures_kit_look(void);
void checkfigures_kit_remember(void);
__attribute__((warn_unused_result)) bool checkfigures_kit_unchanged(void);
__attribute__((warn_unused_result)) bool checkfigures_kit_outside_untouched(void);

#endif
