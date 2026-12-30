#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/clone/clone.h"

const char *const clone_programs[CLONE_STEPS] = {"git-clone", "git-sparse", "git-switch", "git-unremote", "git-base",
                                                 "du-size", "git-gate", "git-follow", "git-follow-diff"};
const char clone_head[] = "HEAD";

static bool hex_char(unsigned char letter) {
    return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f');
}

bool clone_hex_ok(const char *hex, size_t len) {
    if (hex == NULL || len != CLONE_HEX_BYTES) return false;
    for (size_t index = 0; index < len; index++) {
        if (!hex_char((unsigned char)hex[index])) return false;
    }
    return true;
}

bool clone_size_of(const unsigned char *bytes, size_t len, uint64_t *size) {
    uint64_t value = 0;
    size_t index = 0;
    if (bytes == NULL || size == NULL) return false;
    while (index < len && index < CLONE_SIZE_DIGITS && bytes[index] >= '0' && bytes[index] <= '9') {
        value = value * CLONE_DECIMAL + (uint64_t)(bytes[index] - '0');
        index++;
    }
    if (index == 0u || index >= len || bytes[index] != '\t') return false;
    *size = value;
    return true;
}

static uint64_t clone_low(void) {
    return ((uint64_t)1 << CLONE_STEP_SHIFT) - 1u;
}

static uint64_t field_of(uint64_t run_id) {
    return (run_id >> CLONE_STEP_SHIFT) & CLONE_STEP_FIELD;
}

bool clone_run_id_ok(uint64_t run_id) {
    return run_id != 0u && run_id <= clone_low();
}

static uint64_t step_field_of(uint8_t step) {
    if (step <= CLONE_STEP_GATE) return (uint64_t)(step + 1u);
    return (uint64_t)(CLONE_FOLLOW_FIRST_FIELD + step - CLONE_STEP_APPLY);
}

uint64_t clone_step_id(uint64_t run_id, uint8_t step) {
    if (!clone_run_id_ok(run_id) || step >= CLONE_STEPS) return 0;
    return ((uint64_t)1 << CLONE_MARK_SHIFT) | (step_field_of(step) << CLONE_STEP_SHIFT) | run_id;
}

bool clone_is_step(uint64_t run_id) {
    uint64_t field = field_of(run_id);
    if ((run_id >> CLONE_MARK_SHIFT) != 1u || (run_id & clone_low()) == 0u) return false;
    return (field >= 1u && field <= CLONE_STEP_GATE + 1u) ||
           (field >= CLONE_FOLLOW_FIRST_FIELD && field <= CLONE_FOLLOW_LAST_FIELD);
}

uint8_t clone_step_of(uint64_t run_id) {
    uint64_t field = field_of(run_id);
    if (!clone_is_step(run_id)) return CLONE_STEPS;
    if (field <= CLONE_STEP_GATE + 1u) return core_at_most_u8(field - 1u, CLONE_STEP_GATE);
    return core_at_most_u8(CLONE_STEP_APPLY + field - CLONE_FOLLOW_FIRST_FIELD, CLONE_STEPS - 1u);
}

uint64_t clone_target_of(uint64_t run_id) {
    return clone_is_step(run_id) ? (run_id & clone_low()) : 0u;
}
