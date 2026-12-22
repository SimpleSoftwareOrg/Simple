#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"

enum {
    JPEGHEAD_LIMITS_FILE_MAX = 1048576,
    JPEGHEAD_LIMITS_BUF_SIZE = 1048577,
    JPEGHEAD_LIMITS_FILL_MAX = 16,
    JPEGHEAD_LIMITS_SCANS_MAX = 64,
    JPEGHEAD_LIMITS_DHT_HDR = 17,
    JPEGHEAD_LIMITS_DHT_MAX = 273,
    JPEGHEAD_LIMITS_MAX_SEG_TOTAL = 65537,
    JPEGHEAD_LIMITS_SOF0_DQT_LEN = 23,
    JPEGHEAD_LIMITS_SOF0_H = 116,
    JPEGHEAD_LIMITS_SOF0_W = 118,
    JPEGHEAD_LIMITS_SOF0_EOI = 148
};

static uint8_t jpeghead_limits_buf[JPEGHEAD_LIMITS_BUF_SIZE];

static const uint8_t JPEGHEAD_LIMITS_SOF0[150] = {
    0xFF, 0xD8,
    0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x02, 0x00,
    0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    0xFF, 0xDB, 0x00, 0x43, 0x00,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0xFF, 0xC4, 0x00, 0x14, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00,
    0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0x01, 0x00, 0x01, 0x03,
    0x01, 0x11, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00,
    0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
    0x00, 0x3F, 0x00,
    0x55, 0xFF, 0x00, 0x11,
    0xFF, 0xD9
};

static const uint8_t JPEGHEAD_LIMITS_SOF2_HEAD[130] = {
    0xFF, 0xD8,
    0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x02, 0x00,
    0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    0xFF, 0xDB, 0x00, 0x43, 0x00,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0xFF, 0xC4, 0x00, 0x14, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00,
    0xFF, 0xC2, 0x00, 0x11, 0x08, 0x00, 0x01, 0x00, 0x01, 0x03,
    0x01, 0x11, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00
};

static const uint8_t JPEGHEAD_LIMITS_SCAN[11] = {
    0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x12
};

static jpeghead_info_t jpeghead_limits_poison(void) {
    jpeghead_info_t info;
    info.width = 777u;
    info.height = 666u;
    info.progressive = true;
    return info;
}

static size_t jpeghead_limits_write_dht_table(size_t position, size_t symbol_count) {
    jpeghead_limits_buf[position] = 0x00;
    size_t count_pos = position + 1u;
    memset(jpeghead_limits_buf + count_pos, 0x00, 16u);
    size_t left = symbol_count;
    for (size_t index = 0u; index < 16u && left > 0u; index++) {
        size_t take = (left > 16u) ? 16u : left;
        jpeghead_limits_buf[count_pos + index] = (uint8_t)take;
        left -= take;
    }
    memset(jpeghead_limits_buf + count_pos + 16u, 0x44, symbol_count);
    return position + JPEGHEAD_LIMITS_DHT_HDR + symbol_count;
}

static size_t jpeghead_limits_write_dht_seg(size_t position, size_t total_len) {
    size_t seg_len = total_len - 2u;
    size_t payload = total_len - 4u;
    jpeghead_limits_buf[position] = 0xFF;
    jpeghead_limits_buf[position + 1u] = 0xC4;
    jpeghead_limits_buf[position + 2u] = (uint8_t)((seg_len >> 8) & 0xFFu);
    jpeghead_limits_buf[position + 3u] = (uint8_t)(seg_len & 0xFFu);
    size_t cursor = position + 4u;
    size_t left = payload;
    while (left > JPEGHEAD_LIMITS_DHT_MAX) {
        size_t table_len = (left - JPEGHEAD_LIMITS_DHT_MAX >= JPEGHEAD_LIMITS_DHT_HDR)
                               ? JPEGHEAD_LIMITS_DHT_MAX
                               : (left - JPEGHEAD_LIMITS_DHT_HDR);
        cursor = jpeghead_limits_write_dht_table(cursor, table_len - JPEGHEAD_LIMITS_DHT_HDR);
        left -= table_len;
    }
    cursor = jpeghead_limits_write_dht_table(cursor, left - JPEGHEAD_LIMITS_DHT_HDR);
    return cursor;
}

