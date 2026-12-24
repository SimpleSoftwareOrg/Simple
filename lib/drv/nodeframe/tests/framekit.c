#include <stdint.h>
#include <string.h>

#include "lib/drv/nodeframe/tests/framekit.h"

typedef struct framekit_fixed {
    const void *record;
    uint32_t bytes;
} framekit_fixed;

static const nodework_report least_report = {.node = 0};
static const nodework_want least_want = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .verb = 1};
static const nodework_refused least_refused = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .reason = 1};
static const nodework_beat least_beat = {.node = 0};

static const framekit_fixed least[FRAMEKIT_ENTRIES] = {
    {&least_report, 64}, {&least_want, 96}, {&least_refused, 24}, {&least_beat, 48}};

static const nodework_seen most_seen = {
    .key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX},
    .code = INT32_MIN, .cpu_ms = UINT32_MAX, .peak_kib = UINT32_MAX, .phase = 3, .cause = 7,
    .spec_digest = {[0] = 255, [31] = 255}, .result_digest = {[0] = 255, [31] = 255},
};
static const nodework_report most_report = {
    .boot = UINT64_MAX, .starts = UINT64_MAX, .number = UINT64_MAX,
    .size = {.memory_bytes = 9007199254740991, .disk_bytes = 9007199254740991, .network_bytes = 9007199254740991,
             .cpu_milli = 4194303, .disk_operations = 4194303},
    .node = 23, .no_new_work = 1, .count = FRAMEKIT_TRIES,
};
static const nodework_want most_want = {
    .key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX}, .job = UINT64_MAX,
    .demand = {.memory_bytes = 9007199254740991, .disk_bytes = 9007199254740991, .network_bytes = 9007199254740991,
               .cpu_milli = 4194303, .disk_operations = 4194303},
    .wall_limit_ms = 604800000, .node = 23, .verb = 3, .spec_digest = {[0] = 255, [31] = 255},
};
static const nodework_refused most_refused = {.key = {.seq = INT64_MAX, .cluster = UINT32_MAX, .epoch = UINT32_MAX},
                                              .node = 23, .reason = 4};
static const nodework_beat most_beat = {
    .boot = UINT64_MAX, .starts = UINT64_MAX, .own_ms = UINT64_MAX, .heard_ms = UINT64_MAX, .heard_starts = UINT64_MAX, .node = 23,
};

static const framekit_fixed most[FRAMEKIT_ENTRIES] = {
    {&most_report, 64}, {&most_want, 96}, {&most_refused, 24}, {&most_beat, 48}};

uint32_t framekit_least(unsigned char body[FRAMEKIT_BODY_BYTES], uint16_t entry) {
    memcpy(body, least[entry].record, least[entry].bytes);
    return least[entry].bytes;
}

uint32_t framekit_most(unsigned char body[FRAMEKIT_BODY_BYTES], uint16_t entry) {
    uint32_t bytes = most[entry].bytes;
    memcpy(body, most[entry].record, bytes);
    while (entry == NODEFRAME_REPORT && bytes < FRAMEKIT_BODY_BYTES) {
        memcpy(body + bytes, &most_seen, sizeof most_seen);
        bytes += FRAMEKIT_TRY_BYTES;
    }
    return bytes;
}
