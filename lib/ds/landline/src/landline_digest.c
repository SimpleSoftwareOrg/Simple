#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/hash.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;

uint64_t landline_mix(uint64_t digest, uint32_t number) {
    return core_mix64(digest ^ (number * golden_ratio));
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
