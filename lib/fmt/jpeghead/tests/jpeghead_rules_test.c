#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"

enum {
    JPEGHEAD_RULES_CAP = 512,
    JPEGHEAD_RULES_OFF_APP0_END = 20,
    JPEGHEAD_RULES_OFF_DQT = 20,
    JPEGHEAD_RULES_OFF_DHT = 89,
    JPEGHEAD_RULES_OFF_SOF0 = 111,
    JPEGHEAD_RULES_OFF_SOS = 130,
    JPEGHEAD_RULES_OFF_DATA = 144,
    JPEGHEAD_RULES_OFF_EOI = 148
};

static uint8_t jpeghead_rules_buf[JPEGHEAD_RULES_CAP];

static const uint8_t JPEGHEAD_RULES_SOF0[150] = {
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

static const uint8_t JPEGHEAD_RULES_SOF2[170] = {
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
    0xFF, 0xDD, 0x00, 0x04, 0x00, 0x04,
    0xFF, 0xC2, 0x00, 0x11, 0x08, 0x00, 0x03, 0x00, 0x02, 0x03,
    0x01, 0x22, 0x00, 0x02, 0x12, 0x00, 0x03, 0x21, 0x00,
    0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
    0x00, 0x00, 0x00,
    0x12, 0xFF, 0xD0, 0x34,
    0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x3F, 0x00,
    0x56, 0xFF, 0x00, 0x78,
    0xFF, 0xD9
};

static jpeghead_info_t jpeghead_rules_poison(void) {
    jpeghead_info_t info;
    info.width = 999u;
    info.height = 888u;
    info.progressive = true;
    return info;
}

static void jpeghead_rules_expect_fail(ctest_t *test, const uint8_t *bytes, size_t length,
                                       jpeghead_rc_t expected) {
    jpeghead_info_t info = jpeghead_rules_poison();
    jpeghead_rc_t status = jpeghead_read(bytes, length, &info);
    CHECK_EQ_I64(test, status, expected);
    CHECK_EQ_U64(test, info.width, 0);
    CHECK_EQ_U64(test, info.height, 0);
    CHECK(test, !info.progressive);
}

static size_t jpeghead_rules_insert(size_t offset, const uint8_t *part, size_t part_len) {
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, offset);
    memcpy(jpeghead_rules_buf + offset, part, part_len);
    size_t tail_len = sizeof JPEGHEAD_RULES_SOF0 - offset;
    memcpy(jpeghead_rules_buf + offset + part_len, JPEGHEAD_RULES_SOF0 + offset, tail_len);
    return offset + part_len + tail_len;
}

static void jpeghead_rules_codes_base_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, JPEGHEAD_OK, 0);
    CHECK_EQ_I64(test, JPEGHEAD_ARG, 1);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_LENGTH, 2);
    CHECK_EQ_I64(test, JPEGHEAD_TRUNCATED, 3);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_SOI, 4);
    CHECK_EQ_I64(test, JPEGHEAD_MISSING_EOI, 5);
    CHECK_EQ_I64(test, JPEGHEAD_TRAILING_DATA, 6);
    CHECK_EQ_I64(test, JPEGHEAD_TOO_MANY_FILL, 7);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_SEGMENT_LENGTH, 8);
    CHECK_EQ_I64(test, JPEGHEAD_PRIVATE_DATA, 9);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_MARKER, 10);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_APP0, 11);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_DRI, 12);
    CHECK_EQ_I64(test, JPEGHEAD_DUPLICATE_FRAME, 13);
    CHECK_EQ_I64(test, JPEGHEAD_MISSING_FRAME, 14);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_FRAME, 15);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_WIDTH, 16);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_HEIGHT, 17);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_PRECISION, 18);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_COMPONENTS, 19);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_SAMPLING, 20);
    CHECK_EQ_I64(test, JPEGHEAD_MISSING_TABLES, 21);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_SCAN, 22);
    CHECK_EQ_I64(test, JPEGHEAD_TOO_MANY_SCANS, 23);
    CHECK_EQ_I64(test, JPEGHEAD_MISSING_SCAN, 24);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_RESTART, 25);
}

static void jpeghead_rules_codes_extra_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, JPEGHEAD_MISSING_APP0, 26);
    CHECK_EQ_I64(test, JPEGHEAD_DUPLICATE_APP0, 27);
    CHECK_EQ_I64(test, JPEGHEAD_APP0_ORDER, 28);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_DQT, 29);
    CHECK_EQ_I64(test, JPEGHEAD_BAD_DHT, 30);
    CHECK_EQ_I64(test, JPEGHEAD_EMPTY_SCAN, 31);
}

