#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwturn.h"

enum { FUZZ_LEVELS = 3, FUZZ_GIVENS = 2, FUZZ_KINDS = 8 };

static hwshot fuzz_before;
static hwshot fuzz_after;
static hwline fuzz_line;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwturn_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static int64_t hwturn_fuzz_value(const uint8_t *data, size_t size, size_t place) {
    uint64_t value = 0;
    if (place * sizeof value + sizeof value > size) {
        return place < size ? data[place] : HWLINE_UNKNOWN;
    }
    memcpy(&value, data + place * sizeof value, sizeof value);
    switch (value % FUZZ_KINDS) {
    case 0:
        return HWLINE_UNKNOWN;
    case 1:
        return INT64_MAX;
    case 2:
        return (int64_t)(value >> 1u);
    default:
        return (int64_t)(value >> 40u);
    }
}

static size_t hwturn_fuzz_shot(hwshot *shot, const uint8_t *data, size_t size, size_t place) {
    memset(shot, 0, sizeof *shot);
    shot->levels = FUZZ_LEVELS;
    shot->givens = FUZZ_GIVENS;
    shot->threads.word[0] = 1;
    for (size_t index = 0; index < (size_t)HWREAD_VALUES * FUZZ_LEVELS; index++) {
        shot->level[index / HWREAD_VALUES].value[index % HWREAD_VALUES] = hwturn_fuzz_value(data, size, place++);
    }
    for (size_t index = 0; index < (size_t)HWREAD_VALUES * FUZZ_GIVENS; index++) {
        shot->given[index / HWREAD_VALUES].value[index % HWREAD_VALUES] = hwturn_fuzz_value(data, size, place++);
    }
    return place;
}

static void hwturn_fuzz_parts(hwline_column size) {
    const int64_t *part = &fuzz_line.value[size];
    hwturn_fuzz_require((part[1] < 0) == (part[2] < 0));
    hwturn_fuzz_require(part[1] < 0 || part[0] - part[1] - part[3] == part[2]);
    hwturn_fuzz_require(part[0] < 0 || (part[3] >= 0 && part[3] <= part[0]));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t place = hwturn_fuzz_shot(&fuzz_before, data, size, 0);
    (void)hwturn_fuzz_shot(&fuzz_after, data, size, place);
    fuzz_line.span_ms = 1u + (uint32_t)(size % 5000u);
    hwturn_fuzz_require(hwturn_fill(&fuzz_before, &fuzz_after, &fuzz_line));
    for (size_t column = 0; column < HWLINE_VALUES; column++) {
        hwturn_fuzz_require(fuzz_line.value[column] >= HWLINE_UNKNOWN);
    }
    hwturn_fuzz_parts(HWLINE_CPU_SIZE);
    hwturn_fuzz_parts(HWLINE_MEM_SIZE);
    hwturn_fuzz_parts(HWLINE_SWAP_SIZE);
    hwturn_fuzz_require(fuzz_line.value[HWLINE_CPU_OURS_HELD] <= 1000 && fuzz_line.value[HWLINE_IO_WAIT_OURS] <= 1000);
    return 0;
}
