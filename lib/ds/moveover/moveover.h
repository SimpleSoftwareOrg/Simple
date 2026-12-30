#ifndef LIB_DS_MOVEOVER_MOVEOVER_H
#define LIB_DS_MOVEOVER_MOVEOVER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

enum { MOVEOVER_PARTS = 4, MOVEOVER_QUIET_DAYS = 7, MOVEOVER_LANDING_CASES = 100 };
enum { MOVEOVER_DAY_MOST = 65535, MOVEOVER_TEXT_BYTES = 128 };

typedef enum {
    MOVEOVER_NO_PART = 0,
    MOVEOVER_RUNS,
    MOVEOVER_TICKETS,
    MOVEOVER_LANDING,
    MOVEOVER_CODE
} moveover_part;

typedef enum { MOVEOVER_NO_FACT = 0, MOVEOVER_DAY, MOVEOVER_MOVED, MOVEOVER_WENT_BACK } moveover_kind;

typedef struct moveover_fact {
    moveover_kind kind;
    moveover_part part;
    uint32_t day;
    uint32_t compared;
    uint32_t differed;
    uint32_t explained;
} moveover_fact;

typedef enum { MOVEOVER_OLD_WAY = 0, MOVEOVER_NEW_WAY, MOVEOVER_NOBODY } moveover_who;

typedef struct moveover_row {
    uint64_t compared;
    uint32_t newest_day;
    uint32_t quiet_days;
    uint32_t number;
    moveover_who who;
} moveover_row;

typedef struct moveover {
    moveover_row rows[MOVEOVER_PARTS];
} moveover;

_Static_assert(sizeof(moveover) == 96, "a state is 96 bytes without a gap");

typedef enum {
    MOVEOVER_APPLIED = 0,
    MOVEOVER_UNKNOWN_FACT,
    MOVEOVER_UNKNOWN_PART,
    MOVEOVER_NO_SUCH_DAY,
    MOVEOVER_NO_SUCH_COUNT,
    MOVEOVER_DAY_TWICE,
    MOVEOVER_DAY_PAST,
    MOVEOVER_HAS_MOVED,
    MOVEOVER_PART_BEFORE,
    MOVEOVER_TOO_FEW_DAYS,
    MOVEOVER_TOO_FEW_CASES,
    MOVEOVER_HAS_NOT_MOVED
} moveover_rc;

typedef struct moveover_view {
    uint64_t compared;
    moveover_part part;
    moveover_part waits_for;
    uint32_t quiet_days;
    uint32_t quiet_days_wanted;
    uint32_t compared_wanted;
    bool moved;
    bool may_move;
} moveover_view;

typedef struct moveover_pen {
    moveover_who who;
    uint32_t number;
} moveover_pen;

__attribute__((warn_unused_result)) moveover_rc moveover_apply(moveover *book, const moveover_fact *fact);
__attribute__((warn_unused_result)) moveover_view moveover_look(const moveover *book, moveover_part part, uint32_t today);
__attribute__((warn_unused_result)) moveover_pen moveover_writer(const moveover *book, moveover_part part);
__attribute__((warn_unused_result)) bool moveover_may_write(const moveover *book, moveover_part part, const moveover_pen *pen);
void moveover_put(core_buf_t *into, const moveover_view *view);

#endif
