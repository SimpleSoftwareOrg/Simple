#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_test_work;

static bool reviews_answer_test_open_body(const char *body) {
    memset(&reviews_answer_test_work, 0, sizeof reviews_answer_test_work);
    return reviews_answer_reader_open(&reviews_answer_test_work.reader, core_str_from_cstr(body));
}

static void reviews_answer_test_sat_add(ctest_t *test) {
    CHECK_EQ_U64(test, reviews_answer_sat_add(0, 0), 0);
    CHECK_EQ_U64(test, reviews_answer_sat_add(50, 1), 51);
    CHECK_EQ_U64(test, reviews_answer_sat_add(40000, 30000), 65535);
    CHECK_EQ_U64(test, reviews_answer_sat_add(65535, 1), 65535);
}

static void reviews_answer_test_thread_hash(ctest_t *test) {
    static const uint8_t expected[32] = {
        0xb5, 0x6e, 0xf3, 0x53, 0x67, 0x24, 0xfe, 0x6c, 0xc7, 0x68, 0xae, 0xaf, 0xa3, 0x4f, 0x48, 0x70,
        0xe5, 0x39, 0xeb, 0xa1, 0x69, 0x50, 0xb5, 0xd2, 0x2d, 0x42, 0x2b, 0x90, 0x8a, 0x91, 0x62, 0x23
    };
    uint8_t out[SOURCES_HASH_BYTES];
    CHECK(test, reviews_answer_thread_hash(core_str_from_cstr("rev-100"), out));
    CHECK_EQ_MEM(test, out, 32, expected, 32);
    CHECK(test, !reviews_answer_thread_hash(core_str_from_cstr(""), out));
    CHECK(test, !reviews_answer_thread_hash(core_str_from_cstr("rev-100"), NULL));
}

static void reviews_answer_test_sender_hash(ctest_t *test) {
    static const uint8_t expected[32] = {
        0x11, 0x9c, 0xe4, 0xe7, 0xe2, 0x6f, 0x8c, 0xb5, 0x89, 0xcc, 0x17, 0x79, 0x10, 0x7e, 0x36, 0x0f,
        0xa3, 0x21, 0x52, 0xbb, 0xc8, 0x6b, 0xfd, 0xd0, 0xb4, 0x3a, 0x69, 0xeb, 0x64, 0x2f, 0x3b, 0x32
    };
    uint8_t out[SOURCES_HASH_BYTES];
    CHECK(test, reviews_answer_sender_hash(core_str_from_cstr("Fake Guest"), out));
    CHECK_EQ_MEM(test, out, 32, expected, 32);
    CHECK(test, !reviews_answer_sender_hash((core_str_t){NULL, 0}, out));
}

static void reviews_answer_test_ext_hash(ctest_t *test) {
    static const uint8_t expected[32] = {
        0xca, 0x62, 0xdb, 0xfb, 0x51, 0x2c, 0xe0, 0xda, 0xf9, 0x6c, 0x38, 0xa5, 0x9d, 0x21, 0xf9, 0xce,
        0x4c, 0xe0, 0x62, 0x0d, 0x7e, 0x35, 0x2b, 0x6b, 0x0e, 0x7e, 0xe8, 0xaf, 0x58, 0x82, 0x82, 0x13
    };
    reviews_answer_stamp updated = {.utc = 1769932800, .nanos = 123};
    reviews_answer_stamp bad_utc = {.utc = -1, .nanos = 0};
    reviews_answer_stamp bad_nanos = {.utc = 1, .nanos = 1000000000};
    uint8_t out[SOURCES_HASH_BYTES];
    CHECK(test, reviews_answer_ext_hash(core_str_from_cstr("rev-100"), &updated, out));
    CHECK_EQ_MEM(test, out, 32, expected, 32);
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev-100"), &bad_utc, out));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev-100"), &bad_nanos, out));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev-100"), NULL, out));
}

static void reviews_answer_test_text_hash(ctest_t *test) {
    static const uint8_t hello[32] = {
        0x2c, 0xf2, 0x4d, 0xba, 0x5f, 0xb0, 0xa3, 0x0e, 0x26, 0xe8, 0x3b, 0x2a, 0xc5, 0xb9, 0xe2, 0x9e,
        0x1b, 0x16, 0x1e, 0x5c, 0x1f, 0xa7, 0x42, 0x5e, 0x73, 0x04, 0x33, 0x62, 0x93, 0x8b, 0x98, 0x24
    };
    static const uint8_t empty[32] = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
    };
    uint8_t out[SOURCES_HASH_BYTES];
    CHECK(test, reviews_answer_text_hash(core_str_from_cstr("hello"), out));
    CHECK_EQ_MEM(test, out, 32, hello, 32);
    CHECK(test, reviews_answer_text_hash((core_str_t){"", 0}, out));
    CHECK_EQ_MEM(test, out, 32, empty, 32);
    CHECK(test, !reviews_answer_text_hash((core_str_t){NULL, 3}, out));
    CHECK(test, !reviews_answer_text_hash(core_str_from_cstr("hello"), NULL));
}

