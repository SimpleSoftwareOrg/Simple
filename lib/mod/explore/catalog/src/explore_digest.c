#include "lib/mod/explore/catalog/src/explore_digest.h"

#include <stddef.h>

bool explore_digest_set(const uint8_t digest[EXPLORE_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (size_t index = 0; index < EXPLORE_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}