static size_t jpeghead_limits_build_padded(size_t target_length) {
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, 20);
    size_t position = 20u;
    size_t tail_len = sizeof JPEGHEAD_LIMITS_SOF0 - 20u;
    size_t remaining = target_length - position - tail_len;
    while (remaining > JPEGHEAD_LIMITS_MAX_SEG_TOTAL + 21u) {
        position = jpeghead_limits_write_dht_seg(position, JPEGHEAD_LIMITS_MAX_SEG_TOTAL);
        remaining -= JPEGHEAD_LIMITS_MAX_SEG_TOTAL;
    }
    if (remaining > JPEGHEAD_LIMITS_MAX_SEG_TOTAL) {
        size_t first = remaining - 21u;
        position = jpeghead_limits_write_dht_seg(position, first);
        remaining -= first;
    }
    if (remaining >= 21u) {
        position = jpeghead_limits_write_dht_seg(position, remaining);
    }
    memcpy(jpeghead_limits_buf + position, JPEGHEAD_LIMITS_SOF0 + 20, tail_len);
    return position + tail_len;
}

static size_t jpeghead_limits_build_sof2_scans(uint32_t scan_count) {
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF2_HEAD, sizeof JPEGHEAD_LIMITS_SOF2_HEAD);
    size_t position = sizeof JPEGHEAD_LIMITS_SOF2_HEAD;
    for (uint32_t index = 0; index < scan_count; index++) {
        memcpy(jpeghead_limits_buf + position, JPEGHEAD_LIMITS_SCAN, sizeof JPEGHEAD_LIMITS_SCAN);
        position += sizeof JPEGHEAD_LIMITS_SCAN;
    }
    jpeghead_limits_buf[position] = 0xFF;
    jpeghead_limits_buf[position + 1u] = 0xD9;
    return position + 2u;
}

static size_t jpeghead_limits_build_fill(size_t offset, uint32_t fill_count) {
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, offset);
    memset(jpeghead_limits_buf + offset, 0xFF, fill_count);
    size_t tail_len = sizeof JPEGHEAD_LIMITS_SOF0 - offset;
    memcpy(jpeghead_limits_buf + offset + fill_count, JPEGHEAD_LIMITS_SOF0 + offset, tail_len);
    return offset + fill_count + tail_len;
}

static void jpeghead_limits_constants_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, JPEGHEAD_BYTES_MIN, 1);
    CHECK_EQ_U64(test, JPEGHEAD_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, JPEGHEAD_WIDTH_MAX, 4096);
    CHECK_EQ_U64(test, JPEGHEAD_HEIGHT_MAX, 4096);
    CHECK_EQ_U64(test, JPEGHEAD_FILL_MAX, 16);
    CHECK_EQ_U64(test, JPEGHEAD_SCANS_MAX, 64);
    CHECK_EQ_U64(test, JPEGHEAD_SEGMENT_LEN_MIN, 2);
    CHECK_EQ_U64(test, JPEGHEAD_SEGMENT_LEN_MAX, 65535);
    CHECK_EQ_U64(test, JPEGHEAD_COMPONENTS, 3);
    CHECK_EQ_U64(test, JPEGHEAD_PRECISION_BITS, 8);
    CHECK_EQ_U64(test, JPEGHEAD_APP0_PAYLOAD, 14);
    CHECK_EQ_U64(test, JPEGHEAD_DRI_PAYLOAD, 2);
    CHECK_EQ_U64(test, JPEGHEAD_SOF_PAYLOAD, 15);
    CHECK_EQ_U64(test, JPEGHEAD_DQT_TABLES_MAX, 4);
    CHECK_EQ_U64(test, JPEGHEAD_DQT_BYTES_8, 64);
    CHECK_EQ_U64(test, JPEGHEAD_DQT_BYTES_16, 128);
    CHECK_EQ_U64(test, JPEGHEAD_DHT_TABLES_MAX, 4);
    CHECK_EQ_U64(test, JPEGHEAD_DHT_COUNTS, 16);
    CHECK_EQ_U64(test, JPEGHEAD_DHT_SYMBOLS_MAX, 256);
}

static void jpeghead_limits_length_bounds(ctest_t *test) {
    jpeghead_info_t info = jpeghead_limits_poison();
    CHECK_EQ_I64(test, jpeghead_read(JPEGHEAD_LIMITS_SOF0, 0, &info), JPEGHEAD_BAD_LENGTH);
    CHECK_EQ_U64(test, info.width, 0);
    info = jpeghead_limits_poison();
    CHECK_EQ_I64(test, jpeghead_read(JPEGHEAD_LIMITS_SOF0, 1, &info), JPEGHEAD_TRUNCATED);
    size_t max_len = jpeghead_limits_build_padded(JPEGHEAD_LIMITS_FILE_MAX);
    CHECK_EQ_U64(test, max_len, 1048576);
    info = jpeghead_limits_poison();
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, max_len, &info), JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
    info = jpeghead_limits_poison();
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, JPEGHEAD_LIMITS_BUF_SIZE, &info),
                 JPEGHEAD_BAD_LENGTH);
    CHECK_EQ_U64(test, info.width, 0);
}

