#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/reqtime/row/timerow.h"

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_sealed(timerow row, core_str_t name) {
    unsigned char bytes[TIMEROW_BYTES];
    timerow found;
    row.kind = row.kind % (TIMEROW_KINDS - 1) + 1;
    row.ended = row.ended % (TIMEROW_ENDS - 1) + 1;
    row.failed &= 1u;
    timerow_name(&row, name);
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof bytes);
    fuzz_require(timerow_read(bytes, &found));
    fuzz_require(memcmp(&found, &row, sizeof row) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    timerow row;
    if (size < TIMEROW_BYTES) return 0;
    if (timerow_read(data, &row)) {
        fuzz_require(row.name_bytes <= TIMEROW_NAME_BYTES);
        fuzz_require(memcmp(&row, data, sizeof row) == 0);
    }
    memcpy(&row, data, sizeof row);
    fuzz_sealed(row, (core_str_t){(const char *)data + TIMEROW_BYTES, size - TIMEROW_BYTES});
    return 0;
}
