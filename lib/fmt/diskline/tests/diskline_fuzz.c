#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/diskline/diskline.h"

static char fuzz_out[DISKLINE_MAX + 1];
static diskline fuzz_item;
static diskline fuzz_again;
static diskline fuzz_zero;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void diskline_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void diskline_fuzz_roundtrip(core_str_t input) {
    core_buf_t into;
    diskline_fuzz_require(core_buf_init(&into, fuzz_out, sizeof fuzz_out));
    diskline_fuzz_require(diskline_write(&into, &fuzz_item));
    diskline_fuzz_require(core_str_eq(core_buf_str(&into), input));
    memset(&fuzz_again, 0x5A, sizeof fuzz_again);
    diskline_fuzz_require(diskline_read(core_buf_str(&into), &fuzz_again));
    diskline_fuzz_require(memcmp(&fuzz_item, &fuzz_again, sizeof fuzz_item) == 0);
}

static void diskline_fuzz_scan(core_str_t input) {
    core_str_t rest = input;
    core_str_t piece = {NULL, 0};
    size_t seen = 0;
    while (diskline_next(&rest, &piece)) {
        diskline_fuzz_require(piece.len > 0u);
        diskline_fuzz_require(piece.ptr == input.ptr + seen);
        diskline_fuzz_require(piece.len <= input.len - seen);
        seen += piece.len;
        if (diskline_read(piece, &fuzz_item)) {
            diskline_fuzz_roundtrip(piece);
        } else {
            diskline_fuzz_require(memcmp(&fuzz_item, &fuzz_zero, sizeof fuzz_item) == 0);
        }
    }
    diskline_fuzz_require(seen == input.len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    if (diskline_read(input, &fuzz_item)) {
        diskline_fuzz_roundtrip(input);
    } else {
        diskline_fuzz_require(memcmp(&fuzz_item, &fuzz_zero, sizeof fuzz_item) == 0);
    }
    diskline_fuzz_scan(input);
    return 0;
}
