#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jpeghead/jpeghead.h"

enum {
    JPEGHEAD_TBL_CAP = 1024,
    JPEGHEAD_TBL_APP0_LEN = 18,
    JPEGHEAD_TBL_DQT_LEN = 69,
    JPEGHEAD_TBL_DHT_LEN = 22,
    JPEGHEAD_TBL_SOF0_LEN = 19,
    JPEGHEAD_TBL_SOS3_LEN = 14,
    JPEGHEAD_TBL_DATA_LEN = 4,
    JPEGHEAD_TBL_EOI_LEN = 2
};

static uint8_t jpeghead_tbl_buf[JPEGHEAD_TBL_CAP];

static const uint8_t JPEGHEAD_TBL_SOI[2] = {0xFF, 0xD8};
static const uint8_t JPEGHEAD_TBL_EOI[2] = {0xFF, 0xD9};
static const uint8_t JPEGHEAD_TBL_APP0[JPEGHEAD_TBL_APP0_LEN] = {
    0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00,
    0x01, 0x02, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00
};
static const uint8_t JPEGHEAD_TBL_SOF0[JPEGHEAD_TBL_SOF0_LEN] = {
    0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0x01, 0x00, 0x01, 0x03,
    0x01, 0x11, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00
};
static const uint8_t JPEGHEAD_TBL_SOF2[JPEGHEAD_TBL_SOF0_LEN] = {
    0xFF, 0xC2, 0x00, 0x11, 0x08, 0x00, 0x01, 0x00, 0x01, 0x03,
    0x01, 0x11, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00
};
static const uint8_t JPEGHEAD_TBL_SOS3[JPEGHEAD_TBL_SOS3_LEN] = {
    0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
    0x00, 0x3F, 0x00
};
static const uint8_t JPEGHEAD_TBL_DATA[JPEGHEAD_TBL_DATA_LEN] = {0x55, 0xFF, 0x00, 0x11};

static size_t jpeghead_tbl_push(size_t pos, const uint8_t *src, size_t len) {
    memcpy(jpeghead_tbl_buf + pos, src, len);
    return pos + len;
}

static size_t jpeghead_tbl_push_dqt(size_t pos, uint8_t info_byte, size_t body_len) {
    size_t seg_len = 3u + body_len;
    jpeghead_tbl_buf[pos] = 0xFF;
    jpeghead_tbl_buf[pos + 1u] = 0xDB;
    jpeghead_tbl_buf[pos + 2u] = (uint8_t)((seg_len >> 8) & 0xFFu);
    jpeghead_tbl_buf[pos + 3u] = (uint8_t)(seg_len & 0xFFu);
    jpeghead_tbl_buf[pos + 4u] = info_byte;
    memset(jpeghead_tbl_buf + pos + 5u, 0x10, body_len);
    return pos + 5u + body_len;
}

static size_t jpeghead_tbl_push_dht(size_t pos, uint8_t info_byte, size_t symbols) {
    size_t seg_len = 19u + symbols;
    jpeghead_tbl_buf[pos] = 0xFF;
    jpeghead_tbl_buf[pos + 1u] = 0xC4;
    jpeghead_tbl_buf[pos + 2u] = (uint8_t)((seg_len >> 8) & 0xFFu);
    jpeghead_tbl_buf[pos + 3u] = (uint8_t)(seg_len & 0xFFu);
    jpeghead_tbl_buf[pos + 4u] = info_byte;
    memset(jpeghead_tbl_buf + pos + 5u, 0x00, 16u);
    size_t left = symbols;
    for (size_t idx = 0u; idx < 16u && left > 0u; idx++) {
        size_t take = (left > 16u) ? 16u : left;
        jpeghead_tbl_buf[pos + 5u + idx] = (uint8_t)take;
        left -= take;
    }
    memset(jpeghead_tbl_buf + pos + 21u, 0x22, symbols);
    return pos + 21u + symbols;
}

static size_t jpeghead_tbl_push_dqt_bytes(size_t pos, const uint8_t *payload, size_t len) {
    size_t seg_len = 2u + len;
    jpeghead_tbl_buf[pos] = 0xFF;
    jpeghead_tbl_buf[pos + 1u] = 0xDB;
    jpeghead_tbl_buf[pos + 2u] = (uint8_t)((seg_len >> 8) & 0xFFu);
    jpeghead_tbl_buf[pos + 3u] = (uint8_t)(seg_len & 0xFFu);
    if (len > 0u) {
        memcpy(jpeghead_tbl_buf + pos + 4u, payload, len);
    }
    return pos + 4u + len;
}

