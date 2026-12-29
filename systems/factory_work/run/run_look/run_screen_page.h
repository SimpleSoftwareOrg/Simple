#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_RUN_SCREEN_PAGE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_RUN_SCREEN_PAGE_H

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_parts/run_parts.h"
#include "systems/factory_work/run/run_say/run_say.h"

__attribute__((warn_unused_result)) a2ui_view_rc_t run_screen_put_live(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live);
__attribute__((warn_unused_result)) a2ui_view_rc_t run_screen_put_again(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live);

#endif
