#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/reqtime/row/timelife.h"

static void fuzz_life_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_life_sealed(timelife life, core_str_t digest) {
    static unsigned char bytes[TIMEROW_BYTES];
    static timelife found;
    static timerow request;
    static timerow row;
    life.kind = life.kind % (TIMELIFE_KINDS - 1) + 1;
    life.ended = life.ended % (TIMEROW_ENDS - 1) + 1;
    timelife_digits(life.host, digest);
    timelife_digits(life.application, digest);
    timelife_digits(life.before, digest);
    row = timelife_row(&life);
    timerow_seal_as(&row, TIMEROW_LAYOUT_LIFE);
    memcpy(bytes, &row, sizeof bytes);
    fuzz_life_require(timelife_read(bytes, &found));
    fuzz_life_require(memcmp(&found, &row, sizeof row) == 0);
    fuzz_life_require(!timerow_read(bytes, &request));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static timelife life;
    if (size < TIMEROW_BYTES) return 0;
    if (timelife_read(data, &life)) {
        size_t digits = timelife_text(life.host).len;
        fuzz_life_require(digits == 0 || digits == TIMELIFE_DIGITS);
        fuzz_life_require(memcmp(&life, data, sizeof life) == 0);
    }
    memcpy(&life, data, sizeof life);
    fuzz_life_sealed(life, (core_str_t){(const char *)data + TIMEROW_BYTES, size - TIMEROW_BYTES});
    return 0;
}
