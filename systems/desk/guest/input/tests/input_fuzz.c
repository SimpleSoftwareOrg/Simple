#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/guest/input/tests/input_bench.h"

enum { FUZZ_HDR = 2, FUZZ_MAX_STEPS = 16, FUZZ_TYPE_BYTES = 2064 };

static input_state fuzz_state;
static input_state fuzz_saved;
static unsigned char fuzz_payload[FUZZ_TYPE_BYTES];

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
        fuzz_state.frame_width = 1280;
        fuzz_state.frame_height = 800;
        fuzz_state.site_count = UINT32_MAX;
        fuzz_state.queue_pos = 250;
        fuzz_state.queue_len = 255;
    } else if (mode % 4u == 2u) {
        fuzz_state.frame_width = UINT32_MAX;
        fuzz_state.frame_height = UINT32_MAX;
        fuzz_state.text_bytes = UINT16_MAX;
        fuzz_state.text_pos = UINT16_MAX;
        fuzz_state.active_kind = INPUT_ACTIVE_TYPE;
    } else if (mode % 4u == 3u) {
        fuzz_state.frame_width = 1280;
        fuzz_state.frame_height = 800;
        fuzz_state.click.target_x = UINT32_MAX;
        fuzz_state.click.target_y = UINT32_MAX;
        fuzz_state.phase = INPUT_PHASE_RUNNING;
        fuzz_state.active_kind = (mode & 4u) != 0u ? INPUT_ACTIVE_MOVE : INPUT_ACTIVE_CLICK;
    }
    fuzz_require(input_bench_preset(&fuzz_state));
}

static void fuzz_build_move_intent(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    guest_input_move_wanted event = {fuzz_u32(rec, avail, 1), fuzz_u32(rec, avail, 5),
                                     (uint16_t)(fuzz_u32(rec, avail, 9) & 0xFFFFu), {0}};
    memcpy(fuzz_payload, &event, sizeof event);
    *kind = GUEST_INPUT_MOVE_WANTED;
    *len = sizeof event;
}

static void input_audit_fuzz_blob_intent(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    guest_input_blob_type_wanted event = {0};
    for (uint32_t index = 0; index < EV_BLOB_HASH_BYTES; index++) {
        event.blob_hash[index] = rec[(index + 5u) % avail];
    }
    event.offset = fuzz_u32(rec, avail, 1) % 8194u;
    event.length = fuzz_u32(rec, avail, 5) % 8196u;
    event.key_events = fuzz_u32(rec, avail, 9) % 40u;
    event.site_id = (uint16_t)(fuzz_u32(rec, avail, 11) & 0xFFFFu);
    event.field_code = rec[13 % avail];
    memcpy(fuzz_payload, &event, sizeof event);
    *kind = GUEST_INPUT_BLOB_TYPE_WANTED;
    *len = sizeof event;
}

static void input_audit_fuzz_type_intent(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    uint16_t tlen = (uint16_t)((fuzz_u32(rec, avail, 1) % 2051u) & 0xFFFFu);
    uint16_t declared = tlen;
    guest_input_type_wanted event;
    if ((rec[14 % avail] & 1u) != 0u) declared = (uint16_t)(tlen + 1u);
    event = (guest_input_type_wanted){.text_bytes = declared};
    memcpy(fuzz_payload, &event, sizeof event);
    for (uint16_t index = 0; index < tlen; index++) fuzz_payload[8 + index] = rec[(index + 3u) % avail];
    *kind = GUEST_INPUT_TYPE_WANTED;
    *len = (uint32_t)(8u + tlen);
}

static void fuzz_build_intent(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    uint8_t choice = rec[0] % 12u;
    if (choice == 4) {
        input_audit_fuzz_blob_intent(rec, avail, kind, len);
        return;
    }
    if (choice == 3) {
        fuzz_build_move_intent(rec, avail, kind, len);
        return;
    }
    if (choice == 0) {
        guest_input_click_wanted event = {fuzz_u32(rec, avail, 1), fuzz_u32(rec, avail, 5),
                                          (uint16_t)(fuzz_u32(rec, avail, 9) & 0xFFFFu), rec[11 % avail],
                                          rec[12 % avail], {0}};
        memcpy(fuzz_payload, &event, sizeof event);
        *kind = GUEST_INPUT_CLICK_WANTED;
        *len = sizeof event;
    } else if (choice == 1) {
        input_audit_fuzz_type_intent(rec, avail, kind, len);
    } else {
        guest_input_key_wanted event = {(uint16_t)(fuzz_u32(rec, avail, 1) & 0xFFFFu),
                                        (uint16_t)(fuzz_u32(rec, avail, 3) & 0xFFFFu),
                                        rec[5 % avail], rec[6 % avail], {0}};
        memcpy(fuzz_payload, &event, sizeof event);
        *kind = GUEST_INPUT_KEY_WANTED;
        *len = sizeof event;
    }
}

