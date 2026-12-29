#ifndef LIB_FMT_AGENTROW_TESTS_AGENTROW_SAMPLES_H
#define LIB_FMT_AGENTROW_TESTS_AGENTROW_SAMPLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/agentrow/agentrow.h"

enum { AGENTROW_CLAUDE = 0, AGENTROW_ANTIGRAVITY = 1, AGENTROW_OPENCODE = 2, AGENTROW_SAMPLES = 15 };

typedef struct agentrow_sample {
    uint32_t row;
    const char *text;
    const char *wanted;
} agentrow_sample;

extern const agentrow_sample agentrow_samples[AGENTROW_SAMPLES];

__attribute__((warn_unused_result)) bool agentrow_samples_put(core_buf_t *into, agentrow_scan *scan, core_str_t text, size_t piece);

#endif
