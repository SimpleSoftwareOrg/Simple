#ifndef APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_WAIT_H
#define APPS_CLUB_CLUBD_PRESS_ENDS_PRESS_ENDS_WAIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press_ends/press_ends_desk.h"
#include "lib/drv/pageserve/pageserve.h"

enum { PRESS_ENDS_WAIT_MS = 70, PRESS_ENDS_WAITERS = 3 };

typedef struct press_ends_kept {
    pageserve_ask ask;
    uint64_t until_ms;
    char address[PAGESERVE_AT_BYTES];
    char from[PAGESERVE_AT_BYTES];
    char holds[PAGESERVE_HOLDS_BYTES];
    char was[PAGESERVE_WAS_BYTES];
    char email[EDGETOKEN_EMAIL_BYTES];
} press_ends_kept;

typedef struct press_ends_room {
    press_ends_kept places[PAGESERVE_CONNECTIONS];
} press_ends_room;

__attribute__((warn_unused_result)) bool press_ends_keep(press_ends_kept *kept, const pageserve_ask *ask);
__attribute__((warn_unused_result)) bool press_ends_wait(press_ends_room *room, uint32_t place, const press_ends_desk *desk, const pageserve_ask *ask);
__attribute__((warn_unused_result)) bool press_ends_still_waits(press_ends_kept *kept, const press_ends_desk *desk);
void press_ends_let_go(press_ends_kept *kept);

#endif
