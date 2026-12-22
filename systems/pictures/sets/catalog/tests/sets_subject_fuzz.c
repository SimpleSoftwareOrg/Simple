#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/pictures/sets/catalog/sets_subject.h"

enum { SETS_SUBJECT_FUZZ_INPUT = 1 + SETS_SUBJECT_BYTES };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void sets_subject_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool sets_subject_fuzz_wanted(uint8_t kind, const uint8_t *subject) {
    bool wanted = (kind == 2 || kind == 3) && subject[4] >= 1 && subject[4] <= 8;
    for (uint32_t place = 5; place < SETS_SUBJECT_BYTES; place++) {
        if (subject[place] != 0) wanted = false;
    }
    return wanted;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t input[SETS_SUBJECT_FUZZ_INPUT] = {0};
    if (size > 0) memcpy(input, data, size < sizeof input ? size : sizeof input);
    uint8_t kind = (uint8_t)(input[0] & 3u);
    sets_span span = {0};
    bool read = sets_subject_read(kind, input + 1, &span);
    sets_subject_fuzz_require(read == sets_subject_fuzz_wanted(kind, input + 1));
    if (!read) return 0;
    uint8_t built[SETS_SUBJECT_BYTES];
    sets_subject_fuzz_require(sets_subject_build(kind, &span, built));
    sets_subject_fuzz_require(memcmp(built, input + 1, sizeof built) == 0);
    return 0;
}
