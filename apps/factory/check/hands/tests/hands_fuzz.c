#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/check/hands/hands.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static hands_list fz_list;
static char fz_back[HANDS_POOL_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t back_len = 0u;
    if (data == NULL || size > sizeof fz_back) return 0;
    if (hands_read_list((const char *)data, size, &fz_list) == HANDS_READ_OK) {
        if (!hands_write_list(&fz_list, fz_back, sizeof fz_back, &back_len)) abort();
        if (back_len != size || memcmp(fz_back, data, size) != 0) abort();
    }
    return 0;
}
