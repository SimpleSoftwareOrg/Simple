#ifndef SYSTEMS_DESK_WORK_EVIDENCE_TESTS_EVIDENCE_BENCH_H
#define SYSTEMS_DESK_WORK_EVIDENCE_TESTS_EVIDENCE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/evidence/evidence.h"

enum {
    EVIDENCE_BENCH_FOREIGN_FRAME = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    EVIDENCE_BENCH_FOREIGN_CLOCK_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    EVIDENCE_BENCH_FOREIGN_CLOCK_WAKE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    EVIDENCE_BENCH_BASE_SEC = 1700000000,
    EVIDENCE_BENCH_USEC = 1000000
};

typedef struct evidence_bench_frame_args {
    uint8_t hash_seed;
    uint8_t short_lived;
    uint16_t reserved;
    uint32_t step_num;
    int64_t time_us;
} evidence_bench_frame_args;

typedef struct evidence_bench_verify_args {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t question_code;
    uint8_t answer_code;
    uint8_t hash_seed;
    uint8_t reserved[3];
    uint32_t tokens_in;
    uint32_t tokens_out;
    int64_t time_us;
} evidence_bench_verify_args;

typedef struct evidence_audit_replied_args {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t question_kind;
    uint8_t hash_seed;
    int64_t time_us;
} evidence_audit_replied_args;

typedef struct evidence_audit_removed_args {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t retention_class;
    uint8_t hash_seed;
    int64_t removed_time_us;
    int64_t time_us;
} evidence_audit_removed_args;

__attribute__((warn_unused_result)) bool evidence_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *evidence_bench_kit(void);
__attribute__((warn_unused_result)) const evidence_state *evidence_bench_state(void);
__attribute__((warn_unused_result)) bool evidence_bench_preset(const evidence_state *state);
void evidence_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed);
__attribute__((warn_unused_result)) int64_t evidence_bench_time_us(int64_t offset_sec);

__attribute__((warn_unused_result)) evtest_rc evidence_bench_step_raw(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_load_playbook(uint8_t hash_seed, const work_step *steps, uint16_t count, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_set_classes(uint8_t hash_seed, const uint8_t *classes, uint16_t count, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_set_retention(uint32_t short_s, uint32_t keep_s, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_start_run(uint32_t run_id, uint8_t playbook_seed, uint8_t approval_seed, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_end_run(uint32_t run_id, uint8_t result, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_frame(const evidence_bench_frame_args *args);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_verify_asked(const evidence_bench_verify_args *args);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_verify_answered(const evidence_bench_verify_args *args);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_verify_usage(const evidence_bench_verify_args *args);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_tick(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_clock_tick(int64_t time_us, uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc evidence_bench_restart(int64_t time_us);

__attribute__((warn_unused_result)) evtest_rc evidence_audit_step_started(uint32_t run_id, uint16_t step_index, uint8_t phase, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_audit_step_ended(uint32_t run_id, uint16_t step_index, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_audit_verify_replied(const evidence_audit_replied_args *args);
__attribute__((warn_unused_result)) evtest_rc evidence_audit_readback_started(uint32_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_audit_readback_ended(uint32_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc evidence_audit_frame_removed(const evidence_audit_removed_args *args);

__attribute__((warn_unused_result)) uint32_t evidence_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t evidence_bench_count_removed_outputs(void);
__attribute__((warn_unused_result)) bool evidence_bench_get_removed_output(uint32_t match_index, work_frame_removed *out);

#endif
