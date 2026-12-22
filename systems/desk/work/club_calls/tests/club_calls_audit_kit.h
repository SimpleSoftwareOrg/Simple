#ifndef SYSTEMS_DESK_WORK_CLUB_CALLS_TESTS_CLUB_CALLS_AUDIT_KIT_H
#define SYSTEMS_DESK_WORK_CLUB_CALLS_TESTS_CLUB_CALLS_AUDIT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

evtest_rc club_calls_audit_step_stored(club_calls_bench *bench, uint16_t kind, const void *payload, uint32_t len);
evtest_rc club_calls_audit_step_checked(club_calls_bench *bench, uint16_t kind, const void *payload, uint32_t len);
void club_calls_audit_save_state(const club_calls_bench *bench);
bool club_calls_audit_state_unchanged(const club_calls_bench *bench);
bool club_calls_audit_copy_output(const club_calls_bench *bench, uint16_t kind, void *out, uint32_t bytes);
bool club_calls_audit_start_go(club_calls_bench *bench, uint16_t operation, uint32_t call, uint64_t *go_seq);
bool club_calls_audit_finish_done(club_calls_bench *bench, uint16_t operation, uint32_t call, const outcall_result *res);
bool club_calls_audit_setup_claimed(club_calls_bench *bench, uint32_t renew_s);

#endif
