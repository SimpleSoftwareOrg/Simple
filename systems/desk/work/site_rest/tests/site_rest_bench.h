#ifndef SYSTEMS_DESK_WORK_SITE_REST_TESTS_SITE_REST_BENCH_H
#define SYSTEMS_DESK_WORK_SITE_REST_TESTS_SITE_REST_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum {
    SITE_REST_BENCH_FOREIGN_CLOCK_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    SITE_REST_BENCH_BASE_SEC = 1704067200,
    SITE_REST_BENCH_USEC = 1000000
};

__attribute__((warn_unused_result)) bool site_rest_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *site_rest_bench_kit(void);
__attribute__((warn_unused_result)) const site_rest_state *site_rest_bench_state(void);
__attribute__((warn_unused_result)) bool site_rest_bench_preset(const site_rest_state *state);
void site_rest_bench_key(uint8_t dest[WORK_HASH_BYTES], uint8_t seed);
__attribute__((warn_unused_result)) int64_t site_rest_bench_time_us(int64_t offset_sec);

__attribute__((warn_unused_result)) evtest_rc site_rest_bench_step_raw(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_set_rest(uint32_t warn_s, uint32_t other_s, uint32_t gap_s, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_set_hours(uint16_t start_min, uint16_t end_min, uint8_t enabled, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_run_wanted(uint8_t site_seed, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_run_started(uint32_t run_id, uint8_t site_seed, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_run_ended(uint32_t run_id, uint8_t result, uint8_t stop_reason, uint8_t next_action);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_run_ended_at(uint32_t run_id, uint8_t result, uint8_t stop_reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_readback_ended(uint32_t run_id, uint8_t stop_reason, uint8_t next_action, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_clear(uint8_t site_seed, uint32_t person_id, uint8_t stop_reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_set_enabled(uint8_t site_seed, uint8_t enabled, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_rest_site(uint8_t site_seed, uint32_t minutes, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_tick(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc site_rest_bench_clock_tick(int64_t time_us);

__attribute__((warn_unused_result)) uint32_t site_rest_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool site_rest_bench_get_person_needed(uint32_t match_index, work_person_needed *out);
__attribute__((warn_unused_result)) bool site_rest_bench_get_clear_refused(uint32_t match_index, work_site_clear_refused *out);
__attribute__((warn_unused_result)) bool site_rest_bench_get_start_refused(uint32_t match_index, work_site_start_refused *out);

#endif
