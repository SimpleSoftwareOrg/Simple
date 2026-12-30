#include <stdlib.h>

#include "lib/view/pageblocks/holds/pageblocks_holds.h"

enum { HOLDS_FUZZ_LIMIT = 4096 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > HOLDS_FUZZ_LIMIT) return 0;
    static blockpage_page page;
    page = (blockpage_page){0};
    core_str_t holds = {.ptr = (const char *)data, .len = size};
    (void)pageblocks_holds_read(holds, &page);
    return 0;
}
