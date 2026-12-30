#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evfollow/tests/evfollow_fuzz_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    return evfollow_fuzz_run(data, size) ? 0 : 1;
}
