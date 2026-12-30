#ifndef SYSTEMS_DESK_GUEST_SCREEN_TESTS_SCREEN_BENCH_H
#define SYSTEMS_DESK_GUEST_SCREEN_TESTS_SCREEN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/screen/screen.h"

enum {
    SCR_BENCH_TRACE_MAX = 128,
    SCR_BENCH_REC_BYTES = 64
};

typedef struct scr_bench_record {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[SCR_BENCH_REC_BYTES];
} scr_bench_record;

typedef struct scr_bench_trace {
    uint32_t count;
    uint32_t reserved;
    scr_bench_record items[SCR_BENCH_TRACE_MAX];
} scr_bench_trace;

__attribute__((warn_unused_result)) bool scr_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *scr_bench_kit(void);
__attribute__((warn_unused_result)) const screen_state *scr_bench_state(void);
__attribute__((warn_unused_result)) bool scr_bench_preset(const screen_state *state);

__attribute__((warn_unused_result)) evtest_rc scr_bench_step_raw(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc scr_bench_set_size(uint32_t width, uint32_t height);
__attribute__((warn_unused_result)) evtest_rc scr_bench_lock(void);
__attribute__((warn_unused_result)) evtest_rc scr_bench_unlock(void);
__attribute__((warn_unused_result)) evtest_rc scr_bench_wanted(uint32_t step_num, uint8_t short_lived);
__attribute__((warn_unused_result)) evtest_rc scr_bench_captured(const uint8_t *hash, uint32_t byte_len, uint32_t width, uint32_t height);
__attribute__((warn_unused_result)) evtest_rc scr_bench_failed(uint32_t reason);
__attribute__((warn_unused_result)) evtest_rc scr_bench_start_run(uint64_t run_id, uint16_t site_id);

__attribute__((warn_unused_result)) uint32_t scr_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t scr_bench_out_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *scr_bench_out_payload(uint32_t index);
__attribute__((warn_unused_result)) uint32_t scr_bench_out_len(uint32_t index);
__attribute__((warn_unused_result)) bool scr_bench_out_refused(uint16_t reason);
__attribute__((warn_unused_result)) bool scr_bench_out_refused_detail(uint16_t reason, uint16_t detail);
__attribute__((warn_unused_result)) bool scr_bench_out_frame(guest_screen_frame *out_frame);
void scr_bench_record_output(scr_bench_trace *trace);
void scr_bench_fill_hash(uint8_t *hash, uint8_t seed);

#endif
