#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_RUN_SCREEN_LOOK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { RUN_SCREEN_APPEND_MAX = 60000, RUN_SCREEN_TAIL_BYTES = 4, RUN_SCREEN_WORDS_MAX = 320, RUN_SCREEN_FILES_MAX = 8 };

enum {
    RUN_SCREEN_ISSUES_MAX = 20, RUN_SCREEN_ISSUES_FEW = 12, RUN_SCREEN_EARLIER_MAX = 5,
    RUN_SCREEN_TITLES_BYTES = 1000, RUN_SCREEN_TITLES_FEW = 600, RUN_SCREEN_PATH_MAX = 48, RUN_SCREEN_PIECE_MAX = 100
};

enum { RUN_SCREEN_COMPS = 57, RUN_SCREEN_PROPS = 108, RUN_SCREEN_DATA = 20, RUN_SCREEN_TEXT = 40960 };

typedef struct run_screen_sight {
    const run_view *screen;
    const run_ledger_book *ledger;
    const run_issues_book *issues;
} run_screen_sight;

typedef enum run_screen_said { RUN_SCREEN_SAID_NONE = 0, RUN_SCREEN_SAID_UNIT, RUN_SCREEN_SAID_ROOM } run_screen_said;

typedef struct run_screen_cursor {
    uint64_t run_id;
    uint64_t sent_end;
    uint8_t dirty;
    uint8_t reserved[7];
} run_screen_cursor;

typedef struct run_screen_out {
    char *bytes;
    uint32_t cap;
    uint32_t room;
    uint32_t len;
} run_screen_out;

a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw);

run_screen_said run_screen_append(const run_view *view, run_screen_cursor *cursor, run_screen_out *out);
void run_screen_forget(run_screen_cursor *cursor);

#endif