static void reviews_answer_test_parse_rfc3339_valid(ctest_t *test) {
    reviews_answer_stamp stamp;
    CHECK(test, reviews_answer_parse_rfc3339(core_str_from_cstr("2026-01-31T20:00:00Z"), &stamp));
    CHECK_EQ_I64(test, stamp.utc, 1769889600);
    CHECK_EQ_U64(test, stamp.nanos, 0);
    CHECK(test, reviews_answer_parse_rfc3339(core_str_from_cstr("2026-02-01t10:00:00.123456789+02:00"), &stamp));
    CHECK_EQ_I64(test, stamp.utc, 1769932800);
    CHECK_EQ_U64(test, stamp.nanos, 123456789);
    CHECK(test, reviews_answer_parse_rfc3339(core_str_from_cstr("2024-02-29T00:00:00-01:30"), &stamp));
    CHECK_EQ_I64(test, stamp.utc, 1709170200);
}

static void reviews_answer_test_parse_rfc3339_rejects_bad(ctest_t *test) {
    static const char *const bad[] = {
        "2026-02-30T00:00:00Z", "1900-02-29T00:00:00Z", "2026-01-31T24:00:00Z",
        "2026-01-31T20:00:00", "2026-01-31T20:00:00+25:00", "2026-01-31T20:00:00.Z",
        "2026-01-31T20:00:00z ", "not-a-date"
    };
    reviews_answer_stamp stamp;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !reviews_answer_parse_rfc3339(core_str_from_cstr(bad[index]), &stamp));
    }
    CHECK(test, reviews_answer_parse_rfc3339(core_str_from_cstr("2000-02-29T00:00:00Z"), &stamp));
    CHECK(test, !reviews_answer_parse_rfc3339((core_str_t){NULL, 0}, &stamp));
    CHECK(test, !reviews_answer_parse_rfc3339(core_str_from_cstr("2026-01-31T20:00:00Z"), NULL));
}

static void reviews_answer_test_parse_rating_valid(ctest_t *test) {
    uint16_t milli = 0;
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("4.6"), &milli));
    CHECK_EQ_U64(test, milli, 4600);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("5"), &milli));
    CHECK_EQ_U64(test, milli, 5000);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("0"), &milli));
    CHECK_EQ_U64(test, milli, 0);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("4.9999"), &milli));
    CHECK_EQ_U64(test, milli, 4999);
}

static void reviews_answer_test_parse_rating_rejects_bad(ctest_t *test) {
    uint16_t milli = 0;
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr("5.1"), &milli));
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr("4."), &milli));
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr(".5"), &milli));
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr("x"), &milli));
    CHECK(test, !reviews_answer_parse_rating((core_str_t){NULL, 0}, &milli));
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr("4"), NULL));
}

static void reviews_answer_test_stamp_cmp(ctest_t *test) {
    reviews_answer_stamp early = {.utc = 100, .nanos = 1};
    reviews_answer_stamp late = {.utc = 100, .nanos = 2};
    reviews_answer_stamp next = {.utc = 101, .nanos = 0};
    CHECK_EQ_I64(test, reviews_answer_stamp_cmp(&early, &early), 0);
    CHECK_EQ_I64(test, reviews_answer_stamp_cmp(&early, &late), -1);
    CHECK_EQ_I64(test, reviews_answer_stamp_cmp(&late, &early), 1);
    CHECK_EQ_I64(test, reviews_answer_stamp_cmp(&late, &next), -1);
}

static void reviews_answer_test_reader_open(ctest_t *test) {
    core_str_t body = core_str_from_cstr("[]");
    core_str_t null_body = {NULL, 3};
    CHECK(test, reviews_answer_test_open_body("[]"));
    CHECK(test, !reviews_answer_reader_open(NULL, body));
    CHECK(test, !reviews_answer_reader_open(&reviews_answer_test_work.reader, null_body));
}

static void reviews_answer_test_next_tok(ctest_t *test) {
    CHECK(test, reviews_answer_test_open_body("{\"a\":1}"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_KEY);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_END_OBJ);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_END);
}

