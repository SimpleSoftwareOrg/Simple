#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/guest/console_lock/tests/console_lock_bench.h"

enum { CLK_FUZZ_HDR = 2, CLK_FUZZ_MAX_STEPS = 24, CLK_FUZZ_REC_BYTES = 16 };

static console_lock_state fuzz_state;
static console_lock_state fuzz_saved;
static unsigned char fuzz_payload[64];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_u32(const uint8_t *bytes, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static uint64_t fuzz_u64(const uint8_t *bytes, size_t offset) {
    uint64_t value = 0;
    for (size_t index = 0; index < 8; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static void fuzz_seed_state(uint8_t mode) {
    memset(&fuzz_state, 0, sizeof fuzz_state);
    if (mode % 4u == 1u) {
        fuzz_state.site_count = UINT32_MAX;
        fuzz_state.ticks_since_probe = UINT32_MAX;
        fuzz_state.rest_remaining = UINT32_MAX;
        fuzz_state.held_ticks = UINT64_MAX;
        fuzz_state.connect_count = UINT64_MAX;
        fuzz_state.next_check_id = UINT64_MAX;
    } else if (mode % 4u == 2u) {
        fuzz_state.settings_set = 1u;
        fuzz_state.probe_limit_ticks = 0u;
        fuzz_state.rest_ticks = UINT32_MAX;
        fuzz_state.last_probe = 99u;
        fuzz_state.work_allowed = 1u;
        fuzz_state.awaiting_check = 2u;
    } else if (mode % 4u == 3u) {
        fuzz_state.last_probe = GUEST_CONSOLE_PROBE_FREE;
        fuzz_state.probe_timed_out = 1u;
        fuzz_state.work_allowed = 1u;
        fuzz_state.stop_emitted = 1u;
        fuzz_state.site_count = 1u;
        fuzz_state.sites[0].site_id = 1u;
    }
    fuzz_require(clk_bench_preset(&fuzz_state));
}

static void fuzz_copy_ev(const void *src, uint32_t bytes, uint16_t ev_kind, uint32_t *out_pair) {
    memcpy(fuzz_payload, src, bytes);
    out_pair[0] = ev_kind;
    out_pair[1] = bytes;
}

static void fuzz_build_event(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 5u;
    if (choice == 0u) {
        int64_t time_val = 0;
        uint64_t raw_time = fuzz_u64(rec, 1u);
        memcpy(&time_val, &raw_time, sizeof time_val);
        guest_console_probed event = {time_val, rec[9], {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_PROBED, out_pair);
    } else if (choice == 1u) {
        guest_console_tick event = {fuzz_u32(rec, 1u), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_TICK, out_pair);
    } else if (choice == 2u) {
        guest_console_settings_set event = {fuzz_u32(rec, 1u), fuzz_u32(rec, 5u), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_SETTINGS_SET, out_pair);
    } else if (choice == 3u) {
        guest_console_landmark_set event = {0};
        if (rec[1] % 4u != 0u) clk_bench_fill_hash(event.playbook_hash, rec[1]);
        event.landmark_code = fuzz_u32(rec, 2u);
        event.site_id = (uint16_t)(fuzz_u32(rec, 6u) & 0xFFFFu);
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_LANDMARK_SET, out_pair);
    } else {
        guest_console_landmark_checked event = {
            fuzz_u64(rec, 1u), (uint16_t)(fuzz_u32(rec, 9u) & 0xFFFFu), rec[11], {0},
        };
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_LANDMARK_CHECKED, out_pair);
    }
}

static void fuzz_check_selectors(void) {
    console_lock_status status;
    uint8_t reason = console_lock_reason(clk_bench_state());
    bool allowed = console_lock_work_allowed(clk_bench_state());
    fuzz_require(reason <= 8u);
    fuzz_require(allowed == (reason == CONSOLE_LOCK_REASON_NONE));
    if (allowed) {
        fuzz_require(clk_bench_state()->last_probe == GUEST_CONSOLE_PROBE_FREE);
        fuzz_require(clk_bench_state()->probe_timed_out == 0u);
    }
    console_lock_get_status(clk_bench_state(), &status);
    fuzz_require(status.work_allowed == (allowed ? 1u : 0u));
    fuzz_require(status.lock_reason == reason);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = CLK_FUZZ_HDR;
    uint32_t steps = 0;
    if (size < CLK_FUZZ_HDR + CLK_FUZZ_REC_BYTES) return 0;
    fuzz_require(clk_bench_open());
    fuzz_seed_state(data[0]);
    while (offset + CLK_FUZZ_REC_BYTES <= size && steps < CLK_FUZZ_MAX_STEPS) {
        uint32_t out_pair[2] = {0, 0};
        evtest_rc result;
        memset(fuzz_payload, 0, sizeof fuzz_payload);
        fuzz_build_event(data + offset, out_pair);
        result = clk_bench_step_raw((uint16_t)(out_pair[0] & 0xFFFFu), fuzz_payload, out_pair[1]);
        fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        fuzz_check_selectors();
        offset += CLK_FUZZ_REC_BYTES;
        steps += 1u;
    }
    memcpy(&fuzz_saved, clk_bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(clk_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, clk_bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