static void jpeghead_limits_width_and_height_bounds(ctest_t *test) {
    jpeghead_info_t info = jpeghead_limits_poison();
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, sizeof JPEGHEAD_LIMITS_SOF0);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H] = 0x10;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H + 1u] = 0x00;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_W] = 0x10;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_W + 1u] = 0x00;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 4096);
    CHECK_EQ_U64(test, info.height, 4096);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H + 1u] = 0x01;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_HEIGHT);
    CHECK_EQ_U64(test, info.height, 0);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H] = 0x00;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H + 1u] = 0x00;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_HEIGHT);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_H + 1u] = 0x01;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_W + 1u] = 0x01;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_WIDTH);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_W] = 0x00;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_W + 1u] = 0x00;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_WIDTH);
}

static void jpeghead_limits_segment_length_bounds(ctest_t *test) {
    jpeghead_info_t info = jpeghead_limits_poison();
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, sizeof JPEGHEAD_LIMITS_SOF0);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_DQT_LEN - 1u] = 0x00;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_DQT_LEN] = 0x01;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_SEGMENT_LENGTH);
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, sizeof JPEGHEAD_LIMITS_SOF0);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_DQT_LEN] = 0x02;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_BAD_DQT);
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, sizeof JPEGHEAD_LIMITS_SOF0);
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_DQT_LEN - 1u] = 0xFF;
    jpeghead_limits_buf[JPEGHEAD_LIMITS_SOF0_DQT_LEN] = 0xFF;
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, sizeof JPEGHEAD_LIMITS_SOF0, &info),
                 JPEGHEAD_TRUNCATED);
    memcpy(jpeghead_limits_buf, JPEGHEAD_LIMITS_SOF0, 20);
    size_t position = jpeghead_limits_write_dht_seg(20u, JPEGHEAD_LIMITS_MAX_SEG_TOTAL);
    size_t tail_len = sizeof JPEGHEAD_LIMITS_SOF0 - 20u;
    memcpy(jpeghead_limits_buf + position, JPEGHEAD_LIMITS_SOF0 + 20, tail_len);
    info = jpeghead_limits_poison();
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, position + tail_len, &info),
                 JPEGHEAD_OK);
}

static void jpeghead_limits_fill_byte_bounds(ctest_t *test) {
    jpeghead_info_t info = jpeghead_limits_poison();
    size_t total = jpeghead_limits_build_fill(20, JPEGHEAD_LIMITS_FILL_MAX);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_OK);
    total = jpeghead_limits_build_fill(20, JPEGHEAD_LIMITS_FILL_MAX + 1u);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_TOO_MANY_FILL);
    CHECK_EQ_U64(test, info.width, 0);
    total = jpeghead_limits_build_fill(JPEGHEAD_LIMITS_SOF0_EOI, JPEGHEAD_LIMITS_FILL_MAX);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_OK);
    total = jpeghead_limits_build_fill(JPEGHEAD_LIMITS_SOF0_EOI, JPEGHEAD_LIMITS_FILL_MAX + 1u);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_TOO_MANY_FILL);
}

static void jpeghead_limits_sof2_scan_bounds(ctest_t *test) {
    jpeghead_info_t info = jpeghead_limits_poison();
    size_t total = jpeghead_limits_build_sof2_scans(JPEGHEAD_LIMITS_SCANS_MAX);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_OK);
    CHECK(test, info.progressive);
    total = jpeghead_limits_build_sof2_scans(JPEGHEAD_LIMITS_SCANS_MAX + 1u);
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_limits_buf, total, &info), JPEGHEAD_TOO_MANY_SCANS);
    CHECK_EQ_U64(test, info.width, 0);
    CHECK(test, !info.progressive);
}

CTEST_SUITE("jpeghead_limits",
    {"jpeghead_limits_constants_are_pinned", jpeghead_limits_constants_are_pinned},
    {"jpeghead_limits_length_bounds", jpeghead_limits_length_bounds},
    {"jpeghead_limits_width_and_height_bounds", jpeghead_limits_width_and_height_bounds},
    {"jpeghead_limits_segment_length_bounds", jpeghead_limits_segment_length_bounds},
    {"jpeghead_limits_fill_byte_bounds", jpeghead_limits_fill_byte_bounds},
    {"jpeghead_limits_sof2_scan_bounds", jpeghead_limits_sof2_scan_bounds})