static void jpeghead_rules_accepts_sof0(ctest_t *test) {
    jpeghead_info_t info = jpeghead_rules_poison();
    jpeghead_rc_t status = jpeghead_read(JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0, &info);
    CHECK_EQ_I64(test, status, JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
    CHECK(test, !info.progressive);
}

static void jpeghead_rules_accepts_sof2(ctest_t *test) {
    jpeghead_info_t info = jpeghead_rules_poison();
    jpeghead_rc_t status = jpeghead_read(JPEGHEAD_RULES_SOF2, sizeof JPEGHEAD_RULES_SOF2, &info);
    CHECK_EQ_I64(test, status, JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 2);
    CHECK_EQ_U64(test, info.height, 3);
    CHECK(test, info.progressive);
}

static void jpeghead_rules_refuses_null_args(ctest_t *test) {
    jpeghead_info_t info = jpeghead_rules_poison();
    CHECK_EQ_I64(test, jpeghead_read(JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0, NULL),
                 JPEGHEAD_ARG);
    CHECK_EQ_I64(test, jpeghead_read(NULL, sizeof JPEGHEAD_RULES_SOF0, &info), JPEGHEAD_ARG);
    CHECK_EQ_U64(test, info.width, 0);
    CHECK_EQ_U64(test, info.height, 0);
    CHECK(test, !info.progressive);
}

static void jpeghead_rules_refuses_bad_soi_and_eoi(ctest_t *test) {
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[1] = 0xD7;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_SOI);
    static const uint8_t leading_fill[68] = {0xFF, 0xFF, 0xD8};
    jpeghead_rules_expect_fail(test, leading_fill, sizeof leading_fill, JPEGHEAD_BAD_SOI);
    jpeghead_rules_expect_fail(test, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0 - 2u,
                               JPEGHEAD_MISSING_EOI);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[sizeof JPEGHEAD_RULES_SOF0] = 0x00;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0 + 1u,
                               JPEGHEAD_TRAILING_DATA);
}

static void jpeghead_rules_refuses_bad_app0(ctest_t *test) {
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[9] = 0x58;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_APP0);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[18] = 0x01;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_APP0);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[19] = 0x01;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_APP0);
    static const uint8_t long_app0[19] = {
        0xFF, 0xE0, 0x00, 0x11, 0x4A, 0x46, 0x49, 0x46, 0x00,
        0x01, 0x02, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00
    };
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, 2);
    memcpy(jpeghead_rules_buf + 2, long_app0, sizeof long_app0);
    memcpy(jpeghead_rules_buf + 21, JPEGHEAD_RULES_SOF0 + 20, sizeof JPEGHEAD_RULES_SOF0 - 20);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0 + 1u,
                               JPEGHEAD_BAD_APP0);
}

static void jpeghead_rules_refuses_private_data_markers(ctest_t *test) {
    for (uint32_t marker = 0xE1u; marker <= 0xEFu; marker++) {
        uint8_t segment[4] = {0xFF, (uint8_t)marker, 0x00, 0x02};
        size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_APP0_END, segment, sizeof segment);
        jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_PRIVATE_DATA);
    }
    uint8_t comment[4] = {0xFF, 0xFE, 0x00, 0x02};
    size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_APP0_END, comment, sizeof comment);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_PRIVATE_DATA);
}

static void jpeghead_rules_refuses_disallowed_markers(ctest_t *test) {
    static const uint8_t disallowed[8] = {0x00, 0x01, 0xC1, 0xC3, 0xD8, 0xDC, 0xDE, 0xF0};
    for (size_t index = 0; index < sizeof disallowed; index++) {
        uint8_t segment[4] = {0xFF, disallowed[index], 0x00, 0x02};
        size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_APP0_END, segment, sizeof segment);
        jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_BAD_MARKER);
    }
}

