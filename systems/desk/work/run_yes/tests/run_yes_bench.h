#ifndef SYSTEMS_DESK_WORK_RUN_YES_TESTS_RUN_YES_BENCH_H
#define SYSTEMS_DESK_WORK_RUN_YES_TESTS_RUN_YES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/run_yes/run_yes.h"

enum { YES_SITE = 3, YES_RUN = 7 };

extern const int64_t yes_now;
extern const int64_t yes_second;
extern run_yes_state yes_storage;
extern evtest_kit yes_kit;

bool yes_plan(uint8_t seed, uint8_t own_test);
work_run_yes_set yes_event(void);
bool yes_give(const work_run_yes_set *event, int64_t after_s);
bool yes_run_starts(uint32_t run_id);
bool yes_run_ends(uint32_t run_id);
bool yes_open(uint8_t own_test);
bool yes_running(const work_run_yes_set *event);
work_yes_wanted yes_question(uint64_t number);
uint32_t yes_ask(const work_yes_wanted *question, int64_t after_s, work_yes_answered *answer);

#endif
