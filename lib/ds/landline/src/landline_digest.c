#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

enum { FIRST_SHIFT = 30, SECOND_SHIFT = 27, LAST_SHIFT = 31 };

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;
static const uint64_t first_factor = 0xBF58476D1CE4E5B9u;
static const uint64_t second_factor = 0x94D049BB133111EBu;

uint64_t landline_mix(uint64_t digest, uint32_t number) {
    uint64_t value = digest ^ (number * golden_ratio);
    value = (value ^ (value >> FIRST_SHIFT)) * first_factor;
    value = (value ^ (value >> SECOND_SHIFT)) * second_factor;
    return value ^ (value >> LAST_SHIFT);
}

uint64_t landline_digest(const landline *line, uint32_t depth) {
    uint64_t digest = line->main_digest;
    if (line->main_number == 0 || depth > landline_waiting(line)) return 0;
    for (uint32_t index = 0; index < depth; index++) digest = landline_mix(digest, line->changes[index].seat);
    return digest;
}

bool landline_depth_of(const landline *line, uint64_t digest, uint32_t *depth) {
    uint64_t present = line->main_digest;
    if (line->main_number == 0) return false;
    for (*depth = 0; present != digest; (*depth)++) {
        if (*depth == landline_waiting(line)) return false;
        present = landline_mix(present, line->changes[*depth].seat);
    }
    return true;
}