static void jpeghead_rules_checks_dri_and_restarts(ctest_t *test) {
    static const uint8_t bad_dri[5] = {0xFF, 0xDD, 0x00, 0x03, 0x00};
    size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_APP0_END, bad_dri, sizeof bad_dri);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_BAD_DRI);
    static const uint8_t rst_data[2] = {0xFF, 0xD0};
    total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_DATA, rst_data, sizeof rst_data);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_BAD_RESTART);
    total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_APP0_END, rst_data, sizeof rst_data);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_BAD_RESTART);
    static const uint8_t dri_zero[6] = {0xFF, 0xDD, 0x00, 0x04, 0x00, 0x00};
    size_t tail = sizeof JPEGHEAD_RULES_SOF0 - JPEGHEAD_RULES_OFF_DATA;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_APP0_END);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_APP0_END, dri_zero, sizeof dri_zero);
    memcpy(jpeghead_rules_buf + 26u, JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_APP0_END,
           JPEGHEAD_RULES_OFF_DATA - JPEGHEAD_RULES_OFF_APP0_END);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DATA + 6u, rst_data, sizeof rst_data);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DATA + 8u,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_DATA, tail);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf,
                               sizeof JPEGHEAD_RULES_SOF0 + 8u, JPEGHEAD_BAD_RESTART);
}

static void jpeghead_rules_accepts_all_restarts_with_dri(ctest_t *test) {
    static const uint8_t dri_on[6] = {0xFF, 0xDD, 0x00, 0x04, 0x00, 0x01};
    uint8_t restarts[16];
    for (uint32_t index = 0; index < 8u; index++) {
        restarts[index * 2u] = 0xFF;
        restarts[(index * 2u) + 1u] = (uint8_t)(0xD0u + index);
    }
    size_t mid = JPEGHEAD_RULES_OFF_DATA - JPEGHEAD_RULES_OFF_APP0_END;
    size_t tail = sizeof JPEGHEAD_RULES_SOF0 - JPEGHEAD_RULES_OFF_DATA;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_APP0_END);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_APP0_END, dri_on, sizeof dri_on);
    memcpy(jpeghead_rules_buf + 26u, JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_APP0_END, mid);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DATA + 6u, restarts, sizeof restarts);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DATA + 22u,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_DATA, tail);
    jpeghead_info_t info = jpeghead_rules_poison();
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_rules_buf,
                                     sizeof JPEGHEAD_RULES_SOF0 + 22u, &info), JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
}

static void jpeghead_rules_checks_frame_fields(ctest_t *test) {
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOF0 + 4u] = 12;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_PRECISION);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOF0 + 9u] = 4;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_COMPONENTS);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOF0 + 16u] = 4;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_COMPONENTS);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOF0 + 11u] = 0x31;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_SAMPLING);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOF0 + 11u] = 0x10;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_SAMPLING);
}

static void jpeghead_rules_checks_frame_count_and_length(ctest_t *test) {
    size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_SOF0,
                                         JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_SOF0, 19);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_DUPLICATE_FRAME);
    size_t after_sof = sizeof JPEGHEAD_RULES_SOF0 - JPEGHEAD_RULES_OFF_SOS;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_SOF0);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOF0,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_SOS, after_sof);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0 - 19u,
                               JPEGHEAD_MISSING_FRAME);
    static const uint8_t short_sof[7] = {0xFF, 0xC0, 0x00, 0x05, 0x08, 0x00, 0x01};
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_SOF0);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOF0, short_sof, sizeof short_sof);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOF0 + 7u,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_SOS, after_sof);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0 - 12u,
                               JPEGHEAD_BAD_FRAME);
}

static void jpeghead_rules_checks_tables_and_scan(ctest_t *test) {
    size_t from_dht = sizeof JPEGHEAD_RULES_SOF0 - JPEGHEAD_RULES_OFF_DHT;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_DQT);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DQT,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_DHT, from_dht);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, JPEGHEAD_RULES_OFF_DQT + from_dht,
                               JPEGHEAD_MISSING_TABLES);
    size_t from_sof = sizeof JPEGHEAD_RULES_SOF0 - JPEGHEAD_RULES_OFF_SOF0;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_DHT);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_DHT,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_SOF0, from_sof);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, JPEGHEAD_RULES_OFF_DHT + from_sof,
                               JPEGHEAD_MISSING_TABLES);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_SOS);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOS,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_EOI, 2);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, JPEGHEAD_RULES_OFF_SOS + 2u,
                               JPEGHEAD_MISSING_SCAN);
}

static void jpeghead_rules_refuses_second_sof0_scan(ctest_t *test) {
    static const uint8_t extra_sos[15] = {
        0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
        0x00, 0x3F, 0x00, 0x11
    };
    size_t total = jpeghead_rules_insert(JPEGHEAD_RULES_OFF_EOI, extra_sos, sizeof extra_sos);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, total, JPEGHEAD_TOO_MANY_SCANS);
}

