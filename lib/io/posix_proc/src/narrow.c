#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_proc/posix_proc.h"

enum { PPROC_INT32_TOP_BIT = 0x40000000, PPROC_INT32_RADIX = 2 };

bool pproc_int32_of(int64_t value, int32_t *out) {
    if (out == NULL || value < -INT32_MAX || value > INT32_MAX) {
        return false;
    }
    int64_t rest = value < 0 ? -value : value;
    int32_t built = 0;
    for (int32_t bit = PPROC_INT32_TOP_BIT; bit > 0; bit /= PPROC_INT32_RADIX) {
        if (rest >= bit) {
            rest -= bit;
            built += bit;
        }
    }
    *out = value < 0 ? -built : built;
    return true;
}
