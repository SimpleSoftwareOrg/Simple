#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_BENCH_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { BENCH_SYSTEM = 2 };

__attribute__((warn_unused_result)) bool ledger_shared_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *ledger_bench_kit(void);
__attribute__((warn_unused_result)) const money_ledger_shared_ledger *ledger_bench_ledger(void);
void ledger_bench_refusing(bool value);
void ledger_bench_time(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_shared_bench_fold(const ledger_scene_fact *fact, bool stored);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_step(const ledger_scene_fact *fact);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_entry(const ledger_scene_entry *given);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_entry_step(const ledger_scene_entry *given);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_void(uint32_t entry, const char *reason);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_count(const ledger_scene_count *given);

#endif
