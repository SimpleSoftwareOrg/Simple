#ifndef SYSTEMS_DESK_GUEST_INPUT_TESTS_INPUT_BENCH_H
#define SYSTEMS_DESK_GUEST_INPUT_TESTS_INPUT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/input/input.h"

enum {
    BENCH_TRACE_MAX = 256,
    BENCH_REC_BYTES = 56
};

static const int64_t bench_day_us = INT64_C(86400000000);
static const int64_t bench_base_time_us = INT64_C(1700000000000000);

typedef struct bench_record {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[BENCH_REC_BYTES];
} bench_record;

typedef struct bench_trace {
    uint32_t count;
    uint32_t reserved;
    bench_record items[BENCH_TRACE_MAX];
} bench_trace;

bool bench_open(void);
evtest_kit *bench_kit(void);
const input_state *bench_state(void);
void bench_set_time(int64_t time_us);
bool bench_preset(const input_state *state);

evtest_rc bench_step_raw(uint16_t kind, const void *payload, uint32_t len);
evtest_rc bench_set_frame(uint32_t width, uint32_t height);
evtest_rc bench_set_seed(uint64_t seed);
evtest_rc bench_set_caps(uint32_t actions, uint32_t runs, uint32_t submits);
evtest_rc bench_start_run(uint64_t run_id, uint16_t site_id);
evtest_rc bench_move(uint32_t pos_x, uint32_t pos_y, uint16_t site_id);
evtest_rc bench_click(uint32_t pos_x, uint32_t pos_y, uint8_t button, uint8_t flags);
evtest_rc bench_click_site(uint32_t pos_x, uint32_t pos_y, uint16_t site_id, uint8_t flags);
evtest_rc bench_type(const unsigned char *bytes, uint16_t len);
evtest_rc bench_key(uint16_t key_code, uint8_t modifiers, uint8_t flags, uint16_t site_id);
evtest_rc bench_sent(uint64_t request_id);
evtest_rc bench_failed(uint64_t request_id, uint32_t error_code);

evtest_rc input_audit_type_raw(const unsigned char *bytes, uint32_t tail_bytes, uint16_t declared_bytes);
evtest_rc input_audit_blob_type(const guest_input_blob_type_wanted *event);
bool input_audit_single_refused(uint16_t reason, uint16_t detail);
bool input_audit_state_equals(const input_state *saved);

uint32_t bench_outputs(void);
uint16_t bench_out_kind(uint32_t index);
const unsigned char *bench_out_payload(uint32_t index);
uint32_t bench_out_len(uint32_t index);
bool bench_out_refused(uint16_t reason);
uint64_t bench_last_req_id(void);
void bench_record_output(bench_trace *trace);
bool bench_drain_sent(bench_trace *trace);

#endif
