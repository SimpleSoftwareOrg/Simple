#include <stdio.h>
#include <string.h>

#include "apps/factory/loop/read/loopread.h"
#include "apps/factory/loop/read/looprules.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { ROOM = 16384 };

static char room[ROOM];
static core_buf_t text;
static run_ledger_row row = {.run_id = 7, .issue = 12, .phase = RUN_PHASE_FAILED, .stage = RUN_STAGE_BRIEF};
static const run_tools_row_view shown = {.row = &row};
static loopread_view view;

static looprules_kind ending_of(uint8_t reason) {
    row.reason = reason;
    (void)core_buf_init(&text, room, sizeof room);
    run_tools_say_run(&text, &shown);
    loopread_run(core_buf_str(&text), &view);
    return looprules_ending(&view);
}

static void t_an_issue_that_cannot_be_used_is_put_aside(ctest_t *test) {
    static const uint8_t reasons[] = {RUN_BRIEF_WHY_ISSUE, RUN_BRIEF_WHY_NO_DONE, RUN_BRIEF_WHY_RULES, RUN_BRIEF_WHY_OUTSIDER, RUN_BRIEF_WHY_PULL};
    for (size_t index = 0; index < sizeof reasons; index++) CHECK_EQ_I64(test, ending_of(reasons[index]), LOOPRULES_UNFIT);
}

CTEST_SUITE("factory_unfit", {"an_issue_that_cannot_be_used_is_put_aside", t_an_issue_that_cannot_be_used_is_put_aside})
