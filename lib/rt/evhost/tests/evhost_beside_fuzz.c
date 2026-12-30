#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/evhost/tests/beside_kit.h"

enum { STEPS_MOST = 256 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!beside_play(data, size < STEPS_MOST ? size : STEPS_MOST)) abort();
    return 0;
}
