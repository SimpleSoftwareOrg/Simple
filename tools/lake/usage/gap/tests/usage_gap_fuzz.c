#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/gap/usage_gap.h"

enum { FUZZ_ROW_BYTES = 4, FUZZ_ROWS = 24, FUZZ_ACCOUNTS = 3, FUZZ_POINT_PPM = 10000 };

typedef struct fuzz_answer {
    uint32_t account;
    int64_t step;
} fuzz_answer;

static const char *const fuzz_names[FUZZ_ACCOUNTS] = {"", "amber", "birch"};
static usage_gap fuzz_gap;
static usage_answer fuzz_row;
static usage_limit fuzz_limit;
static fuzz_answer fuzz_answers[FUZZ_ROWS];
static size_t fuzz_count;
static usage_gap_sums fuzz_expected;

static void expect(bool holds) {
    if (!holds) abort();
}

static int64_t first_step(void) {
    return fuzz_gap.now_step - USAGE_GAP_STEPS + 1;
}

static void add_answer(const uint8_t *bytes) {
    uint32_t account = bytes[0] / 2u % FUZZ_ACCOUNTS;
    int64_t span = fuzz_gap.now_step + 8;
    fuzz_row.time_from = USAGE_TIME_OF_RECORD;
    fuzz_row.time_ms = (bytes[1] % 4u == 0 ? first_step() - 8 + bytes[2] : span - bytes[2]) * USAGE_GAP_STEP_MS + bytes[3];
    fuzz_answers[fuzz_count].account = account;
    fuzz_answers[fuzz_count].step = fuzz_row.time_ms / USAGE_GAP_STEP_MS;
    fuzz_count++;
    expect(usage_gap_answer(&fuzz_gap, fuzz_names[account], &fuzz_row));
}

static bool answered(uint32_t account, int64_t from, int64_t until) {
    size_t index;
    for (index = 0; index < fuzz_count; index++) {
        const fuzz_answer *answer = &fuzz_answers[index];
        if (answer->account == account && answer->step >= from && answer->step <= until) return true;
    }
    return false;
}

static void expect_rise(int64_t before_ms, uint32_t before_ppm) {
    int64_t from = (before_ms - 3 * USAGE_GAP_STEP_MS) / USAGE_GAP_STEP_MS;
    int64_t until = fuzz_limit.time_ms / USAGE_GAP_STEP_MS;
    uint32_t rise = fuzz_limit.used_ppm > before_ppm ? fuzz_limit.used_ppm - before_ppm : 0;
    if (fuzz_limit.used_ppm + FUZZ_POINT_PPM <= before_ppm) rise = fuzz_limit.used_ppm;
    if (from < first_step() || until > fuzz_gap.now_step) return;
    fuzz_expected.used_ppm += rise;
    if (answered(1, from, until)) return;
    fuzz_expected.unexplained_ppm += rise;
    if (answered(0, from, until)) fuzz_expected.no_account_ppm += rise;
}

static void add_samples(const uint8_t *data, size_t rows, usage_gap_sums *sums) {
    size_t row;
    for (row = 0; row < rows; row++) {
        const uint8_t *bytes = data + row * FUZZ_ROW_BYTES;
        int64_t before_ms = fuzz_limit.time_ms;
        uint32_t before_ppm = fuzz_limit.used_ppm;
        if (bytes[0] % 2u == 0) continue;
        fuzz_limit.time_ms += 1 + (bytes[1] == 255 ? USAGE_GAP_STEPS - 300 : bytes[1] % 16) * (int64_t)USAGE_GAP_STEP_MS;
        fuzz_limit.used_ppm = bytes[2] * 4000u + bytes[3];
        usage_gap_sample(&fuzz_gap, sums, &fuzz_limit);
        if (fuzz_expected.sampled) expect_rise(before_ms, before_ppm);
        fuzz_expected.sampled = true;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t rows = size / FUZZ_ROW_BYTES < FUZZ_ROWS ? size / FUZZ_ROW_BYTES : FUZZ_ROWS;
    usage_gap_sums sums;
    size_t row;
    memset(&sums, 0, sizeof sums);
    memset(&fuzz_expected, 0, sizeof fuzz_expected);
    fuzz_count = 0;
    usage_gap_start(&fuzz_gap, INT64_C(1700000400000));
    for (row = 0; row < rows; row++) {
        if (data[row * FUZZ_ROW_BYTES] % 2u == 0) add_answer(data + row * FUZZ_ROW_BYTES);
    }
    sums.account = usage_gap_account_of(&fuzz_gap, fuzz_names[1]);
    expect(sums.account != NULL && fuzz_gap.count <= FUZZ_ACCOUNTS);
    fuzz_limit.used_known = true;
    fuzz_limit.time_ms = (size % 2 == 0 ? first_step() - 8 : fuzz_gap.now_step - 200) * USAGE_GAP_STEP_MS;
    add_samples(data, rows, &sums);
    expect(sums.used_ppm == fuzz_expected.used_ppm && sums.unexplained_ppm == fuzz_expected.unexplained_ppm);
    expect(sums.no_account_ppm == fuzz_expected.no_account_ppm);
    return 0;
}
