#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_media/posting_media.h"

static unsigned char pmedia_test_room[9000];
static char pmedia_test_body[9200];

static bool pmedia_test_quota(const char *body, size_t len, posting_media_quota_verdict *verdict) {
    core_str_t text = {body, len};
    return posting_media_parse_quota(text, pmedia_test_room, sizeof pmedia_test_room, verdict);
}

static bool pmedia_test_quota_text(const char *body, posting_media_quota_verdict *verdict) {
    return pmedia_test_quota(body, strlen(body), verdict);
}

static bool pmedia_test_iso(const char *text, int64_t *utc_dest) {
    return posting_media_parse_iso_utc(core_str_from_cstr(text), utc_dest);
}

static size_t pmedia_test_padded_quota(size_t pad_len) {
    static const char lead[] = "{\"pad\":\"";
    static const char tail[] = "\",\"quota_usage\":4,\"config\":{\"quota_total\":8}}";
    size_t cursor = 0;
    memcpy(pmedia_test_body + cursor, lead, sizeof lead - 1);
    cursor += sizeof lead - 1;
    memset(pmedia_test_body + cursor, 'p', pad_len);
    cursor += pad_len;
    memcpy(pmedia_test_body + cursor, tail, sizeof tail - 1);
    cursor += sizeof tail - 1;
    return cursor;
}

