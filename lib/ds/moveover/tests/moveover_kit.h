#ifndef LIB_DS_MOVEOVER_TESTS_MOVEOVER_KIT_H
#define LIB_DS_MOVEOVER_TESTS_MOVEOVER_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moveover/moveover.h"

typedef struct moveover_kit_figures {
    uint32_t compared;
    uint32_t differed;
    uint32_t explained;
} moveover_kit_figures;

typedef struct moveover_kit_span {
    moveover_part part;
    uint32_t first;
    uint32_t last;
    uint32_t compared;
} moveover_kit_span;

moveover_fact moveover_kit_told(moveover_part part, uint32_t day, moveover_kit_figures figures);
moveover_rc moveover_kit_day(moveover *book, moveover_part part, uint32_t day, moveover_kit_figures figures);
void moveover_kit_days(ctest_t *test, moveover *book, moveover_kit_span span);
moveover_fact moveover_kit_wish(moveover_part part, uint32_t today);
moveover_rc moveover_kit_move(moveover *book, moveover_part part, uint32_t today);
moveover_rc moveover_kit_back(moveover *book, moveover_part part);
void moveover_kit_all(ctest_t *test, moveover *book);
void moveover_kit_refused(ctest_t *test, moveover *book, moveover_fact fact, moveover_rc wanted);
void moveover_kit_writes(ctest_t *test, const moveover *book, moveover_part part, moveover_pen wanted);

#endif
