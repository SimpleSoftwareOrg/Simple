#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/measureout/tests/measureframe_kit.h"

static unsigned char fuzz_frame[MEASUREFRAME_MOST_BYTES];
static unsigned char fuzz_again[MEASUREFRAME_MOST_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool fuzz_read(const unsigned char *frame, uint32_t len) {
    measureframe_record record;
    uint32_t again = 0;
    if (measureframe_read(frame, len, &record) != MEASUREFRAME_OK) {
        fuzz_require(record.entry == NULL && record.bytes == NULL && record.len == 0u && record.time_us == 0);
        return false;
    }
    fuzz_require(measureframe_write(fuzz_again, &again, &record) == MEASUREFRAME_OK);
    fuzz_require(again == len && memcmp(fuzz_again, frame, len) == 0);
    return true;
}

static uint32_t fuzz_good(uint8_t choice) {
    const measureframe_record record = measureframe_kit_record(choice % MEASUREFRAME_KIT_ENTRIES, choice / MEASUREFRAME_KIT_ENTRIES % 2u != 0u);
    uint32_t len = 0;
    fuzz_require(measureframe_write(fuzz_frame, &len, &record) == MEASUREFRAME_OK);
    return len;
}

static void fuzz_changed(const uint8_t *data, size_t size) {
    uint32_t len = fuzz_good(data[0]);
    fuzz_require(fuzz_read(fuzz_frame, len));
    for (size_t place = 1; place + 2u < size; place += 3u) {
        size_t where = ((size_t)data[place] << 8 | data[place + 1u]) % len;
        fuzz_frame[where] = data[place + 2u];
    }
    (void)fuzz_read(fuzz_frame, len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size <= UINT32_MAX) (void)fuzz_read(data, (uint32_t)size);
    if (size > 0u) fuzz_changed(data, size);
    return 0;
}
