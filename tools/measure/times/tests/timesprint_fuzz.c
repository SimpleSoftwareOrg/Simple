#include <stdlib.h>

#include "tools/measure/times/timesprint.h"

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool count_lines(void *context, const char *text, size_t length) {
    uint64_t *lines = context;
    fuzz_require(length > 0 && text[length - 1u] == '\n');
    *lines += 1u;
    return true;
}

static uint64_t fuzz_print(const uint8_t *data, size_t size, bool taps) {
    uint64_t lines = 0;
    timesprint print = {.write = count_lines, .context = &lines, .taps = taps};
    size_t first = size / 3u;
    fuzz_require(timesprint_take(&print, data, first));
    fuzz_require(timesprint_take(&print, data + first, size - first));
    timesprint_end(&print);
    fuzz_require(print.rows == lines);
    fuzz_require((print.rows + print.others) * TIMEROW_BYTES + print.skipped == size);
    return print.rows + print.others;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_require(fuzz_print(data, size, false) == fuzz_print(data, size, true));
    return 0;
}
