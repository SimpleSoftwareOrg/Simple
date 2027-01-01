#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/pageserve/felt/pageserve_felt.h"

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_links(const uint8_t *data, size_t size) {
    static const char one[] = "1.0.12.15.140.0.0.171.1.2.3";
    static pageserve_felt read;
    static pageserve_felt linked;
    bool known = false;
    pageserve_felt_read((webhead_bytes){.bytes = (const unsigned char *)one, .len = sizeof one - 1u}, &read);
    linked = read;
    pageserve_felt_links((webhead_bytes){.bytes = data, .len = size}, &linked);
    for (uint32_t link = 0; link < TIMETAP_LINKS; link++) {
        known = known || linked.taps[0].links_ms[link] != 0;
        fuzz_require(linked.taps[0].links_ms[link] <= PAGESERVE_FELT_LONGEST_MS);
    }
    fuzz_require(!known || size >= 2u * TIMETAP_LINKS - 1u);
    memset(linked.taps[0].links_ms, 0, sizeof linked.taps[0].links_ms);
    fuzz_require(memcmp(&linked, &read, sizeof read) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static pageserve_felt felt;
    unsigned char bytes[TIMEROW_BYTES];
    fuzz_links(data, size);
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
