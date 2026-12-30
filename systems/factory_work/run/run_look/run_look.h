#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_RUN_LOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_RUN_LOOK_H

#include <stdbool.h>

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { RUN_SCREEN_WORDS_MAX = 320, RUN_SCREEN_FILES_MAX = 8 };

__attribute__((warn_unused_result)) bool run_screen_in_front(const run_screen_sight *sight);
__attribute__((warn_unused_result)) a2ui_view_rc_t run_screen_data(const uiscreens_draw *draw, const run_screen_sight *sight);

#endif
