#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/brief/brief.h"

enum { BRIEF_NIBBLE = 4, BRIEF_LOW_NIBBLE = 15, BRIEF_PAIR = 2 };

const char *const brief_programs[BRIEF_PROGRAMS] = {"gh-issue", "git-head", "git-rules", "install-brief"};
const char brief_scan_program[] = "factory-scan-text";
const char brief_gh_dir[] = "gh";
const char brief_mirror_dir[] = "mirror";
const char brief_dir[] = "briefs";
const char brief_file[] = "brief.md";

static const char brief_digits[] = "0123456789abcdef";

static uint64_t brief_low(void) {
    return ((uint64_t)1 << BRIEF_STEP_SHIFT) - 1u;
}

static uint64_t field_of(uint64_t run_id) {
    return (run_id >> BRIEF_STEP_SHIFT) & BRIEF_STEP_FIELD;
}

bool brief_run_id_ok(uint64_t run_id) {
    return run_id != 0u && run_id <= brief_low();
}

uint64_t brief_step_id(uint64_t run_id, uint8_t step) {
    if (!brief_run_id_ok(run_id) || step >= BRIEF_STEPS) return 0;
    return ((uint64_t)1 << BRIEF_MARK_SHIFT) | ((uint64_t)(step + BRIEF_FIELD_FIRST) << BRIEF_STEP_SHIFT) | run_id;
}

bool brief_is_step(uint64_t run_id) {
    uint64_t field = field_of(run_id);
    if ((run_id >> BRIEF_MARK_SHIFT) != 1u || (run_id & brief_low()) == 0u) return false;
    return field >= BRIEF_FIELD_FIRST && field < BRIEF_FIELD_FIRST + BRIEF_STEPS;
}

uint8_t brief_step_of(uint64_t run_id) {
    if (!brief_is_step(run_id)) return BRIEF_STEPS;
    return core_at_most_u8(field_of(run_id) - BRIEF_FIELD_FIRST, BRIEF_STEPS - 1u);
}

uint64_t brief_target_of(uint64_t run_id) {
    return brief_is_step(run_id) ? (run_id & brief_low()) : 0u;
}

uint8_t brief_program_of(uint8_t step) {
    if (step < BRIEF_STEP_STORE) return step;
    return step == BRIEF_STEP_PUT ? BRIEF_PROGRAM_PUT : BRIEF_PROGRAMS;
}

const char *brief_program_name(uint8_t step) {
    uint8_t program = brief_program_of(step);
    if (step == BRIEF_STEP_SCAN) return brief_scan_program;
    return program < BRIEF_PROGRAMS ? brief_programs[program] : "";
}

void brief_hex(const uint8_t *hash, char *hex) {
    for (uint32_t index = 0; index < BRIEF_HASH_BYTES; index++) {
        hex[BRIEF_PAIR * index] = brief_digits[hash[index] >> BRIEF_NIBBLE];
        hex[BRIEF_PAIR * index + 1u] = brief_digits[hash[index] & BRIEF_LOW_NIBBLE];
    }
}
