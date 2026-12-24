#ifndef SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_ACTING_H
#define SYSTEMS_DESK_WORK_PAGE_RUN_TESTS_PAGE_RUN_ACTING_H

#include "systems/desk/work/page_run/tests/page_run_bench.h"

enum { ACTING_YES_S = 600, ACTING_CONTENT = 3, ACTING_PLAN = 61 };

bool acting_load(uint8_t own_test);
bool acting_give(uint8_t given, int64_t after_s);
bool acting_ready(void);
bool acting_start(void);
bool acting_reach(uint8_t page_state);
bool acting_step(void);
bool acting_clicked(work_guest_click_wanted *click);

#endif
