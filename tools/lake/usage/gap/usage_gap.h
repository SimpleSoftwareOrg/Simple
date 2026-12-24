#ifndef TOOLS_LAKE_USAGE_GAP_USAGE_GAP_H
#define TOOLS_LAKE_USAGE_GAP_USAGE_GAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/ports/ports.h"
#include "tools/lake/usage/owner/usage_owner.h"
#include "tools/lake/usage/record/usage_record.h"

enum {
    USAGE_GAP_ACCOUNTS = 16,
    USAGE_GAP_STEP_MS = 600000,
    USAGE_GAP_STEPS = 400 * 144,
    USAGE_GAP_STEPS_BEFORE = 3,
    USAGE_GAP_LINE_BYTES = 174
};

typedef enum {
    USAGE_GAPS_OK = 0,
    USAGE_GAPS_USAGE = 1,
    USAGE_GAPS_TABLE = 2,
    USAGE_GAPS_DAMAGED = 3,
    USAGE_GAPS_FULL = 5,
    USAGE_GAPS_OUTPUT = 6
} usage_gaps_rc;

typedef struct usage_gap_account {
    char name[USAGE_ACCOUNT_BYTES + 1];
    bool file_times;
    uint8_t steps[USAGE_GAP_STEPS / 8];
} usage_gap_account;

typedef struct usage_gap {
    int64_t now_step;
    uint64_t outside;
    uint32_t count;
    usage_gap_account accounts[USAGE_GAP_ACCOUNTS + 1];
} usage_gap;

typedef struct usage_gap_sums {
    const usage_gap_account *account;
    bool sampled;
    uint32_t last_ppm;
    int64_t last_ms;
    uint64_t used_ppm;
    uint64_t unexplained_ppm;
    uint64_t no_account_ppm;
} usage_gap_sums;

typedef struct usage_gaps {
    ports_kfs_t state;
    int64_t now_ms;
    usage_owners *owners;
    usage_gap *gap;
    char *text;
    size_t text_bytes;
    char *rows;
    size_t rows_bytes;
    uint64_t line;
    usage_answer answer;
    usage_limit limit;
    usage_limit last;
    usage_gap_sums sums;
    core_buf_t table;
} usage_gaps;

void usage_gap_start(usage_gap *gap, int64_t now_ms);
const usage_gap_account *usage_gap_account_of(usage_gap *gap, const char *name);
bool usage_gap_answer(usage_gap *gap, const char *account, const usage_answer *answer);
void usage_gap_sample(const usage_gap *gap, usage_gap_sums *sums, const usage_limit *limit);

usage_gaps_rc usage_gaps_run(usage_gaps *gaps);

#endif
