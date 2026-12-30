#include "lib/mod/buildwork/catalog/src/buildwork_rules.h"

#include <stddef.h>

bool buildwork_must_holds(buildwork_must must, uint64_t value) {
    return must == BUILDWORK_EITHER || (value != 0) == (must == BUILDWORK_ALWAYS);
}

bool buildwork_digest_set(const uint8_t digest[BUILDWORK_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (size_t index = 0; index < BUILDWORK_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

enum { BUILDWORK_MODE_STEP = 2 };

uint32_t buildwork_mode_count(uint32_t modes) {
    uint32_t count = 0;
    for (uint32_t mode = BUILDWORK_MODE_RELEASE; mode <= BUILDWORK_MODE_FUZZ; mode *= BUILDWORK_MODE_STEP) {
        if ((modes & mode) != 0) count++;
    }
    return count;
}
