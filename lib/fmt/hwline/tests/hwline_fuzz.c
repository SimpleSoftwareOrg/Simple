#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/hwline/hwline.h"

static char fuzz_text[HWLINE_LONGEST];
static char fuzz_changed[HWLINE_LONGEST];
static hwline fuzz_line;
static hwline fuzz_made;
static hwline fuzz_zero;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwline_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool hwline_fuzz_read(core_str_t input) {
    core_buf_t into;
    memset(&fuzz_line, 0x5A, sizeof fuzz_line);
    if (!hwline_read(input, &fuzz_line)) {
        hwline_fuzz_require(memcmp(&fuzz_line, &fuzz_zero, sizeof fuzz_line) == 0);
        return false;
    }
    hwline_fuzz_require(core_buf_init(&into, fuzz_text, sizeof fuzz_text));
    hwline_fuzz_require(hwline_write(&into, &fuzz_line));
    hwline_fuzz_require(core_str_eq(core_buf_str(&into), input));
    return true;
}

static uint8_t hwline_fuzz_byte(core_str_t input, size_t place) {
    return place < input.len ? (uint8_t)input.ptr[place] : 0u;
}

static void hwline_fuzz_fill(core_str_t input) {
    memset(&fuzz_made, 0, sizeof fuzz_made);
    fuzz_made.at_ms = INT64_MAX >> (hwline_fuzz_byte(input, 0) & 63u);
    fuzz_made.span_ms = hwline_fuzz_byte(input, 1);
    fuzz_made.seen = hwline_fuzz_byte(input, 2);
    fuzz_made.fold = (hwline_fold)(1u + (hwline_fuzz_byte(input, 3) & 3u));
    fuzz_made.machine_len = 1u;
    fuzz_made.machine[0] = 'm';
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        uint8_t byte = hwline_fuzz_byte(input, 6u + column);
        fuzz_made.value[column] = byte < 64u ? HWLINE_UNKNOWN : INT64_MAX >> (byte & 63u);
    }
}

static void hwline_fuzz_change_one_byte(core_str_t input) {
    core_buf_t into;
    size_t place;
    hwline_fuzz_require(core_buf_init(&into, fuzz_changed, sizeof fuzz_changed));
    hwline_fuzz_require(hwline_write(&into, &fuzz_made));
    hwline_fuzz_require(hwline_fuzz_read(core_buf_str(&into)));
    hwline_fuzz_require(memcmp(&fuzz_line, &fuzz_made, sizeof fuzz_line) == 0);
    place = ((size_t)hwline_fuzz_byte(input, 4) * 5u + hwline_fuzz_byte(input, 1)) % core_buf_len(&into);
    fuzz_changed[place] = (char)hwline_fuzz_byte(input, 5);
    (void)hwline_fuzz_read(core_buf_str(&into));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    (void)hwline_fuzz_read(input);
    hwline_fuzz_fill(input);
    hwline_fuzz_change_one_byte(input);
    return 0;
}
