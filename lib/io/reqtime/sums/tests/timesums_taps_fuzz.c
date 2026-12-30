#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/reqtime/sums/timesums.h"

enum { NEAR_DAYS = 3, NUMBERS = 8 };

static const int64_t DAY_US = INT64_C(86400000000);
static const int64_t BEGIN_US = INT64_C(1799971200000000);

static timesums sums;

static void fuzz_taps_require(bool holds) {
    if (!holds) abort();
}

static int64_t near(uint64_t drawn) {
    return BEGIN_US + (int64_t)(drawn % NEAR_DAYS) * DAY_US + (int64_t)(drawn / NEAR_DAYS % NUMBERS);
}

static void take(const uint8_t *bytes) {
    timerow row;
    timetap tap;
    memcpy(&row, bytes, sizeof row);
    memcpy(&tap, bytes, sizeof tap);
    row.name_bytes = 0;
    memset(row.name, 0, sizeof row.name);
    row.began_us = near((uint64_t)row.began_us);
    tap.told_us = near((uint64_t)tap.told_us);
    tap.kind = tap.kind % (TIMETAP_KINDS - 1) + 1;
    tap.ended = tap.ended % (TIMETAP_ENDS - 1) + 1;
    for (uint32_t index = 0; index < TIMETAP_REQUESTS; index++) tap.numbers[index] = near((uint64_t)tap.numbers[index]);
    if ((row.mark & 1u) == 0) timesums_add(&sums, &row);
    if ((row.mark & 1u) != 0) timesums_tap(&sums, &tap);
}

static void holds_together(const timesums_taps *taps) {
    uint64_t classed = 0;
    for (uint32_t index = 0; index < TIMESUMS_CLASSES; index++) classed += taps->classes[index];
    fuzz_taps_require(classed + taps->failed + taps->left <= taps->count);
    fuzz_taps_require(taps->count - taps->failed - taps->left - classed <= taps->unknown);
    fuzz_taps_require(taps->unknown <= taps->count - taps->failed - taps->left && taps->slow <= taps->count);
    fuzz_taps_require(taps->server_us <= taps->known_us);
    fuzz_taps_require(timesums_taps_most(taps, 50) <= timesums_taps_most(taps, 95));
    fuzz_taps_require(timesums_taps_most(taps, 95) <= taps->worst_us);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&sums, 0, sizeof sums);
    for (size_t place = 0; size - place >= TIMEROW_BYTES; place += TIMEROW_BYTES) take(data + place);
    for (uint32_t index = 0; index < TIMESUMS_DAYS; index++) holds_together(&sums.days[index].taps);
    return 0;
}
