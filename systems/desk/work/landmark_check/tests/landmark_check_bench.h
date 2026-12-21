#ifndef SYSTEMS_DESK_WORK_LANDMARK_CHECK_TESTS_LANDMARK_CHECK_BENCH_H
#define SYSTEMS_DESK_WORK_LANDMARK_CHECK_TESTS_LANDMARK_CHECK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/landmark_check/landmark_check.h"

enum {
    LANDMARK_CHECK_BENCH_FOREIGN_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    LANDMARK_CHECK_BENCH_FOREIGN_WAKE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    LANDMARK_CHECK_BENCH_FOREIGN_UNLOCK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

bool landmark_check_bench_open(void);
evtest_kit *landmark_check_bench_kit(void);
const landmark_check_state *landmark_check_bench_state(void);
bool landmark_check_bench_preset(const landmark_check_state *state);
void landmark_check_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed);

evtest_rc landmark_check_bench_step_raw(uint16_t kind, const void *payload, uint32_t len);
evtest_rc landmark_check_bench_load_playbook(uint8_t hash_seed, uint8_t has_landmark);
evtest_rc landmark_check_bench_request(uint64_t check_id, uint16_t site_id, uint8_t hash_seed, uint32_t code);
evtest_rc landmark_check_bench_frame(uint32_t step_num, uint8_t hash_seed);
evtest_rc landmark_check_bench_screen_refused(uint16_t reason);
evtest_rc landmark_check_bench_reply(uint8_t question_kind, uint8_t question_code, uint8_t answer_code,
                                     uint8_t hash_seed);
evtest_rc landmark_check_bench_timeout_set(uint32_t ticks);
evtest_rc landmark_check_bench_clock_tick(uint32_t missed);
evtest_rc landmark_check_bench_work_tick(uint32_t count);
evtest_rc landmark_check_bench_lock(void);
evtest_rc landmark_check_bench_unlock(void);
evtest_rc landmark_check_bench_run_started(uint32_t run_id);
evtest_rc landmark_check_bench_run_ended(uint32_t run_id, uint8_t result);

uint32_t landmark_check_bench_count(uint16_t kind);
uint32_t landmark_check_bench_outputs(void);
bool landmark_check_bench_get_checked(uint32_t match_index, work_guest_landmark_checked *out);
bool landmark_check_bench_get_wanted(uint32_t match_index, work_guest_screen_wanted *out);
bool landmark_check_bench_get_asked(uint32_t match_index, work_verify_asked *out);

#endif
