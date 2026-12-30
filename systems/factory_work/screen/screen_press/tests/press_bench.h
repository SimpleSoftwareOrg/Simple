#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_TESTS_PRESS_BENCH_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_TESTS_PRESS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum { PRESS_BENCH_TIME = 1000 };

__attribute__((warn_unused_result)) bool screen_press_bench_open(void);
__attribute__((warn_unused_result)) evtest *press_bench_get(void);
__attribute__((warn_unused_result)) evtest_rc press_bench_line(uint64_t conn, core_str_t line);
__attribute__((warn_unused_result)) evtest_rc press_bench_opened(uint64_t conn);
__attribute__((warn_unused_result)) evtest_rc press_bench_viewer(uint64_t conn, uint32_t person);
__attribute__((warn_unused_result)) evtest_rc press_bench_closed(uint64_t conn);
__attribute__((warn_unused_result)) evtest_rc press_bench_refold(void);
__attribute__((warn_unused_result)) bool press_bench_count(screen_count *count);

#endif