static size_t jpeghead_tbl_push_dht_bytes(size_t pos, const uint8_t *payload, size_t len) {
    size_t seg_len = 2u + len;
    jpeghead_tbl_buf[pos] = 0xFF;
    jpeghead_tbl_buf[pos + 1u] = 0xC4;
    jpeghead_tbl_buf[pos + 2u] = (uint8_t)((seg_len >> 8) & 0xFFu);
    jpeghead_tbl_buf[pos + 3u] = (uint8_t)(seg_len & 0xFFu);
    if (len > 0u) {
        memcpy(jpeghead_tbl_buf + pos + 4u, payload, len);
    }
    return pos + 4u + len;
}

static size_t jpeghead_tbl_finish_sof0(size_t pos) {
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    return jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, JPEGHEAD_TBL_EOI_LEN);
}

static void jpeghead_tbl_expect_fail(ctest_t *test, size_t len, jpeghead_rc_t expected) {
    jpeghead_info_t info = {99u, 88u, true};
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_tbl_buf, len, &info), expected);
    CHECK_EQ_U64(test, info.width, 0);
    CHECK_EQ_U64(test, info.height, 0);
    CHECK(test, !info.progressive);
}

static void jpeghead_tbl_expect_ok(ctest_t *test, size_t len, bool progressive) {
    jpeghead_info_t info = {99u, 88u, !progressive};
    CHECK_EQ_I64(test, jpeghead_read(jpeghead_tbl_buf, len, &info), JPEGHEAD_OK);
    CHECK_EQ_U64(test, info.width, 1);
    CHECK_EQ_U64(test, info.height, 1);
    CHECK(test, info.progressive == progressive);
}

static void jpeghead_tables_refuses_missing_app0(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_MISSING_APP0);
}

static void jpeghead_tables_refuses_second_app0(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_DUPLICATE_APP0);
}

static void jpeghead_tables_refuses_app0_after_segment(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_APP0_ORDER);
}

