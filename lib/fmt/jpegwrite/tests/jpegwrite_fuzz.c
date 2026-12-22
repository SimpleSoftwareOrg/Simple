#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jpeghead/jpeghead.h"
#include "lib/fmt/jpegwrite/jpegwrite.h"
#include "lib/fmt/jpegwrite/tests/jpegwrite_decoder.h"

enum {
    JPEGWRITE_FUZZ_OUT_CAP = 65536,
    JPEGWRITE_FUZZ_CANARY = 64,
    JPEGWRITE_FUZZ_ROW_MAX = 4096 * 3
};

static jpegwrite_work_t jpegwrite_fuzz_work;
static jpegwrite_dec_state_t jpegwrite_fuzz_dec;
static uint8_t jpegwrite_fuzz_out[JPEGWRITE_FUZZ_OUT_CAP + JPEGWRITE_FUZZ_CANARY];
static uint8_t jpegwrite_fuzz_row[JPEGWRITE_FUZZ_ROW_MAX];

static uint32_t jpegwrite_fuzz_pick_dim(uint8_t selector, uint8_t other) {
    if (selector == 0u) {
        return 0u;
    }
    if (selector == 255u) {
        return 4097u;
    }
    if (selector == 254u && other <= 2u) {
        return 4096u;
    }
    return 1u + (uint32_t)(selector % 40u);
}

static size_t jpegwrite_fuzz_pick_cap(uint8_t low, uint8_t high) {
    size_t raw = ((size_t)high << 8) | (size_t)low;
    return raw % JPEGWRITE_FUZZ_OUT_CAP;
}

static void jpegwrite_fuzz_fill_row(uint32_t width, uint32_t row,
                                    const uint8_t *data, size_t size) {
    size_t row_bytes = (size_t)width * 3u;
    for (size_t idx = 0u; idx < row_bytes; idx++) {
        size_t pos = (idx + ((size_t)row * 17u)) % size;
        jpegwrite_fuzz_row[idx] = (uint8_t)(data[pos] ^ (uint8_t)(row + idx));
    }
}

static void jpegwrite_fuzz_check_canaries(size_t capacity) {
    for (size_t idx = 0u; idx < JPEGWRITE_FUZZ_CANARY; idx++) {
        if (jpegwrite_fuzz_out[capacity + idx] != 0xC3u) {
            abort();
        }
    }
}

static void jpegwrite_fuzz_verify_ok(uint32_t width, uint32_t height, size_t length) {
    jpeghead_info_t info;
    if (jpeghead_read(jpegwrite_fuzz_out, length, &info) != JPEGHEAD_OK) {
        abort();
    }
    if (info.width != width || info.height != height || info.progressive) {
        abort();
    }
    if (jpegwrite_dec_decode(&jpegwrite_fuzz_dec, jpegwrite_fuzz_out,
                             length, NULL) != JPEGWRITE_DEC_OK) {
        abort();
    }
    if (jpegwrite_fuzz_dec.stats.width != width || jpegwrite_fuzz_dec.stats.height != height) {
        abort();
    }
}

static jpegwrite_rc_t jpegwrite_fuzz_feed(uint32_t width, uint32_t height,
                                          const uint8_t *data, size_t size) {
    jpegwrite_rc_t status = JPEGWRITE_OK;
    for (uint32_t row = 0u; row < height; row++) {
        jpegwrite_fuzz_fill_row(width, row, data, size);
        status = jpegwrite_row(&jpegwrite_fuzz_work, jpegwrite_fuzz_row);
        if (status != JPEGWRITE_OK) {
            return status;
        }
    }
    return JPEGWRITE_OK;
}

static void jpegwrite_fuzz_check_outcome(jpegwrite_rc_t status, jpegwrite_rc_t end_status,
                                         size_t capacity, size_t length) {
    if (status != JPEGWRITE_OK && end_status != status) {
        abort();
    }
    if (status == JPEGWRITE_OK && end_status != JPEGWRITE_OK
        && end_status != JPEGWRITE_BUFFER_TOO_SMALL) {
        abort();
    }
    if (end_status == JPEGWRITE_OK) {
        if (length > capacity) {
            abort();
        }
    } else if (length != 0u) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 6u) {
        return 0;
    }
    uint32_t width = jpegwrite_fuzz_pick_dim(data[0], data[1]);
    uint32_t height = jpegwrite_fuzz_pick_dim(data[1], data[0]);
    uint32_t quality = (uint32_t)(data[2] % 103u);
    size_t capacity = jpegwrite_fuzz_pick_cap(data[3], data[4]);
    memset(jpegwrite_fuzz_out + capacity, 0xC3, JPEGWRITE_FUZZ_CANARY);
    jpegwrite_request_t req = {width, height, quality, jpegwrite_fuzz_out, capacity};
    jpegwrite_rc_t status = jpegwrite_begin(&jpegwrite_fuzz_work, &req);
    if (status == JPEGWRITE_OK) {
        status = jpegwrite_fuzz_feed(width, height, data + 5u, size - 5u);
    }
    size_t length = 0u;
    jpegwrite_rc_t end_status = jpegwrite_end(&jpegwrite_fuzz_work, &length);
    jpegwrite_fuzz_check_canaries(capacity);
    jpegwrite_fuzz_check_outcome(status, end_status, capacity, length);
    if (end_status == JPEGWRITE_OK) {
        jpegwrite_fuzz_verify_ok(width, height, length);
    }
    return 0;
}
