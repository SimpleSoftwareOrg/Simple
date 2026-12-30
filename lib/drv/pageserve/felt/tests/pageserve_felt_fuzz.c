#include <stdlib.h>
#include <string.h>

#include "lib/drv/pageserve/felt/pageserve_felt.h"

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static pageserve_felt felt;
    unsigned char bytes[TIMEROW_BYTES];
    pageserve_felt_read((webhead_bytes){.bytes = data, .len = size}, &felt);
    fuzz_require(felt.count <= PAGESERVE_FELT_TAPS);
    for (uint32_t index = 0; index < felt.count; index++) {
        timerow row = timetap_row(&felt.taps[index]);
        timetap found;
        timerow_seal_as(&row, TIMEROW_LAYOUT_TAP);
        memcpy(bytes, &row, sizeof bytes);
        fuzz_require(timetap_read(bytes, &found) && found.drawn_ms <= PAGESERVE_FELT_LONGEST_MS);
    }
    return 0;
}
