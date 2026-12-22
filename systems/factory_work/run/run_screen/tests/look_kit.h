#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_LOOK_KIT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_LOOK_KIT_H

#include <stdint.h>

#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { LOOK_KIT_RUN = 1000, LOOK_KIT_ISSUE = 576, LOOK_KIT_SECOND = 1000000 };

extern run_view look_kit_view;
extern run_ledger_book look_kit_ledger;
extern run_issues_book look_kit_issues;
extern const run_screen_sight look_kit_sight;

run_ledger_row *look_kit_open(uint8_t phase);
void look_kit_list(const char *text, uint32_t count);
void look_kit_rows(const char *rows);

#endif
