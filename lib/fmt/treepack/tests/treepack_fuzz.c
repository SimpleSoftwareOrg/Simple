#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/treepack/tests/treepack_fuzz_run.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    treepack_fuzz_run(data, size);
    return 0;
}
