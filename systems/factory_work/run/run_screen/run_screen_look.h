#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_look/run_look.h"
#include "systems/factory_work/run/run_screen/run_screen.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { RUN_SCREEN_COMPS = 152, RUN_SCREEN_PROPS = 294, RUN_SCREEN_DATA = 33, RUN_SCREEN_TEXT = 40960 };

enum { RUN_SCREEN_SAID_NONE = VIEWLOG_SAID_NONE, RUN_SCREEN_SAID_UNIT = VIEWLOG_SAID_UNIT, RUN_SCREEN_SAID_ROOM = VIEWLOG_SAID_ROOM };

typedef viewlog_said run_screen_said;
typedef viewlog_cursor run_screen_cursor;
typedef viewlog_out run_screen_out;

void run_screen_say_first(core_buf_t *into, core_str_t stored);
__attribute__((warn_unused_result)) a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw);

__attribute__((warn_unused_result)) run_screen_said run_screen_append(const run_view *view, run_screen_cursor *cursor, run_screen_out *out);
void run_screen_forget(run_screen_cursor *cursor);

#endif
