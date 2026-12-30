#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/itemup/tests/itemup_world.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static itemup_world_counts counts;
    if (itemup_world_run(data, size, &counts) != NULL) abort();
    return 0;
}
