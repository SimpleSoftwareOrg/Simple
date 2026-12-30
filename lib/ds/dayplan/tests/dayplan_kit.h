#ifndef LIB_DS_DAYPLAN_TESTS_DAYPLAN_KIT_H
#define LIB_DS_DAYPLAN_TESTS_DAYPLAN_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/dayplan/dayplan.h"

enum { DAYPLAN_KIT_WORKS = 12, DAYPLAN_KIT_LAST_MS = 400, DAYPLAN_KIT_OTHER_COUNT = 99 };

__attribute__((warn_unused_result)) dayplan_work dayplan_kit_work(uint32_t runs_left, uint32_t run_ms, uint32_t agent_ms);
__attribute__((warn_unused_result)) dayplan_work dayplan_kit_running(uint32_t runs_left, uint32_t run_ms, uint32_t agent_ms, uint32_t ran_ms);
__attribute__((warn_unused_result)) dayplan_work dayplan_kit_person(uint32_t runs_left);
__attribute__((warn_unused_result)) const dayplan_answer *dayplan_kit_ask(const dayplan_question *question);
__attribute__((warn_unused_result)) bool dayplan_kit_same_row(const dayplan_row *left, const dayplan_row *right);
__attribute__((warn_unused_result)) uint32_t dayplan_kit_equal_rows(const dayplan_answer *answer, const dayplan_row *rows, uint32_t count);
void dayplan_kit_plain(const dayplan_question *question, dayplan_answer *answer);

#endif
