#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwjudge.h"

enum { FUZZ_LINES = 24, FUZZ_ORIGIN_MS = 100000, FUZZ_STEP = 3 };

static hwline fuzz_line;
static char fuzz_text[FUZZ_LINES * HWLINE_LONGEST];
static char fuzz_rows[1024];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void judge_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

__attribute__((noinline)) static void judge_fuzz_truth(core_str_t text) {
    char again[256];
    core_buf_t into;
    hwtruth truth;
    hwtruth second;
    if (hwtruth_read(text, &truth)) {
        judge_fuzz_require(core_buf_init(&into, again, sizeof again) && hwtruth_write(&into, &truth));
        judge_fuzz_require(hwtruth_read((core_str_t){again, core_buf_len(&into) - 1u}, &second));
        judge_fuzz_require(truth.kind == second.kind && memcmp(truth.number, second.number, sizeof truth.number) == 0);
    }
}

static core_str_t judge_fuzz_lines(const uint8_t *data, size_t size) {
    core_buf_t into;
    int64_t at_ms = FUZZ_ORIGIN_MS;
    judge_fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    for (size_t place = 0; place + FUZZ_STEP <= size && place / FUZZ_STEP < FUZZ_LINES; place += FUZZ_STEP) {
        memset(&fuzz_line, 0, sizeof fuzz_line);
        fuzz_line.span_ms = 1000u + (data[place] > 250u ? 3000u : 0u);
        at_ms += fuzz_line.span_ms + (data[place] < 3u ? 1000 : data[place] % 8);
        fuzz_line.at_ms = at_ms;
        fuzz_line.seen = 1;
        fuzz_line.fold = HWLINE_FOLD_ONE;
        fuzz_line.machine[0] = 'a';
        fuzz_line.machine_len = 1;
        fuzz_line.value[HWLINE_CPU_OURS] = data[place + 1u] == 0u ? HWLINE_UNKNOWN : (int64_t)data[place + 1u] << (data[place + 2u] % 40u);
        judge_fuzz_require(hwline_write(&into, &fuzz_line));
    }
    return core_buf_str(&into);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static hwtruth truth;
    truth = (hwtruth){HWTRUTH_CPU, {FUZZ_ORIGIN_MS + 7000, FUZZ_ORIGIN_MS + 7200, FUZZ_ORIGIN_MS + 12200, 1u + (size > 0u ? data[0] : 0u)}};
    core_str_t raw = {(const char *)data, size};
    hwjudge_result result = hwjudge_step(judge_fuzz_lines(data, size), &truth, &fuzz_line);
    core_buf_t rows;
    judge_fuzz_truth(raw);
    judge_fuzz_require(result.verdict != HWJUDGE_GOOD || (result.off_mille <= 50 && result.moved > 0));
    judge_fuzz_require(result.verdict != HWJUDGE_OFF || result.off_mille >= 50);
    judge_fuzz_require(core_buf_init(&rows, fuzz_rows, sizeof fuzz_rows));
    (void)hwjudge_all(raw, raw, &fuzz_line, &rows);
    return 0;
}
