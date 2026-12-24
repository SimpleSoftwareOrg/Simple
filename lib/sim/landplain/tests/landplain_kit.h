#ifndef LIB_SIM_LANDPLAIN_TESTS_LANDPLAIN_KIT_H
#define LIB_SIM_LANDPLAIN_TESTS_LANDPLAIN_KIT_H

#include "ctest/ctest.h"
#include "lib/sim/landplain/landplain.h"

enum { KIT_THREE = 3, KIT_ARRIVES_S = 100, KIT_FIXED_S = 60, KIT_ENDS_S = 100000 };

extern landworld_plan kit_plan;
extern landworld kit_world;
extern landscore kit_score;
extern landplain kit_plain;

void kit_three_changes(void);
bool kit_run(const landplain_rule *rule);
void kit_check_fates(ctest_t *test, uint32_t landed, uint32_t sent_back, uint32_t wrongly_sent_back);
void kit_check_builds(ctest_t *test, uint32_t builds, uint64_t work_s);
void kit_check_runs(ctest_t *test, uint32_t runs, uint64_t work_s);
void kit_check_waits(ctest_t *test, uint32_t median_s, uint32_t longest_s);
uint32_t kit_wrong_fates(uint32_t *arrived);

#endif
