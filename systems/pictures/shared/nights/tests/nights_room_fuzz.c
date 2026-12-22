#include <stdlib.h>
#include <string.h>

#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { FUZZ_STEPS = 400, FUZZ_NIGHTS = 200, FUZZ_TODAY = 100, FUZZ_DAYS = 200 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static int64_t fuzz_end[FUZZ_NIGHTS + 1];
static bool fuzz_accepted[FUZZ_NIGHTS + 1];

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_step(const uint8_t *data) {
    uint32_t night = data[0] % FUZZ_NIGHTS + 1u;
    int64_t day = data[1] % FUZZ_DAYS;
    if (data[2] % 8 == 0) {
        nights_bench_name(night, "x");
        return;
    }
    if (fuzz_end[night] == 0) fuzz_end[night] = day + 1;
    nights_bench_event(night, fuzz_end[night]);
    if (nights_bench_night(night) != NULL) fuzz_accepted[night] = true;
}

static void fuzz_check(void) {
    for (uint32_t night = 1; night <= FUZZ_NIGHTS; night++) {
        if (fuzz_accepted[night] && fuzz_end[night] > FUZZ_TODAY) fuzz_require(nights_bench_night(night) != NULL);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    nights_bench_open();
    memset(fuzz_end, 0, sizeof fuzz_end);
    memset(fuzz_accepted, 0, sizeof fuzz_accepted);
    nights_bench_tick(FUZZ_TODAY);
    for (uint32_t step = 0; step < FUZZ_STEPS && (size_t)(step + 1) * 3 <= size; step++) fuzz_step(data + (size_t)step * 3);
    fuzz_check();
    return 0;
}
