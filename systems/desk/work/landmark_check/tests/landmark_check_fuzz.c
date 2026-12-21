#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/landmark_check/tests/landmark_check_bench.h"

enum {
    LANDMARK_CHECK_FUZZ_HDR = 2,
    LANDMARK_CHECK_FUZZ_REC = 24,
    LANDMARK_CHECK_FUZZ_MAX_STEPS = 24
};

static landmark_check_state landmark_check_fuzz_state;
static landmark_check_state landmark_check_fuzz_saved;
static unsigned char landmark_check_fuzz_payload[256];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void landmark_check_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t landmark_check_fuzz_u32(const uint8_t *bytes, size_t offset) {
    uint32_t value = 0u;
    for (size_t index = 0u; index < 4u; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static uint64_t landmark_check_fuzz_u64(const uint8_t *bytes, size_t offset) {
    uint64_t value = 0u;
    for (size_t index = 0u; index < 8u; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static void landmark_check_fuzz_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    uint8_t value = seed;
    for (uint32_t index = 0u; index < count; index++) {
        memcpy(&dest[index], &value, 1u);
        value++;
    }
}

static void landmark_check_fuzz_seed(uint8_t mode) {
    memset(&landmark_check_fuzz_state, 0, sizeof landmark_check_fuzz_state);
    if (mode % 4u == 1u) {
        landmark_check_fuzz_state.phase = LANDMARK_CHECK_PHASE_VERIFY;
        landmark_check_fuzz_state.check_id = UINT64_MAX;
        landmark_check_fuzz_state.verify_wait_ticks = UINT32_MAX;
        landmark_check_fuzz_state.verify_timeout_ticks = 60u;
        landmark_check_fuzz_state.verify_timeout_set = 1u;
        landmark_check_fuzz_state.verify_wait_fresh = 1u;
        landmark_check_fuzz_state.site_id = UINT16_MAX;
    } else if (mode % 4u == 2u) {
        landmark_check_fuzz_state.phase = LANDMARK_CHECK_PHASE_PENDING;
        landmark_check_fuzz_state.playbook_cursor = 255u;
        landmark_check_fuzz_state.playbooks[0].used = 1u;
        landmark_check_fuzz_state.playbooks[0].has_landmark = 1u;
        landmark_check_fuzz_state.run_active = 1u;
        landmark_check_fuzz_state.locked_blocked = 1u;
    } else if (mode % 4u == 3u) {
        landmark_check_fuzz_state.verify_timeout_set = 1u;
        landmark_check_fuzz_state.verify_timeout_ticks = 0u;
        landmark_check_fuzz_state.wake_s = UINT32_MAX;
        for (uint32_t index = 0u; index < LANDMARK_CHECK_PLAYBOOKS_MAX; index++) {
            landmark_check_fuzz_state.playbooks[index].used = 1u;
            landmark_check_fuzz_state.playbooks[index].has_landmark = (uint8_t)(index & 1u);
        }
    }
    landmark_check_fuzz_require(landmark_check_bench_preset(&landmark_check_fuzz_state));
}

static void landmark_check_fuzz_copy(void *src, uint32_t bytes, uint16_t kind, uint32_t *out_pair) {
    memcpy(landmark_check_fuzz_payload, src, bytes);
    out_pair[0] = kind;
    out_pair[1] = bytes;
}

static void landmark_check_fuzz_playbook(const uint8_t *rec, uint32_t *out_pair) {
    work_playbook_loaded header = {0};
    work_step step;
    memset(&step, 0, sizeof step);
    step.kind = WORK_STEP_WAIT;
    if ((rec[2] & 1u) != 0u) {
        step.flags = WORK_STEP_FLAG_LANDMARK;
        step.question_code = WORK_QID_SESSION_ALIVE;
    }
    landmark_check_fuzz_fill(header.playbook_hash, WORK_HASH_BYTES, rec[1]);
    header.step_count = 1u;
    header.gate_step = 0u;
    memcpy(landmark_check_fuzz_payload, &header, sizeof header);
    memcpy(landmark_check_fuzz_payload + sizeof header, &step, sizeof step);
    out_pair[0] = WORK_PLAYBOOK_LOADED;
    out_pair[1] = WORK_PLAYBOOK_LOADED_BYTES + WORK_STEP_BYTES;
}

static void landmark_check_fuzz_frame(const uint8_t *rec, uint32_t *out_pair) {
    work_guest_screen_frame event = {0};
    event.frame_seq = 1u;
    event.step_num = (rec[1] & 1u) != 0u ? (uint32_t)GUEST_SCREEN_LANDMARK_STEP : (uint32_t)rec[2];
    event.byte_len = 1024u;
    event.width = 1280u;
    event.height = 800u;
    event.short_lived = (uint8_t)(rec[3] & 1u);
    landmark_check_fuzz_fill(event.hash, WORK_HASH_BYTES, rec[4]);
    landmark_check_fuzz_copy(&event, sizeof event, WORK_GUEST_SCREEN_FRAME, out_pair);
}

static void landmark_check_fuzz_reply(const uint8_t *rec, uint32_t *out_pair) {
    work_verify_replied event = {0};
    landmark_check_fuzz_fill(event.frame_hash, WORK_HASH_BYTES, rec[2]);
    event.run_id = (rec[1] & 1u) != 0u ? WORK_LANDMARK_RUN_ID : landmark_check_fuzz_u32(rec, 16u);
    event.step_index = (uint16_t)(rec[20] & 0x3Fu);
    event.question_code = (uint8_t)(rec[21] % 9u);
    event.answer_code = (uint8_t)(rec[22] % 10u);
    event.question_kind = (uint8_t)(rec[23] % 5u);
    landmark_check_fuzz_copy(&event, sizeof event, WORK_VERIFY_REPLIED, out_pair);
}

static void landmark_check_fuzz_run(const uint8_t *rec, uint32_t *out_pair) {
    if (rec[1] & 1u) {
        work_run_started event = {0};
        event.run_id = landmark_check_fuzz_u32(rec, 2u);
        event.step_count = (uint16_t)(1u + rec[6] % WORK_STEPS_MAX);
        event.flags = (uint8_t)(rec[7] & WORK_RUN_FLAG_MASK);
        landmark_check_fuzz_copy(&event, sizeof event, WORK_RUN_STARTED, out_pair);
    } else {
        work_run_ended event = {.run_id = landmark_check_fuzz_u32(rec, 2u),
                                .result = (uint8_t)(1u + rec[6] % WORK_RESULT_MAX),
                                .stop_reason = (uint8_t)(rec[7] % (WORK_STOP_MAX + 1u)),
                                .next_action = (uint8_t)(rec[8] % (WORK_NEXT_MAX + 1u))};
        landmark_check_fuzz_copy(&event, sizeof event, WORK_RUN_ENDED, out_pair);
    }
}

static void landmark_check_fuzz_control(uint8_t choice, const uint8_t *rec, uint32_t *out_pair) {
    if (choice == 5u) {
        work_verify_timeout_set event = {.timeout_ticks = landmark_check_fuzz_u32(rec, 1u)};
        landmark_check_fuzz_copy(&event, sizeof event, WORK_VERIFY_TIMEOUT_SET, out_pair);
    } else if (choice == 6u) {
        clock_tick event = {.missed = landmark_check_fuzz_u32(rec, 1u)};
        landmark_check_fuzz_copy(&event, sizeof event, LANDMARK_CHECK_BENCH_FOREIGN_TICK, out_pair);
    } else if (choice == 7u) {
        work_tick event = {.count = landmark_check_fuzz_u32(rec, 1u)};
        landmark_check_fuzz_copy(&event, sizeof event, WORK_TICK, out_pair);
    } else if (choice == 8u) {
        work_guest_console_locked event = {{0}};
        landmark_check_fuzz_copy(&event, sizeof event, WORK_GUEST_CONSOLE_LOCKED, out_pair);
    } else if (choice == 9u) {
        guest_console_unlocked event = {{0}};
        landmark_check_fuzz_copy(&event, sizeof event, LANDMARK_CHECK_BENCH_FOREIGN_UNLOCK, out_pair);
    } else if (choice == 10u) {
        landmark_check_fuzz_run(rec, out_pair);
    } else {
        clock_wake event = {.after_s = landmark_check_fuzz_u32(rec, 1u),
                            .from_s = landmark_check_fuzz_u32(rec, 5u)};
        landmark_check_fuzz_copy(&event, sizeof event, LANDMARK_CHECK_BENCH_FOREIGN_WAKE, out_pair);
    }
}

static void landmark_check_fuzz_event(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 12u;
    if (choice == 0u) {
        landmark_check_fuzz_playbook(rec, out_pair);
    } else if (choice == 1u) {
        work_guest_landmark_wanted event = {0};
        event.check_id = landmark_check_fuzz_u64(rec, 1u);
        event.landmark_code = landmark_check_fuzz_u32(rec, 9u);
        event.site_id = (uint16_t)(rec[13] % 5u);
        landmark_check_fuzz_fill(event.playbook_hash, WORK_HASH_BYTES, rec[14]);
        landmark_check_fuzz_copy(&event, sizeof event, WORK_GUEST_LANDMARK_WANTED, out_pair);
    } else if (choice == 2u) {
        landmark_check_fuzz_frame(rec, out_pair);
    } else if (choice == 3u) {
        work_guest_screen_refused event = {.reason = (uint16_t)(1u + rec[1] % 9u)};
        landmark_check_fuzz_copy(&event, sizeof event, WORK_GUEST_SCREEN_REFUSED, out_pair);
    } else if (choice == 4u) {
        landmark_check_fuzz_reply(rec, out_pair);
    } else {
        landmark_check_fuzz_control(choice, rec, out_pair);
    }
}

static void landmark_check_fuzz_check(void) {
    const landmark_check_state *state = landmark_check_bench_state();
    uint8_t phase = landmark_check_phase(state);
    uint32_t timeout = landmark_check_timeout_ticks(state);
    landmark_check_fuzz_require(phase <= LANDMARK_CHECK_PHASE_VERIFY);
    landmark_check_fuzz_require(timeout >= LANDMARK_CHECK_TIMEOUT_MIN_TICKS &&
                                timeout <= LANDMARK_CHECK_TIMEOUT_MAX_TICKS);
    (void)landmark_check_check_id(state);
    (void)landmark_check_site_id(state);
    (void)landmark_check_run_active(state);
    (void)landmark_check_console_unlocked(state);
    (void)landmark_check_wait_ticks(state);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = LANDMARK_CHECK_FUZZ_HDR;
    uint32_t steps = 0u;
    if (size < LANDMARK_CHECK_FUZZ_HDR + LANDMARK_CHECK_FUZZ_REC) return 0;
    landmark_check_fuzz_require(landmark_check_bench_open());
    landmark_check_fuzz_seed(data[0]);
    while (offset + LANDMARK_CHECK_FUZZ_REC <= size && steps < LANDMARK_CHECK_FUZZ_MAX_STEPS) {
        uint32_t out_pair[2] = {0u, 0u};
        evtest_rc result;
        memset(landmark_check_fuzz_payload, 0, sizeof landmark_check_fuzz_payload);
        landmark_check_fuzz_event(data + offset, out_pair);
        result = landmark_check_bench_step_raw((uint16_t)(out_pair[0] & 0xFFFFu),
                                                landmark_check_fuzz_payload, out_pair[1]);
        landmark_check_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        landmark_check_fuzz_check();
        offset += LANDMARK_CHECK_FUZZ_REC;
        steps += 1u;
    }
    memcpy(&landmark_check_fuzz_saved, landmark_check_bench_state(), sizeof landmark_check_fuzz_saved);
    landmark_check_fuzz_require(evtest_kit_refold(landmark_check_bench_kit()) == EVTEST_OK);
    landmark_check_fuzz_require(memcmp(&landmark_check_fuzz_saved, landmark_check_bench_state(),
                                       sizeof landmark_check_fuzz_saved) == 0);
    return 0;
}
