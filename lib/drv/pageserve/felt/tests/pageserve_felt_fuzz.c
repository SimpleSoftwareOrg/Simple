#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/pageserve/felt/pageserve_felt.h"

enum { FUZZ_TEXT = 256, FUZZ_ODD = 255, FUZZ_STEP = 56 };

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_byte(const uint8_t *data, size_t size, size_t place) {
    return size == 0 ? 0 : data[place % size];
}

static void fuzz_told(const uint8_t *data, size_t size, pageserve_felt *felt) {
    static char text[FUZZ_TEXT];
    uint32_t want[PAGESERVE_FELT_TAPS * TIMETAP_LINKS] = {0};
    size_t numbers = (size_t)felt->count * TIMETAP_LINKS;
    size_t length = 0;
    bool sound = true;
    for (size_t place = 0; place < numbers; place++) {
        uint32_t low = fuzz_byte(data, size, 2u * place);
        uint32_t high = fuzz_byte(data, size, 2u * place + 1u);
        char sign = place % TIMETAP_LINKS == 0 ? ',' : '.';
        if (high == FUZZ_ODD) sign = (char)('0' + low % 10u);
        want[place] = low * (high + 1u) * FUZZ_STEP;
        sound = sound && want[place] <= PAGESERVE_FELT_LONGEST_MS && (place == 0 || high != FUZZ_ODD);
        if (place > 0) text[length++] = sign;
        length += (size_t)snprintf(text + length, sizeof text - length, "%u", want[place]);
    }
    pageserve_felt_links((webhead_bytes){.bytes = (const unsigned char *)text, .len = length}, felt);
    for (size_t place = 0; place < numbers; place++) {
        fuzz_require(felt->taps[place / TIMETAP_LINKS].links_ms[place % TIMETAP_LINKS] == (sound ? want[place] : 0u));
    }
}

static void fuzz_links(const uint8_t *data, size_t size, size_t taps) {
    static const char four[] = "1.0.12.15.140.0.0.171.1.2.3,1.0.12.15.140.0.0.171.1.2.3,1.0.12.15.140.0.0.171.1.2.3,1.0.12.15.140.0.0.171.1.2.3";
    size_t one = (sizeof four - PAGESERVE_FELT_TAPS) / PAGESERVE_FELT_TAPS;
    static pageserve_felt read;
    static pageserve_felt linked;
    bool known = false;
    pageserve_felt_read((webhead_bytes){.bytes = (const unsigned char *)four, .len = taps * (one + 1u) - 1u}, &read);
    fuzz_require(read.count == taps);
    linked = read;
    pageserve_felt_links((webhead_bytes){.bytes = data, .len = size}, &linked);
    for (size_t place = 0; place < taps * TIMETAP_LINKS; place++) {
        uint32_t *link = &linked.taps[place / TIMETAP_LINKS].links_ms[place % TIMETAP_LINKS];
        known = known || *link != 0;
        fuzz_require(*link <= PAGESERVE_FELT_LONGEST_MS);
        *link = 0;
    }
    fuzz_require(!known || size >= taps * 2u * TIMETAP_LINKS - 1u);
    fuzz_require(memcmp(&linked, &read, sizeof read) == 0);
    fuzz_told(data, size, &read);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static pageserve_felt felt;
    unsigned char bytes[TIMEROW_BYTES];
    for (size_t taps = 1; taps <= PAGESERVE_FELT_TAPS; taps++) fuzz_links(data, size, taps);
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
