#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_PAGE_H

#include <stdint.h>

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

typedef enum run_screen_live {
    RUN_SCREEN_FIXED = 0,
    RUN_SCREEN_LIVE_PAGE,
    RUN_SCREEN_LIVE_LISTS,
    RUN_SCREEN_LIVE_RUN,
    RUN_SCREEN_LIVE_BODY,
    RUN_SCREEN_LIVE_PATCH,
    RUN_SCREEN_LIVE_PARTS,
    RUN_SCREEN_LIVE_LOG,
    RUN_SCREEN_LIVE_START,
    RUN_SCREEN_LIVE_TONE
} run_screen_live;

a2ui_view_rc_t run_screen_put_live(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live);

#endif
