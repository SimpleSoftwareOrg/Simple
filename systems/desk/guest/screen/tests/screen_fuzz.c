#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/guest/screen/tests/screen_bench.h"

enum { SCR_FUZZ_HDR = 2, SCR_FUZZ_MAX_STEPS = 20, SCR_FUZZ_REC_BYTES = 16 };

static screen_state fuzz_state;
static screen_state fuzz_saved;
static unsigned char fuzz_payload[64];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_u32(const uint8_t *bytes, size_t size, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4 && offset + index < size; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static uint64_t fuzz_u64(const uint8_t *bytes, size_t size, size_t offset) {
    uint64_t value = 0;
    for (size_t index = 0; index < 8 && offset + index < size; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static void fuzz_seed_state(uint8_t mode) {
    memset(&fuzz_state, 0, sizeof fuzz_state);
    if (mode % 4u == 1u) {
        fuzz_state.display_width = UINT32_MAX;
        fuzz_state.display_height = UINT32_MAX;
        fuzz_state.size_set = 1;
        fuzz_state.history_head = UINT32_MAX;
        fuzz_state.history_count = UINT32_MAX;
        fuzz_state.next_frame_seq = UINT64_MAX;
    } else if (mode % 4u == 2u) {
        fuzz_state.display_width = 1280;
        fuzz_state.display_height = 800;
        fuzz_state.size_set = 1;
        fuzz_state.capturing = 1;
        fuzz_state.pending_short_lived = 255;
        fuzz_state.frame_count = UINT64_MAX;
    } else if (mode % 4u == 3u) {
        fuzz_state.display_width = 1280;
        fuzz_state.display_height = 800;
        fuzz_state.size_set = 1;
        fuzz_state.console_locked = 2;
        fuzz_state.has_frame = 1;
        fuzz_state.history_count = 200;
    }
    fuzz_require(scr_bench_preset(&fuzz_state));
}

static void fuzz_copy_ev(const void *src, uint32_t bytes, uint16_t ev_kind, uint32_t *out_pair) {
    memcpy(fuzz_payload, src, bytes);
    out_pair[0] = ev_kind;
    out_pair[1] = bytes;
}

static void fuzz_build_capture(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 3u;
    if (choice == 0u) {
        guest_screen_wanted event = {fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 1), rec[5], {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_SCREEN_WANTED, out_pair);
    } else if (choice == 1u) {
        guest_screen_captured event = {0};
        scr_bench_fill_hash(event.hash, rec[1]);
        event.byte_len = fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 2);
        event.width = fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 6);
        event.height = fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 10);
        fuzz_copy_ev(&event, sizeof event, GUEST_SCREEN_CAPTURED, out_pair);
    } else {
        guest_screen_failed event = {fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 1), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_SCREEN_FAILED, out_pair);
    }
}

static void fuzz_build_control(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 4u;
    if (choice == 0u) {
        guest_screen_size_set event = {fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 1), fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 5), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_SCREEN_SIZE_SET, out_pair);
    } else if (choice == 1u) {
        guest_console_locked event = {{0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_LOCKED, out_pair);
    } else if (choice == 2u) {
        guest_console_unlocked event = {{0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_CONSOLE_UNLOCKED, out_pair);
    } else {
        guest_input_run_started event = {fuzz_u64(rec, SCR_FUZZ_REC_BYTES, 1),
                                         (uint16_t)(fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 9) & 0xFFFFu), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_RUN_STARTED, out_pair);
    }
}

static void fuzz_check_coords(const uint8_t *rec) {
    screen_size guest = {fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 0), fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 4)};
    screen_size scaled = {fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 8), fuzz_u32(rec, SCR_FUZZ_REC_BYTES, 12)};
    screen_point point = {scaled.width == 0u ? 0u : rec[1] % scaled.width,
                          scaled.height == 0u ? 0u : rec[2] % scaled.height};
    screen_point mapped = {0, 0};
    if (screen_map_point(guest, scaled, point, &mapped)) {
        fuzz_require(mapped.pos_x < guest.width && mapped.pos_y < guest.height);
    }
}

static void fuzz_check_selectors(void) {
    guest_screen_frame frame = {0};
    uint32_t count = screen_history_count(scr_bench_state());
    fuzz_require(count <= SCREEN_HISTORY_MAX);
    if (count > 0u && scr_bench_state()->has_frame != 0u) {
        fuzz_require(screen_last_frame(scr_bench_state(), &frame));
    }
    (void)screen_is_capturing(scr_bench_state());
    (void)screen_is_console_locked(scr_bench_state());
    (void)screen_frame_count(scr_bench_state());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = SCR_FUZZ_HDR;
    uint32_t steps = 0;
    if (size < SCR_FUZZ_HDR + SCR_FUZZ_REC_BYTES) return 0;
    fuzz_require(scr_bench_open());
    fuzz_seed_state(data[0]);
    while (offset + SCR_FUZZ_REC_BYTES <= size && steps < SCR_FUZZ_MAX_STEPS) {
        uint32_t out_pair[2] = {0, 0};
        evtest_rc result;
        memset(fuzz_payload, 0, sizeof fuzz_payload);
        if (data[offset] % 7u < 3u) fuzz_build_capture(data + offset, out_pair);
        else fuzz_build_control(data + offset, out_pair);
        result = scr_bench_step_raw((uint16_t)(out_pair[0] & 0xFFFFu), fuzz_payload, out_pair[1]);
        fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        fuzz_check_coords(data + offset);
        fuzz_check_selectors();
        offset += SCR_FUZZ_REC_BYTES;
        steps += 1u;
    }
    memcpy(&fuzz_saved, scr_bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(scr_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, scr_bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
