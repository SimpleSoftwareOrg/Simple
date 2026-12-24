#ifndef TOOLS_LAKE_USAGE_SEEN_USAGE_SEEN_H
#define TOOLS_LAKE_USAGE_SEEN_USAGE_SEEN_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/record/usage_record.h"

typedef enum {
    USAGE_SEEN_NEW = 0,
    USAGE_SEEN_REPEAT,
    USAGE_SEEN_DIFFERENT,
    USAGE_SEEN_FULL,
    USAGE_SEEN_INVALID
} usage_seen_rc;

typedef struct usage_seen {
    uint64_t *keys;
    uint32_t *digests;
    uint32_t slots;
    uint32_t capacity;
    uint32_t count;
} usage_seen;

bool usage_seen_start(usage_seen *seen);
usage_seen_rc usage_seen_add(usage_seen *seen, const usage_answer *answer);

#endif