static void pmedia_test_quota_reads_fields_from_data_item(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, pmedia_test_quota_text(
        "{\"data\":[{\"quota_usage\":7,\"config\":{\"quota_total\":100}}]}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 1);
    CHECK_EQ_U64(test, verdict.malformed, 0);
    CHECK_EQ_U64(test, verdict.used, 7);
    CHECK_EQ_U64(test, verdict.total, 100);
    CHECK(test, pmedia_test_quota_text(
        "{\"data\":[{\"quota_usage\":7,\"config\":{\"quota_total\":100}},"
        "{\"quota_usage\":8,\"config\":{\"quota_total\":200}}]}", &verdict));
    CHECK_EQ_U64(test, verdict.used, 7);
    CHECK_EQ_U64(test, verdict.total, 100);
}

static void pmedia_test_quota_reads_fields_from_root(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, pmedia_test_quota_text(
        "{\"quota_usage\":5,\"config\":{\"quota_total\":50}}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 1);
    CHECK_EQ_U64(test, verdict.used, 5);
    CHECK_EQ_U64(test, verdict.total, 50);
    CHECK(test, !pmedia_test_quota_text(
        "{\"data\":[{}],\"quota_usage\":5,\"config\":{\"quota_total\":50}}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 0);
    CHECK_EQ_U64(test, verdict.malformed, 1);
}

static void pmedia_test_quota_rejects_missing_fields(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, !pmedia_test_quota_text("{}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"data\":[]}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"data\":[{\"quota_usage\":1}]}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"data\":[{\"config\":{\"quota_total\":2}}]}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"quota_usage\":1}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"config\":{\"quota_total\":2}}", &verdict));
    CHECK(test, !pmedia_test_quota("", 0, &verdict));
    CHECK(test, !pmedia_test_quota_text("not json", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 0);
    CHECK_EQ_U64(test, verdict.malformed, 1);
}

static void pmedia_test_quota_rejects_duplicate_fields(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":1,\"quota_usage\":2,\"config\":{\"quota_total\":3}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":1,\"config\":{\"quota_total\":3,\"quota_total\":4}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"data\":[{\"quota_usage\":1,\"quota_usage\":2,\"config\":{\"quota_total\":3}}]}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"data\":[{\"quota_usage\":1,\"config\":{\"quota_total\":3,\"quota_total\":4}}]}", &verdict));
    CHECK(test, !pmedia_test_quota_text("{\"data\":[],\"data\":[]}", &verdict));
    CHECK_EQ_U64(test, verdict.malformed, 1);
}

static void pmedia_test_quota_accepts_field_maximums(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, pmedia_test_quota_text(
        "{\"quota_usage\":4294967295,\"config\":{\"quota_total\":4294967295}}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 1);
    CHECK_EQ_U64(test, verdict.used, 4294967295);
    CHECK_EQ_U64(test, verdict.total, 4294967295);
}

static void pmedia_test_quota_rejects_out_of_range_and_non_numeric(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":4294967296,\"config\":{\"quota_total\":1}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":1,\"config\":{\"quota_total\":4294967296}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":-1,\"config\":{\"quota_total\":2}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":\"7\",\"config\":{\"quota_total\":2}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":1.5,\"config\":{\"quota_total\":2}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"quota_usage\":null,\"config\":{\"quota_total\":2}}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 0);
    CHECK_EQ_U64(test, verdict.malformed, 1);
}

static void pmedia_test_quota_ignores_nested_fields(ctest_t *test) {
    posting_media_quota_verdict verdict;
    CHECK(test, !pmedia_test_quota_text(
        "{\"wrapper\":{\"quota_usage\":1,\"config\":{\"quota_total\":2}}}", &verdict));
    CHECK(test, !pmedia_test_quota_text(
        "{\"data\":[{\"nested\":{\"quota_usage\":1,\"config\":{\"quota_total\":2}}}]}", &verdict));
    CHECK(test, pmedia_test_quota_text(
        "{\"data\":[{\"quota_usage\":1,\"meta\":{\"quota_total\":9},"
        "\"config\":{\"extra\":{\"quota_total\":99},\"quota_total\":2}}]}", &verdict));
    CHECK_EQ_U64(test, verdict.valid, 1);
    CHECK_EQ_U64(test, verdict.used, 1);
    CHECK_EQ_U64(test, verdict.total, 2);
}

static void pmedia_test_quota_token_room_limit(ctest_t *test) {
    posting_media_quota_verdict verdict;
    size_t body_len = pmedia_test_padded_quota(9000);
    CHECK_EQ_U64(test, sizeof pmedia_test_room, 9000);
    CHECK(test, pmedia_test_quota(pmedia_test_body, body_len, &verdict));
    CHECK_EQ_U64(test, verdict.valid, 1);
    CHECK_EQ_U64(test, verdict.used, 4);
    CHECK_EQ_U64(test, verdict.total, 8);
    body_len = pmedia_test_padded_quota(9001);
    CHECK(test, !pmedia_test_quota(pmedia_test_body, body_len, &verdict));
    CHECK_EQ_U64(test, verdict.valid, 0);
    CHECK_EQ_U64(test, verdict.malformed, 1);
}

static void pmedia_test_iso_accepts_dates_and_offsets(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, pmedia_test_iso("1970-01-01T00:00:00Z", &utc));
    CHECK_EQ_I64(test, utc, 0);
    CHECK(test, pmedia_test_iso("2024-02-29T23:59:59Z", &utc));
    CHECK_EQ_I64(test, utc, 1709251199);
    CHECK(test, pmedia_test_iso("2024-01-01T00:00:00+00:00", &utc));
    CHECK_EQ_I64(test, utc, 1704067200);
    CHECK(test, pmedia_test_iso("2024-01-01T00:00:00+0000", &utc));
    CHECK_EQ_I64(test, utc, 1704067200);
    CHECK(test, pmedia_test_iso("2024-01-01T00:00:00-05:30", &utc));
    CHECK_EQ_I64(test, utc, 1704087000);
    CHECK(test, pmedia_test_iso("2024-01-01T00:00:00+23:59", &utc));
    CHECK_EQ_I64(test, utc, 1703980860);
    CHECK(test, pmedia_test_iso("2024-01-01T00:00:00-2359", &utc));
    CHECK_EQ_I64(test, utc, 1704153540);
    CHECK(test, pmedia_test_iso("2199-12-31T23:59:59Z", &utc));
    CHECK_EQ_I64(test, utc, 7258118399);
}

static void pmedia_test_iso_refuses_calendar_edges(ctest_t *test) {
    int64_t utc = 123;
    CHECK(test, !pmedia_test_iso("2023-02-29T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2100-02-29T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-02-30T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-00-10T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-13-01T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("1969-12-31T23:59:59Z", &utc));
    CHECK(test, !pmedia_test_iso("2200-01-01T00:00:00Z", &utc));
    CHECK_EQ_I64(test, utc, 123);
}

static void pmedia_test_iso_refuses_clock_and_offset_edges(ctest_t *test) {
    int64_t utc = 123;
    CHECK(test, !pmedia_test_iso("2024-01-01T24:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T23:60:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T23:59:60Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00:00:00", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00:00:00+24:00", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00:00:00+05:60", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00:00:00+050", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00:00:00Z ", &utc));
    CHECK_EQ_I64(test, utc, 123);
}

static void pmedia_test_iso_refuses_bad_text_and_null(ctest_t *test) {
    int64_t utc = 7;
    CHECK(test, !posting_media_parse_iso_utc(core_str_from_cstr(""), &utc));
    CHECK(test, !posting_media_parse_iso_utc((core_str_t){NULL, 19}, &utc));
    CHECK(test, !posting_media_parse_iso_utc(core_str_from_cstr("2024-01-01T00:00:00Z"), NULL));
    CHECK(test, !pmedia_test_iso("2024-0a-01T00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01 00:00:00Z", &utc));
    CHECK(test, !pmedia_test_iso("2024-01-01T00-00-00Z", &utc));
    CHECK_EQ_I64(test, utc, 7);
}

static void pmedia_test_u32_accepts_boundaries(ctest_t *test) {
    uint32_t value = 9;
    CHECK(test, posting_media_parse_u32(core_str_from_cstr("0"), &value));
    CHECK_EQ_U64(test, value, 0);
    CHECK(test, posting_media_parse_u32(core_str_from_cstr("4294967295"), &value));
    CHECK_EQ_U64(test, value, 4294967295);
}

static void pmedia_test_u32_refuses_maximum_plus_one_and_bad_text(ctest_t *test) {
    uint32_t value = 19;
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("4294967296"), &value));
    CHECK_EQ_U64(test, value, 19);
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("99999999999999999999"), &value));
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("-1"), &value));
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("+1"), &value));
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr(""), &value));
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("12x"), &value));
    CHECK(test, !posting_media_parse_u32((core_str_t){NULL, 3}, &value));
    CHECK(test, !posting_media_parse_u32(core_str_from_cstr("7"), NULL));
    CHECK_EQ_U64(test, value, 19);
}