static void jpeghead_rules_refuses_bad_sos_dup_component(ctest_t *test) {
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOS + 9u] = 0x01;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_SCAN);
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, sizeof JPEGHEAD_RULES_SOF0);
    jpeghead_rules_buf[JPEGHEAD_RULES_OFF_SOS + 9u] = 0x04;
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, sizeof JPEGHEAD_RULES_SOF0,
                               JPEGHEAD_BAD_SCAN);
    static const uint8_t short_sos[5] = {0xFF, 0xDA, 0x00, 0x03, 0x01};
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_SOS);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOS, short_sos, sizeof short_sos);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_SOS + 5u,
           JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_DATA, 6);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf, JPEGHEAD_RULES_OFF_SOS + 11u,
                               JPEGHEAD_BAD_SCAN);
}

static void jpeghead_rules_refuses_fill_before_restart_in_scan(ctest_t *test) {
    static const uint8_t dri_on[6] = {0xFF, 0xDD, 0x00, 0x04, 0x00, 0x01};
    static const uint8_t fill_rst[3] = {0xFF, 0xFF, 0xD0};
    size_t scan_pos = JPEGHEAD_RULES_OFF_DATA + 1u;
    size_t mid = scan_pos - JPEGHEAD_RULES_OFF_APP0_END;
    size_t tail = sizeof JPEGHEAD_RULES_SOF0 - scan_pos;
    memcpy(jpeghead_rules_buf, JPEGHEAD_RULES_SOF0, JPEGHEAD_RULES_OFF_APP0_END);
    memcpy(jpeghead_rules_buf + JPEGHEAD_RULES_OFF_APP0_END, dri_on, sizeof dri_on);
    memcpy(jpeghead_rules_buf + 26u, JPEGHEAD_RULES_SOF0 + JPEGHEAD_RULES_OFF_APP0_END, mid);
    memcpy(jpeghead_rules_buf + scan_pos + 6u, fill_rst, sizeof fill_rst);
    memcpy(jpeghead_rules_buf + scan_pos + 9u, JPEGHEAD_RULES_SOF0 + scan_pos, tail);
    jpeghead_rules_expect_fail(test, jpeghead_rules_buf,
                               sizeof JPEGHEAD_RULES_SOF0 + 9u, JPEGHEAD_BAD_RESTART);
}

CTEST_SUITE("jpeghead_rules",
    {"jpeghead_rules_codes_base_pinned", jpeghead_rules_codes_base_pinned},
    {"jpeghead_rules_codes_extra_pinned", jpeghead_rules_codes_extra_pinned},
    {"jpeghead_rules_accepts_sof0", jpeghead_rules_accepts_sof0},
    {"jpeghead_rules_accepts_sof2", jpeghead_rules_accepts_sof2},
    {"jpeghead_rules_refuses_null_args", jpeghead_rules_refuses_null_args},
    {"jpeghead_rules_refuses_bad_soi_and_eoi", jpeghead_rules_refuses_bad_soi_and_eoi},
    {"jpeghead_rules_refuses_bad_app0", jpeghead_rules_refuses_bad_app0},
    {"jpeghead_rules_refuses_private_data_markers", jpeghead_rules_refuses_private_data_markers},
    {"jpeghead_rules_refuses_disallowed_markers", jpeghead_rules_refuses_disallowed_markers},
    {"jpeghead_rules_checks_dri_and_restarts", jpeghead_rules_checks_dri_and_restarts},
    {"jpeghead_rules_accepts_all_restarts_with_dri", jpeghead_rules_accepts_all_restarts_with_dri},
    {"jpeghead_rules_checks_frame_fields", jpeghead_rules_checks_frame_fields},
    {"jpeghead_rules_checks_frame_count_and_length", jpeghead_rules_checks_frame_count_and_length},
    {"jpeghead_rules_checks_tables_and_scan", jpeghead_rules_checks_tables_and_scan},
    {"jpeghead_rules_refuses_second_sof0_scan", jpeghead_rules_refuses_second_sof0_scan},
    {"jpeghead_rules_refuses_bad_sos_dup_component", jpeghead_rules_refuses_bad_sos_dup_component},
    {"jpeghead_rules_refuses_fill_before_restart_in_scan",
     jpeghead_rules_refuses_fill_before_restart_in_scan})
