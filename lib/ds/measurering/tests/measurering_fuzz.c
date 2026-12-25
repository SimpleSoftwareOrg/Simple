#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/measurering/tests/measurering_plain.h"

enum { LEAST = 4, STEP = 3, ACTIONS = 4, READS = 64, ASKED_EACH = 16, MIDDLE = 128, HIGH = 256 };

static measurering_plain g_plain;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add_equal(uint32_t many, uint8_t low, uint8_t high) {
    measurering_plain_row row = {.time_ms = INT64_C(0) + low - MIDDLE, .kind = low, .first = high};
    row.count = (low + UINT32_C(0) + HIGH * high) % (MEASURERING_RECORD_MOST + 1u) & UINT16_MAX;
    for (uint32_t index = 0; index < many && g_plain.count < MEASURERING_PLAIN_ROWS; index++) require(measurering_plain_add(&g_plain, &row));
}

static void act(uint8_t what, uint8_t low, uint8_t high) {
    if (what % ACTIONS == 0) {
        for (uint32_t index = 0; index < low % READS; index++) require(measurering_plain_read(&g_plain));
    } else if (what % ACTIONS == 1) {
        require(measurering_plain_same(&g_plain, UINT64_C(0) + ASKED_EACH * low, INT64_C(0) + high - MIDDLE));
    } else {
        add_equal(what / ACTIONS + 1u, low, high);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < LEAST) return 0;
    require(measurering_plain_begin(&g_plain, UINT32_C(0) + MEASURERING_STORAGE_LEAST + data[0]));
    for (size_t place = 1; size - place >= STEP; place += STEP) act(data[place], data[place + 1], data[place + 2]);
    while (g_plain.awaited <= g_plain.count) require(measurering_plain_read(&g_plain));
    require(measurering_plain_read(&g_plain) && measurering_plain_same(&g_plain, 0, 0));
    return 0;
}
