#ifndef LIB_RT_EVHOST_TESTS_MANY_H
#define LIB_RT_EVHOST_TESTS_MANY_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    MANY_GATE = 0,
    MANY_LEFT = 1,
    MANY_MIDDLE = 2,
    MANY_RIGHT = 3,
    MANY_SYSTEMS = 4,
    MANY_NOTES = 100,
    MANY_RIGHT_NOTES_BEFORE = 40,
    MANY_HISTORY_NOTES = MANY_NOTES - MANY_RIGHT_NOTES_BEFORE,
    MANY_ROUTES_BEFORE = 2 * MANY_NOTES + MANY_RIGHT_NOTES_BEFORE,
    MANY_ROUTES = 3 * MANY_NOTES,
    MANY_GATE_NOTE = EV_SCOPE_KINDS,
    MANY_HALL_NOTE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS
};

typedef struct many_note {
    uint64_t value;
} many_note;

typedef struct many_tally {
    uint32_t taken[MANY_NOTES];
} many_tally;

__attribute__((warn_unused_result)) const ev_application *many_routes_before_application(void);
__attribute__((warn_unused_result)) const ev_application *many_routes_application(void);
__attribute__((warn_unused_result)) const many_tally *many_routes_tally(uint16_t system);
void many_routes_reset(void);

#endif
