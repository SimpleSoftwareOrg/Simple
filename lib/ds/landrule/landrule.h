#ifndef LIB_DS_LANDRULE_LANDRULE_H
#define LIB_DS_LANDRULE_LANDRULE_H

#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { LANDRULE_BATCH = 4, LANDRULE_BUILDS = 3, LANDRULE_REPAIRS = LANDLINE_REPAIR_STACK, LANDRULE_VOID_S = 3600 };

typedef enum { LANDRULE_NOTHING = 0, LANDRULE_START, LANDRULE_VOID } landrule_step;

typedef struct landrule_build {
    uint64_t digest;
    landrule_step step;
    uint32_t depth;
    uint32_t number;
} landrule_build;

typedef enum {
    LANDRULE_LANDS = 0,
    LANDRULE_LANDING_OPEN,
    LANDRULE_NO_BUILD,
    LANDRULE_BUILD_RUNS,
    LANDRULE_BUILD_FAILED,
    LANDRULE_RED_OPEN,
    LANDRULE_REDS_UNNAMED,
    LANDRULE_CHECKS_DIFFER,
    LANDRULE_MAIN_RED,
    LANDRULE_BEFORE_RED
} landrule_reason;

typedef struct landrule_landing {
    uint32_t depth;
    landrule_reason reason;
} landrule_landing;

__attribute__((warn_unused_result)) landrule_build landrule_next_build(const landline *line, uint32_t now_s);
__attribute__((warn_unused_result)) landrule_landing landrule_may_land(const landline *line);

#endif