static void pmedia_test_container_id_accepts_one_and_31_bytes(ctest_t *test) {
    static const char longest[] = "1234567890123456789012345678901";
    CHECK_EQ_U64(test, strlen(longest), 31);
    CHECK(test, posting_media_container_id("a", 1));
    CHECK(test, posting_media_container_id(longest, 31));
    CHECK(test, posting_media_container_id("AZaz09_-", 8));
    CHECK(test, !posting_media_container_id("a", 0));
    CHECK(test, !posting_media_container_id("12345678901234567890123456789012", 32));
    CHECK(test, !posting_media_container_id(NULL, 1));
}

static void pmedia_test_container_id_refuses_each_byte_class(ctest_t *test) {
    static const unsigned char refused[] = {'/', ' ', '@', ':', '.', '~', '+', '%', 0x00, 0x7f, 0x80, 0xff};
    for (size_t index = 0; index < sizeof refused; index++) {
        char text[3] = {'a', (char)refused[index], 'b'};
        CHECK(test, !posting_media_container_id(text, 3));
    }
}

CTEST_SUITE("posting_media_parse",
            {"quota_reads_fields_from_data_item", pmedia_test_quota_reads_fields_from_data_item},
            {"quota_reads_fields_from_root", pmedia_test_quota_reads_fields_from_root},
            {"quota_rejects_missing_fields", pmedia_test_quota_rejects_missing_fields},
            {"quota_rejects_duplicate_fields", pmedia_test_quota_rejects_duplicate_fields},
            {"quota_accepts_field_maximums", pmedia_test_quota_accepts_field_maximums},
            {"quota_rejects_out_of_range_and_non_numeric", pmedia_test_quota_rejects_out_of_range_and_non_numeric},
            {"quota_ignores_nested_fields", pmedia_test_quota_ignores_nested_fields},
            {"quota_token_room_limit", pmedia_test_quota_token_room_limit},
            {"iso_accepts_dates_and_offsets", pmedia_test_iso_accepts_dates_and_offsets},
            {"iso_refuses_calendar_edges", pmedia_test_iso_refuses_calendar_edges},
            {"iso_refuses_clock_and_offset_edges", pmedia_test_iso_refuses_clock_and_offset_edges},
            {"iso_refuses_bad_text_and_null", pmedia_test_iso_refuses_bad_text_and_null},
            {"u32_accepts_boundaries", pmedia_test_u32_accepts_boundaries},
            {"u32_refuses_maximum_plus_one_and_bad_text", pmedia_test_u32_refuses_maximum_plus_one_and_bad_text},
            {"container_id_accepts_one_and_31_bytes", pmedia_test_container_id_accepts_one_and_31_bytes},
            {"container_id_refuses_each_byte_class", pmedia_test_container_id_refuses_each_byte_class})
