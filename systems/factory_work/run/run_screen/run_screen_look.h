#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_screen/run_screen.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { RUN_SCREEN_WORDS_MAX = 320, RUN_SCREEN_FILES_MAX = 8 };

enum {
    RUN_SCREEN_ISSUES_MAX = 20, RUN_SCREEN_ISSUES_FEW = 12, RUN_SCREEN_EARLIER_MAX = 5,
    RUN_SCREEN_TITLES_BYTES = 1000, RUN_SCREEN_TITLES_FEW = 600, RUN_SCREEN_PATH_MAX = 48
};

enum { RUN_SCREEN_COMPS = 76, RUN_SCREEN_PROPS = 142, RUN_SCREEN_DATA = 22, RUN_SCREEN_TEXT = 40960 };

typedef struct run_screen_sight {
    const run_view *screen;
    const run_ledger_book *ledger;
    const run_issues_book *issues;
} run_screen_sight;

enum { RUN_SCREEN_SAID_NONE = VIEWLOG_SAID_NONE, RUN_SCREEN_SAID_UNIT = VIEWLOG_SAID_UNIT, RUN_SCREEN_SAID_ROOM = VIEWLOG_SAID_ROOM };

typedef viewlog_said run_screen_said;
typedef viewlog_cursor run_screen_cursor;
typedef viewlog_out run_screen_out;

a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw);

run_screen_said run_screen_append(const run_view *view, run_screen_cursor *cursor, run_screen_out *out);
void run_screen_forget(run_screen_cursor *cursor);

#endif
