#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_SCREEN_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_SCREEN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { SCREEN_BENCH_BLOBS = 8, SCREEN_BENCH_CODE = 3 };

bool screen_bench_open(void);
evtest_rc screen_bench_press(uint8_t button);
evtest_rc screen_bench_briefed(uint64_t run_id);
evtest_rc screen_bench_cloned(uint64_t run_id);
evtest_rc screen_bench_fail(uint16_t kind, uint64_t run_id, uint8_t reason);
evtest_rc screen_bench_answer(uint16_t kind, uint64_t run_id);
evtest_rc screen_bench_output(uint64_t run_id, uint8_t stream, uint32_t index, const char *text);
evtest_rc screen_bench_tick(void);
evtest_rc screen_bench_restart(void);
const run_view *screen_bench_view(void);
uint32_t screen_bench_kinds(uint16_t kind);
bool screen_bench_has(uint16_t kind, const void *payload, uint32_t len);

#endif
