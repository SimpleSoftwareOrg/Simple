#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/reqtime/row/timetap.h"

static void fuzz_tap_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_tap_sealed(timetap tap) {
    static unsigned char bytes[TIMEROW_BYTES];
    static timetap found;
    static timerow request;
    static timerow row;
    tap.kind = tap.kind % (TIMETAP_KINDS - 1) + 1;
    tap.ended = tap.ended % (TIMETAP_ENDS - 1) + 1;
    row = timetap_row(&tap);
    timerow_seal_as(&row, TIMEROW_LAYOUT_TAP);
    memcpy(bytes, &row, sizeof bytes);
    fuzz_tap_require(timetap_read(bytes, &found));
    fuzz_tap_require(memcmp(&found, &row, sizeof row) == 0);
    fuzz_tap_require(!timerow_read(bytes, &request));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static timetap tap;
    if (size < TIMEROW_BYTES) return 0;
    if (timetap_read(data, &tap)) {
        fuzz_tap_require(tap.kind > 0 && tap.kind < TIMETAP_KINDS && tap.ended > 0 && tap.ended < TIMETAP_ENDS);
        fuzz_tap_require(memcmp(&tap, data, sizeof tap) == 0);
    }
    memcpy(&tap, data, sizeof tap);
    fuzz_tap_sealed(tap);
    return 0;
}