static void fuzz_copy_ev(const void *src, uint32_t bytes, uint16_t ev_kind, uint32_t *out_pair) {
    memcpy(fuzz_payload, src, bytes);
    out_pair[0] = ev_kind;
    out_pair[1] = bytes;
}

static void fuzz_build_control(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    uint8_t choice = (uint8_t)((rec[0] % 12u) - 5u);
    uint32_t out_pair[2] = {0, 0};
    if (choice == 0) {
        guest_input_sent event = {fuzz_u64(rec, avail, 1)};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_SENT, out_pair);
    } else if (choice == 1) {
        guest_input_failed event = {fuzz_u64(rec, avail, 1), fuzz_u32(rec, avail, 9), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_FAILED, out_pair);
    } else if (choice == 2) {
        guest_input_caps_set event = {fuzz_u32(rec, avail, 1), fuzz_u32(rec, avail, 5), fuzz_u32(rec, avail, 9), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_CAPS_SET, out_pair);
    } else if (choice == 3) {
        guest_input_seed_set event = {fuzz_u64(rec, avail, 1)};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_SEED_SET, out_pair);
    } else if (choice == 4) {
        guest_input_frame_set event = {fuzz_u32(rec, avail, 1), fuzz_u32(rec, avail, 5), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_FRAME_SET, out_pair);
    } else {
        guest_input_run_started event = {fuzz_u64(rec, avail, 1), (uint16_t)(fuzz_u32(rec, avail, 9) & 0xFFFFu), {0}};
        fuzz_copy_ev(&event, sizeof event, GUEST_INPUT_RUN_STARTED, out_pair);
    }
    *kind = (uint16_t)(out_pair[0] & 0xFFFFu);
    *len = out_pair[1];
}

static void fuzz_build_event(const uint8_t *rec, size_t avail, uint16_t *kind, uint32_t *len) {
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    if (rec[0] % 12u == 11u) {
        *kind = GUEST_INPUT_END_WANTED;
        *len = sizeof(guest_input_end_wanted);
        return;
    }
    if (rec[0] % 12u < 5u) fuzz_build_intent(rec, avail, kind, len);
    else fuzz_build_control(rec, avail, kind, len);
}

static bool fuzz_bad_chord(const guest_input_key_wanted *wanted) {
    if (wanted->key_code == GUEST_KEY_HOME && wanted->modifiers == GUEST_MOD_ALT) return false;
    bool bad_mod = (wanted->modifiers & (GUEST_MOD_CTRL | GUEST_MOD_ALT | GUEST_MOD_SUPER)) != 0u ||
                   ((wanted->modifiers & GUEST_MOD_SHIFT) != 0u && wanted->key_code != GUEST_KEY_TAB) ||
                   (wanted->modifiers & ~GUEST_MOD_MASK) != 0u;
    bool bad_key = wanted->key_code == GUEST_KEY_SUPER ||
                   (wanted->key_code >= GUEST_KEY_F1 && wanted->key_code <= GUEST_KEY_F12);
    return bad_mod || bad_key;
}

static void fuzz_check_key_refusal(uint16_t kind, evtest_rc result) {
    guest_input_key_wanted wanted;
    if (kind != GUEST_INPUT_KEY_WANTED || result != EVTEST_OK || input_bench_outputs() == 0u) return;
    memcpy(&wanted, fuzz_payload, sizeof wanted);
    if (fuzz_bad_chord(&wanted)) fuzz_require(bench_out_kind(0) == GUEST_INPUT_REFUSED);
}

static void fuzz_check_move_no_btn(uint8_t active_before, uint16_t kind) {
    if (active_before != INPUT_ACTIVE_MOVE && kind != GUEST_INPUT_MOVE_WANTED) return;
    for (uint32_t idx = 0; idx < input_bench_outputs(); idx++) {
        fuzz_require(bench_out_kind(idx) != GUEST_INPUT_BUTTON);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = FUZZ_HDR;
    uint32_t steps = 0;
    if (size < FUZZ_HDR + 16) return 0;
    fuzz_require(input_bench_open());
    fuzz_seed_state(data[0]);
    while (offset + 16 <= size && steps < FUZZ_MAX_STEPS) {
        uint16_t kind = 0;
        uint32_t len = 0;
        uint8_t active_before = bench_state()->active_kind;
        evtest_rc result;
        fuzz_build_event(data + offset, 16, &kind, &len);
        result = bench_step_raw(kind, fuzz_payload, len);
        fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        fuzz_require(kind != GUEST_INPUT_END_WANTED || bench_state()->active_kind == INPUT_ACTIVE_IDLE);
        fuzz_check_key_refusal(kind, result);
        fuzz_check_move_no_btn(active_before, kind);
        offset += 16;
        steps += 1u;
    }
    memcpy(&fuzz_saved, bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(input_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