static void jpeghead_tables_accepts_dqt_multi_and_16bit(ctest_t *test) {
    uint8_t multi[195];
    multi[0] = 0x00;
    memset(multi + 1u, 0x10, 64u);
    multi[65] = 0x11;
    memset(multi + 66u, 0x20, 128u);
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt_bytes(pos, multi, 194u);
    pos = jpeghead_tbl_push_dqt(pos, 0x02, 64u);
    pos = jpeghead_tbl_push_dqt(pos, 0x13, 128u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_ok(test, pos, false);
}

static void jpeghead_tables_refuses_dqt_bad_lengths(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt_bytes(pos, NULL, 0u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    pos = jpeghead_tbl_push_dqt(20u, 0x00, 63u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    pos = jpeghead_tbl_push_dqt(20u, 0x00, 65u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    pos = jpeghead_tbl_push_dqt(20u, 0x10, 64u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
}

static void jpeghead_tables_refuses_dqt_bad_info_and_dup(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(20u, 0x20, 64u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    pos = jpeghead_tbl_push_dqt(20u, 0x04, 64u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    uint8_t dup_pair[130];
    dup_pair[0] = 0x00;
    memset(dup_pair + 1u, 0x10, 64u);
    dup_pair[65] = 0x00;
    memset(dup_pair + 66u, 0x10, 64u);
    pos = jpeghead_tbl_push_dqt_bytes(20u, dup_pair, 130u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
    pos = jpeghead_tbl_push_dqt(20u, 0x00, 64u);
    pos = jpeghead_tbl_push_dqt(pos, 0x10, 128u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DQT);
}

static void jpeghead_tables_accepts_dht_multi_and_redef(ctest_t *test) {
    uint8_t multi[290];
    multi[0] = 0x00;
    memset(multi + 1u, 0x00, 16u);
    multi[17] = 0x13;
    memset(multi + 18u, 0x10, 16u);
    memset(multi + 34u, 0x33, 256u);
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht_bytes(pos, multi, 290u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 2u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_ok(test, pos, false);
}

static void jpeghead_tables_refuses_dht_bad_lengths(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dht_bytes(pos, NULL, 0u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
    uint8_t short_hdr[16];
    memset(short_hdr, 0x00, sizeof short_hdr);
    pos = jpeghead_tbl_push_dht_bytes(20u, short_hdr, sizeof short_hdr);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
    uint8_t short_syms[19];
    memset(short_syms, 0x00, sizeof short_syms);
    short_syms[1] = 0x03;
    pos = jpeghead_tbl_push_dht_bytes(20u, short_syms, sizeof short_syms);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
    uint8_t extra_byte[19];
    memset(extra_byte, 0x00, sizeof extra_byte);
    extra_byte[1] = 0x01;
    pos = jpeghead_tbl_push_dht_bytes(20u, extra_byte, sizeof extra_byte);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
}

static void jpeghead_tables_refuses_dht_bad_info_and_sum(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dht(20u, 0x20, 1u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
    pos = jpeghead_tbl_push_dht(20u, 0x04, 1u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
    uint8_t over_sum[274];
    memset(over_sum, 0x00, sizeof over_sum);
    memset(over_sum + 1u, 0x10, 15u);
    over_sum[16] = 0x11;
    pos = jpeghead_tbl_push_dht_bytes(20u, over_sum, sizeof over_sum);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DHT);
}

static void jpeghead_tables_refuses_dri_wrong_length(ctest_t *test) {
    static const uint8_t dri_len3[5] = {0xFF, 0xDD, 0x00, 0x03, 0x00};
    static const uint8_t dri_len5[7] = {0xFF, 0xDD, 0x00, 0x05, 0x00, 0x01, 0x00};
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push(20u, dri_len3, sizeof dri_len3);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DRI);
    pos = jpeghead_tbl_push(20u, dri_len5, sizeof dri_len5);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_DRI);
}

static void jpeghead_tables_checks_empty_scan_and_rst_start(ctest_t *test) {
    static const uint8_t dri_on[6] = {0xFF, 0xDD, 0x00, 0x04, 0x00, 0x01};
    static const uint8_t rst_only[2] = {0xFF, 0xD0};
    static const uint8_t fill_end[2] = {0xFF, 0xFF};
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    size_t body = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    body = jpeghead_tbl_push(body, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    size_t eoi_pos = jpeghead_tbl_push(body, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, eoi_pos, JPEGHEAD_EMPTY_SCAN);
    size_t fill_pos = jpeghead_tbl_push(body, fill_end, 2u);
    fill_pos = jpeghead_tbl_push(fill_pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, fill_pos, JPEGHEAD_EMPTY_SCAN);
    pos = jpeghead_tbl_push(pos, dri_on, sizeof dri_on);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    pos = jpeghead_tbl_push(pos, rst_only, sizeof rst_only);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_ok(test, pos, false);
}

static void jpeghead_tables_refuses_sof2_empty_scan(ctest_t *test) {
    static const uint8_t sos1[10] = {
        0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00
    };
    static const uint8_t sos2[11] = {
        0xFF, 0xDA, 0x00, 0x08, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x55
    };
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF2, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, sos1, sizeof sos1);
    pos = jpeghead_tbl_push(pos, sos2, sizeof sos2);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_EMPTY_SCAN);
}

static void jpeghead_tables_refuses_sof0_partial_scan(ctest_t *test) {
    static const uint8_t one_comp[10] = {
        0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3F, 0x00
    };
    static const uint8_t two_comp[12] = {
        0xFF, 0xDA, 0x00, 0x0A, 0x02, 0x01, 0x00, 0x02, 0x00, 0x00, 0x3F, 0x00
    };
    size_t base = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    base = jpeghead_tbl_push(base, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    base = jpeghead_tbl_push_dqt(base, 0x00, 64u);
    base = jpeghead_tbl_push_dht(base, 0x00, 1u);
    base = jpeghead_tbl_push(base, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    size_t pos = jpeghead_tbl_push(base, one_comp, sizeof one_comp);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_SCAN);
    pos = jpeghead_tbl_push(base, two_comp, sizeof two_comp);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_SCAN);
}

static void jpeghead_tables_refuses_scan_before_frame(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_MISSING_FRAME);
}

static void jpeghead_tables_refuses_scan_before_dqt(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_MISSING_TABLES);
}

static void jpeghead_tables_refuses_scan_before_dht(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_SOS3, JPEGHEAD_TBL_SOS3_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_MISSING_TABLES);
}

static void jpeghead_tables_refuses_short_app0(ctest_t *test) {
    static const uint8_t short_app0[18] = {
        0xFF, 0xE0, 0x00, 0x0F, 0x4A, 0x46, 0x49, 0x46, 0x00,
        0x01, 0x02, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00,
        0x00
    };
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    pos = jpeghead_tbl_push(pos, short_app0, sizeof short_app0);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_APP0);
}

static void jpeghead_tables_refuses_first_byte_not_ff(ctest_t *test) {
    size_t pos = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    jpeghead_tbl_buf[0] = 0x00;
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    pos = jpeghead_tbl_push_dqt(pos, 0x00, 64u);
    pos = jpeghead_tbl_push_dht(pos, 0x00, 1u);
    pos = jpeghead_tbl_finish_sof0(pos);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_SOI);
}

static void jpeghead_tables_refuses_scan_zero_and_four_comps(ctest_t *test) {
    static const uint8_t zero_comp[8] = {
        0xFF, 0xDA, 0x00, 0x06, 0x00, 0x00, 0x3F, 0x00
    };
    static const uint8_t four_comp[16] = {
        0xFF, 0xDA, 0x00, 0x0E, 0x04,
        0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00,
        0x00, 0x3F, 0x00
    };
    size_t base = jpeghead_tbl_push(0u, JPEGHEAD_TBL_SOI, 2u);
    base = jpeghead_tbl_push(base, JPEGHEAD_TBL_APP0, JPEGHEAD_TBL_APP0_LEN);
    base = jpeghead_tbl_push_dqt(base, 0x00, 64u);
    base = jpeghead_tbl_push_dht(base, 0x00, 1u);
    size_t pos = jpeghead_tbl_push(base, JPEGHEAD_TBL_SOF2, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, zero_comp, sizeof zero_comp);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_SCAN);
    pos = jpeghead_tbl_push(base, JPEGHEAD_TBL_SOF0, JPEGHEAD_TBL_SOF0_LEN);
    pos = jpeghead_tbl_push(pos, four_comp, sizeof four_comp);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_DATA, JPEGHEAD_TBL_DATA_LEN);
    pos = jpeghead_tbl_push(pos, JPEGHEAD_TBL_EOI, 2u);
    jpeghead_tbl_expect_fail(test, pos, JPEGHEAD_BAD_SCAN);
}

CTEST_SUITE("jpeghead_tables",
    {"jpeghead_tables_refuses_missing_app0", jpeghead_tables_refuses_missing_app0},
    {"jpeghead_tables_refuses_second_app0", jpeghead_tables_refuses_second_app0},
    {"jpeghead_tables_refuses_app0_after_segment", jpeghead_tables_refuses_app0_after_segment},
    {"jpeghead_tables_accepts_dqt_multi_and_16bit", jpeghead_tables_accepts_dqt_multi_and_16bit},
    {"jpeghead_tables_refuses_dqt_bad_lengths", jpeghead_tables_refuses_dqt_bad_lengths},
    {"jpeghead_tables_refuses_dqt_bad_info_and_dup", jpeghead_tables_refuses_dqt_bad_info_and_dup},
    {"jpeghead_tables_accepts_dht_multi_and_redef", jpeghead_tables_accepts_dht_multi_and_redef},
    {"jpeghead_tables_refuses_dht_bad_lengths", jpeghead_tables_refuses_dht_bad_lengths},
    {"jpeghead_tables_refuses_dht_bad_info_and_sum", jpeghead_tables_refuses_dht_bad_info_and_sum},
    {"jpeghead_tables_refuses_dri_wrong_length", jpeghead_tables_refuses_dri_wrong_length},
    {"jpeghead_tables_checks_empty_scan_and_rst_start",
     jpeghead_tables_checks_empty_scan_and_rst_start},
    {"jpeghead_tables_refuses_sof2_empty_scan", jpeghead_tables_refuses_sof2_empty_scan},
    {"jpeghead_tables_refuses_sof0_partial_scan", jpeghead_tables_refuses_sof0_partial_scan},
    {"jpeghead_tables_refuses_scan_before_frame", jpeghead_tables_refuses_scan_before_frame},
    {"jpeghead_tables_refuses_scan_before_dqt", jpeghead_tables_refuses_scan_before_dqt},
    {"jpeghead_tables_refuses_scan_before_dht", jpeghead_tables_refuses_scan_before_dht},
    {"jpeghead_tables_refuses_short_app0", jpeghead_tables_refuses_short_app0},
    {"jpeghead_tables_refuses_first_byte_not_ff", jpeghead_tables_refuses_first_byte_not_ff},
    {"jpeghead_tables_refuses_scan_zero_and_four_comps",
     jpeghead_tables_refuses_scan_zero_and_four_comps})
