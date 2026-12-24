#include <stdlib.h>

#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    layoutsheet_walked walked = {0};
    if (!layoutsheet_kit_reads_back((core_str_t){.ptr = (const char *)data, .len = size})) abort();
    if (!layoutsheet_kit_walk(data, size, &walked)) abort();
    return 0;
}
