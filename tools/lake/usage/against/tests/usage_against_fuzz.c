#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/usage/against/usage_against.h"

enum { FUZZ_GROUPS = 1024, FUZZ_FIRST_DAY = 20458 };

static const uint64_t fuzz_limit = UINT64_C(10000000000000);
static slotindex fuzz_index;
static usage_against_group fuzz_groups[FUZZ_GROUPS];
static usage_against fuzz_against;

static void expect(bool holds) {
    if (!holds) abort();
}

static size_t count_lines(const uint8_t *data, size_t size) {
    size_t lines = 0;
    size_t place;
    for (place = 0; place < size; place++) {
        if (data[place] == '\n') lines++;
    }
    return lines;
}

static void check_groups(size_t lines) {
    uint32_t slot;
    uint32_t kind;
    expect(fuzz_against.count <= 2u * lines);
    for (slot = 0; slot < fuzz_against.count; slot++) {
        const usage_against_side *theirs = &fuzz_groups[slot].theirs;
        for (kind = 0; kind < USAGE_AGAINST_KINDS; kind++) {
            expect(theirs->tokens[kind] <= fuzz_limit);
            if ((theirs->known & (1u << kind)) == 0) expect(theirs->tokens[kind] == 0);
        }
    }
}

static void fuzz_theirs(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    memset(&fuzz_against, 0, sizeof fuzz_against);
    fuzz_against.first_day = FUZZ_FIRST_DAY;
    fuzz_against.index = &fuzz_index;
    fuzz_against.groups = fuzz_groups;
    fuzz_against.capacity = FUZZ_GROUPS;
    expect(usage_against_start(&fuzz_against));
    if (usage_against_theirs(&fuzz_against, text) == USAGE_AGAINST_OK) check_groups(count_lines(data, size));
}

static uint64_t read_u64(const uint8_t *bytes) {
    uint64_t value = 0;
    size_t place;
    for (place = 0; place < 8; place++) value |= (uint64_t)bytes[place] << (place * 8u);
    return value;
}

static void fuzz_ppm(const uint8_t *data, size_t size) {
    uint64_t ours;
    uint64_t theirs;
    uint64_t gap;
    uint64_t ppm = 0;
    bool valid;
    if (size < 16) return;
    ours = read_u64(data) % (fuzz_limit + 1);
    theirs = read_u64(data + 8) % (fuzz_limit + 1);
    valid = usage_against_ppm(ours, theirs, &ppm);
    expect(valid == !(theirs == 0 && ours != 0));
    if (!valid) return;
    gap = ours > theirs ? ours - theirs : theirs - ours;
    expect((ppm <= USAGE_AGAINST_FITS_PPM) == (gap * 20 <= theirs));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if ((data[0] & 1u) == 0) {
        fuzz_theirs(data + 1, size - 1);
    } else {
        fuzz_ppm(data + 1, size - 1);
    }
    return 0;
}
