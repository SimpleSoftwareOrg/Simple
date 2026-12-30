#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SAY_SRC_RUN_SAY_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SAY_SRC_RUN_SAY_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/run_say/run_say.h"

void run_screen_put_other_state(core_buf_t *into, const run_ledger_row *row);
void run_screen_put_time(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_put_issue(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_put_home(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_put_site(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);
void run_screen_put_spent(core_buf_t *into, const run_ledger_row *row);
void run_screen_put_failure(core_buf_t *into, uint8_t at_stage, uint8_t reason);
__attribute__((warn_unused_result)) bool run_screen_is_reading(const run_screen_sight *sight);
void run_screen_put_reading(core_buf_t *into, const run_view *screen);
void run_say_busy(core_buf_t *into, uint32_t working);

#endif
