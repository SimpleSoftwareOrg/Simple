#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/testrows/tests/testrows_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    testrows_kit_try(TESTROWS_COMPILER, data, size);
    return 0;
}
