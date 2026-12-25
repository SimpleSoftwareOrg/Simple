#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/crew/examples/01/packcount.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool is_enough_and_not_too_much(uint64_t things, uint64_t each, uint64_t packs) {
    uint64_t before = packs - 1u;
    if (packs == 0 || things == 0) return packs == 0 && things == 0;
    if (before > UINT64_MAX / each || before * each >= things) return false;
    return things - before * each <= each;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t words[2] = {0, 0};
    uint64_t packs = 0;
    bool counted;
    memcpy(words, data, size < sizeof words ? size : sizeof words);
    counted = packcount(words[0], words[1], &packs);
    if (counted != (words[1] != 0)) abort();
    if (counted && !is_enough_and_not_too_much(words[0], words[1], packs)) abort();
    return 0;
}
