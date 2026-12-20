#ifndef TOOLS_E2E_APP_TESTS_SAMEBYTES_H
#define TOOLS_E2E_APP_TESTS_SAMEBYTES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

enum {
    SAMEBYTES_OUT_BYTES = 65536
};

typedef struct samebytes_stats {
    uint32_t starts;
    uint32_t icash_calls;
    uint32_t d1_calls;
    uint32_t viva_calls;
    uint32_t blob_calls;
    uint32_t outside_calls;
    uint32_t sync1_ok;
    uint32_t sync2_ok;
    uint32_t cash_add_ok;
} samebytes_stats;

bool samebytes_run(core_buf_t *out);
bool samebytes_run_stats(core_buf_t *out, samebytes_stats *stats);

#endif
