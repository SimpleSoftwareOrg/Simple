#ifndef SYSTEMS_DESK_GUEST_CONSOLE_LOCK_TESTS_CONSOLE_LOCK_BENCH_H
#define SYSTEMS_DESK_GUEST_CONSOLE_LOCK_TESTS_CONSOLE_LOCK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/console_lock/console_lock.h"

__attribute__((warn_unused_result)) bool clk_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *clk_bench_kit(void);
__attribute__((warn_unused_result)) const console_lock_state *clk_bench_state(void);
__attribute__((warn_unused_result)) bool clk_bench_preset(const console_lock_state *state);

__attribute__((warn_unused_result)) evtest_rc clk_bench_step_raw(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc clk_bench_probe(int64_t time_us, uint8_t status);
__attribute__((warn_unused_result)) evtest_rc clk_bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc clk_bench_ticks(uint32_t count);
__attribute__((warn_unused_result)) evtest_rc clk_bench_settings(uint32_t probe_limit, uint32_t rest_ticks);
__attribute__((warn_unused_result)) evtest_rc clk_bench_landmark_set(uint16_t site_id, uint32_t code, uint8_t hash_seed);
__attribute__((warn_unused_result)) evtest_rc clk_bench_landmark_checked(uint64_t check_id, uint16_t site_id, uint8_t passed);
__attribute__((warn_unused_result)) evtest_rc clk_bench_restart(uint64_t starts);

__attribute__((warn_unused_result)) uint32_t clk_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t clk_bench_out_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *clk_bench_out_payload(uint32_t index);
__attribute__((warn_unused_result)) bool clk_bench_out_wanted(guest_console_landmark_wanted *out_wanted);
__attribute__((warn_unused_result)) bool clk_bench_out_stop(guest_console_stop_requested *out_stop);
__attribute__((warn_unused_result)) bool clk_bench_has_output_kind(uint16_t kind);
void clk_bench_fill_hash(uint8_t *hash, uint8_t seed);

#endif
