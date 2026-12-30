#ifndef SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_TESTS_TASK_BENCH_H
#define SYSTEMS_FACTORY_WORK_TASK_TASK_KEEP_TESTS_TASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/task_ask/task_ask.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

enum { TASK_BENCH_PERSON = 7, TASK_BENCH_TIME = 1000, TASK_BENCH_ARGS_MAX = 1024 };

__attribute__((warn_unused_result)) bool task_bench_open(void);
__attribute__((warn_unused_result)) evtest *task_bench_get(void);
__attribute__((warn_unused_result)) uint64_t task_bench_conn(uint32_t which);
__attribute__((warn_unused_result)) evtest_rc task_bench_call_as(uint8_t caller, uint16_t tool, uint32_t which, core_str_t args);
__attribute__((warn_unused_result)) evtest_rc task_bench_call(uint16_t tool, uint32_t which, core_str_t args);
__attribute__((warn_unused_result)) evtest_rc task_bench_asked(const task_asked *asked, core_str_t tail);
__attribute__((warn_unused_result)) evtest_rc task_bench_preset(const task_book *book);
__attribute__((warn_unused_result)) evtest_rc task_bench_refold(void);
__attribute__((warn_unused_result)) const task_book *task_bench_book(void);
__attribute__((warn_unused_result)) bool task_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t task_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool task_bench_says(uint64_t conn, uint8_t is_error, const char *text);

#endif