static void reviews_answer_test_skip_value(ctest_t *test) {
    CHECK(test, reviews_answer_test_open_body("{\"a\":[1,{\"x\":2}],\"b\":null}"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_KEY);
    jpull_kind_t kind = reviews_answer_next_tok(&reviews_answer_test_work.reader);
    CHECK_EQ_I64(test, kind, JP_BEGIN_ARR);
    CHECK(test, reviews_answer_skip_value(&reviews_answer_test_work.reader, kind));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_KEY);
    CHECK(test, reviews_answer_key_is(&reviews_answer_test_work.reader.tok, "b"));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_test_work.reader, JP_KEY));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_test_work.reader, JP_ERROR));
}

static void reviews_answer_test_read_u64(ctest_t *test) {
    uint64_t value = 0;
    CHECK(test, reviews_answer_test_open_body("[123,124,\"5\"]"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_ARR);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, reviews_answer_read_u64(&reviews_answer_test_work.reader, JP_NUMBER, 123, &value));
    CHECK_EQ_U64(test, value, 123);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_test_work.reader, JP_NUMBER, 123, &value));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_STRING);
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_test_work.reader, JP_STRING, 999, &value));
}

static void reviews_answer_test_read_str(ctest_t *test) {
    core_str_t text;
    CHECK(test, reviews_answer_test_open_body("[\"hello\",5]"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_ARR);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_STRING);
    CHECK(test, reviews_answer_read_str(&reviews_answer_test_work.reader, JP_STRING, &text));
    CHECK_EQ_U64(test, text.len, 5);
    CHECK_EQ_MEM(test, text.ptr, 5, "hello", 5);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_NUMBER);
    CHECK(test, !reviews_answer_read_str(&reviews_answer_test_work.reader, JP_NUMBER, &text));
}

static void reviews_answer_test_key_is(ctest_t *test) {
    jpull_tok_t direct = {.kind = JP_KEY, .text = core_str_from_cstr("name"), .overlong = false};
    jpull_tok_t overlong = {.kind = JP_KEY, .text = core_str_from_cstr("name"), .overlong = true};
    CHECK(test, reviews_answer_key_is(&direct, "name"));
    CHECK(test, !reviews_answer_key_is(&direct, "other"));
    CHECK(test, !reviews_answer_key_is(&overlong, "name"));
}

static void reviews_answer_test_save_key(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    CHECK(test, reviews_answer_test_open_body("{\"name\":1}"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_KEY);
    CHECK(test, reviews_answer_save_key(&reviews_answer_test_work.reader, room, &saved));
    CHECK(test, reviews_answer_key_is(&saved, "name"));
}

static void reviews_answer_test_save_key_overlong(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    CHECK(test, reviews_answer_test_open_body("{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\":1}"));
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_I64(test, reviews_answer_next_tok(&reviews_answer_test_work.reader), JP_KEY);
    CHECK(test, reviews_answer_save_key(&reviews_answer_test_work.reader, room, &saved));
    CHECK(test, saved.overlong);
    CHECK(test, !reviews_answer_key_is(&saved, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
}

static void reviews_answer_test_raw_str_len(ctest_t *test) {
    core_str_t plain = core_str_from_cstr("\"hi\"");
    core_str_t escaped = core_str_from_cstr("\"a\\\"b\"");
    core_str_t open = core_str_from_cstr("\"unterminated");
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(plain, 0), 4);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(escaped, 0), 6);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(plain, 1), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(open, 0), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len((core_str_t){NULL, 0}, 0), 0);
}

CTEST_SUITE("reviews_answer",
            {"sat_add_saturates", reviews_answer_test_sat_add},
            {"thread_hash_pinned", reviews_answer_test_thread_hash},
            {"sender_hash_pinned", reviews_answer_test_sender_hash},
            {"ext_hash_pinned", reviews_answer_test_ext_hash},
            {"text_hash_pinned", reviews_answer_test_text_hash},
            {"parse_rfc3339_valid", reviews_answer_test_parse_rfc3339_valid},
            {"parse_rfc3339_rejects_bad", reviews_answer_test_parse_rfc3339_rejects_bad},
            {"parse_rating_valid", reviews_answer_test_parse_rating_valid},
            {"parse_rating_rejects_bad", reviews_answer_test_parse_rating_rejects_bad},
            {"stamp_cmp_orders", reviews_answer_test_stamp_cmp},
            {"reader_open", reviews_answer_test_reader_open},
            {"next_tok", reviews_answer_test_next_tok},
            {"skip_value", reviews_answer_test_skip_value},
            {"read_u64", reviews_answer_test_read_u64},
            {"read_str", reviews_answer_test_read_str},
            {"key_is", reviews_answer_test_key_is},
            {"save_key", reviews_answer_test_save_key},
            {"save_key_overlong", reviews_answer_test_save_key_overlong},
            {"raw_str_len", reviews_answer_test_raw_str_len})
