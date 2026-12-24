#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwfold.h"
#include "tools/hwmeter/hwparts.h"

enum { FUZZ_LEVELS = 4, FUZZ_NUMBERS = 2 * FUZZ_LEVELS + 2 };

static hwparts_level fuzz_levels[FUZZ_LEVELS];
static int64_t fuzz_numbers[FUZZ_NUMBERS];
static hwfold fuzz_fold;
static hwline fuzz_line;
static hwline fuzz_out;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwparts_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void hwparts_fuzz_split(hwparts *parts) {
    uint32_t count = 1u + (uint32_t)((uint64_t)fuzz_numbers[0] % FUZZ_LEVELS);
    for (uint32_t index = 0; index < count; index++) {
        int64_t limit = fuzz_numbers[2u + 2u * index];
        fuzz_levels[index] = (hwparts_level){limit, hwparts_room(limit, fuzz_numbers[3u + 2u * index])};
    }
    if (!hwparts_split(fuzz_levels, count, fuzz_numbers[1], parts)) {
        hwparts_fuzz_require(parts->size == HWLINE_UNKNOWN && parts->free == HWLINE_UNKNOWN && !parts->bent);
        return;
    }
    hwparts_fuzz_require(parts->free >= 0 && parts->free <= parts->size);
    hwparts_fuzz_require((parts->ours < 0) == (fuzz_numbers[1] < 0) && (parts->ours < 0) == (parts->others < 0));
    hwparts_fuzz_require(parts->ours < 0 || parts->size - parts->ours - parts->free == parts->others);
}

static void hwparts_fuzz_add(const hwparts *parts, uint32_t span_ms) {
    memset(&fuzz_line, 0, sizeof fuzz_line);
    fuzz_line.fold = HWLINE_FOLD_ONE;
    fuzz_line.span_ms = span_ms;
    fuzz_line.value[HWLINE_MEM_SIZE] = parts->size;
    fuzz_line.value[HWLINE_MEM_OURS] = parts->ours;
    fuzz_line.value[HWLINE_MEM_OTHERS] = parts->others;
    fuzz_line.value[HWLINE_MEM_FREE] = parts->free;
    (void)hwfold_add(&fuzz_fold, &fuzz_line);
}

static void hwparts_fuzz_between(void) {
    hwparts_fuzz_require(hwfold_line(&fuzz_fold, HWLINE_FOLD_MEAN, &fuzz_out));
    for (uint32_t index = 0; index < HWLINE_VALUES; index++) {
        int64_t mean = fuzz_out.value[index];
        const hwfold_column *column = &fuzz_fold.column[index];
        int64_t slack = index == HWLINE_MEM_OTHERS ? 2 : 0;
        hwparts_fuzz_require(mean >= column->least && mean - slack <= column->most);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hwfold_begin(&fuzz_fold);
    while (size >= sizeof fuzz_numbers + sizeof(uint32_t)) {
        hwparts parts;
        uint32_t span_ms = 0;
        memcpy(fuzz_numbers, data, sizeof fuzz_numbers);
        memcpy(&span_ms, data + sizeof fuzz_numbers, sizeof span_ms);
        data += sizeof fuzz_numbers + sizeof span_ms;
        size -= sizeof fuzz_numbers + sizeof span_ms;
        hwparts_fuzz_split(&parts);
        hwparts_fuzz_add(&parts, span_ms);
    }
    if (fuzz_fold.seen > 0u) {
        hwparts_fuzz_between();
    }
    return 0;
}
