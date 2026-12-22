#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/factory_work/run/agent/agent.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { MOST_BYTES = 1048576, SMALL_STEP = 7 };

typedef struct fuzz_sum {
    uint64_t hash;
    uint64_t lines;
    uint64_t last;
} fuzz_sum;

static void require(bool holds) {
    if (!holds) abort();
}

static void mix(fuzz_sum *sum, const void *bytes, size_t len) {
    const unsigned char *data = bytes;
    for (size_t index = 0; index < len; index++) {
        sum->hash ^= data[index];
        sum->hash *= 1099511628211u;
    }
}

static void take(fuzz_sum *sum, const agent_line *line, size_t size) {
    require(line->kind > AGENT_LINE_NONE && line->kind <= AGENT_LINE_MALFORMED);
    require(line->chunk == 0u && line->offset < size);
    require(sum->lines == 0u || line->offset > sum->last);
    require((line->kind == AGENT_LINE_ERROR) == (line->error != AGENT_ERROR_NONE));
    sum->last = line->offset;
    sum->lines++;
    mix(sum, line, sizeof *line);
}

static void feed_part(agent_scan *scan, agent_input input, fuzz_sum *sum, size_t size) {
    agent_line line;
    while (input.len > 0u) {
        size_t used = agent_feed(scan, &input, &line);
        require(used > 0u && used <= input.len);
        if (line.kind != AGENT_LINE_NONE) take(sum, &line, size);
        input.bytes += used;
        input.len -= used;
        input.offset += (uint32_t)used;
    }
}

static fuzz_sum scan_with(const uint8_t *data, size_t size, size_t step) {
    static agent_scan scan;
    fuzz_sum sum = {.hash = 14695981039346656037u};
    agent_line line;
    agent_begin(&scan);
    for (size_t start = 0; start < size; start += step) {
        size_t len = size - start < step ? size - start : step;
        agent_input input = {.bytes = data + start, .len = len, .chunk = 0u, .offset = (uint32_t)start};
        feed_part(&scan, input, &sum, size);
    }
    if (agent_finish(&scan, &line)) take(&sum, &line, size);
    require(agent_scan_ok(&scan));
    return sum;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_sum whole;
    fuzz_sum single;
    fuzz_sum small;
    if (size == 0u || size > MOST_BYTES) return 0;
    whole = scan_with(data, size, size);
    single = scan_with(data, size, 1u);
    small = scan_with(data, size, SMALL_STEP);
    require(whole.hash == single.hash && whole.lines == single.lines);
    require(whole.hash == small.hash && whole.lines == small.lines);
    return 0;
}
