#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_audit_json_work;
static reviews_answer_reader reviews_answer_audit_json_special_reader;
static char reviews_answer_audit_json_long_buffer[401];
static char reviews_answer_audit_json_number_body[16395];
static char reviews_answer_audit_json_string_body[16395];
static char reviews_answer_audit_json_key_body[16395];
static char reviews_answer_audit_json_raw_body[1048590];

static bool reviews_answer_audit_json_open(const char *body) {
    memset(&reviews_answer_audit_json_work, 0, sizeof reviews_answer_audit_json_work);
    return reviews_answer_reader_open(&reviews_answer_audit_json_work.reader, core_str_from_cstr(body));
}


static void reviews_answer_audit_json_hash_argument_thread_sender(ctest_t *test) {
    uint8_t out_hash[SOURCES_HASH_BYTES];
    CHECK(test, !reviews_answer_thread_hash(core_str_from_cstr("rev"), NULL));
    CHECK(test, !reviews_answer_thread_hash(core_str_from_cstr(""), out_hash));
    CHECK(test, !reviews_answer_thread_hash((core_str_t){NULL, 1}, out_hash));
    CHECK(test, !reviews_answer_sender_hash(core_str_from_cstr("name"), NULL));
    CHECK(test, !reviews_answer_sender_hash((core_str_t){NULL, 1}, out_hash));
}

static void reviews_answer_audit_json_hash_argument_ext_text(ctest_t *test) {
    uint8_t out_hash[SOURCES_HASH_BYTES];
    reviews_answer_stamp stamp = {.utc = 1769932800, .nanos = 0};
    reviews_answer_stamp before_epoch = {.utc = -1, .nanos = 0};
    reviews_answer_stamp bad_nanos = {.utc = 1, .nanos = 1000000000};
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev"), &stamp, NULL));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev"), NULL, out_hash));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr(""), &stamp, out_hash));
    CHECK(test, !reviews_answer_ext_hash((core_str_t){NULL, 1}, &stamp, out_hash));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev"), &before_epoch, out_hash));
    CHECK(test, !reviews_answer_ext_hash(core_str_from_cstr("rev"), &bad_nanos, out_hash));
    CHECK(test, !reviews_answer_text_hash(core_str_from_cstr("text"), NULL));
    CHECK(test, !reviews_answer_text_hash((core_str_t){NULL, 1}, out_hash));
}

static void reviews_answer_audit_json_hash_preimage_limits(ctest_t *test) {
    uint8_t out_hash[SOURCES_HASH_BYTES];
    reviews_answer_stamp stamp = {.utc = 1769932800, .nanos = 0};
    memset(reviews_answer_audit_json_long_buffer, 'a', sizeof reviews_answer_audit_json_long_buffer);
    CHECK(test, reviews_answer_thread_hash((core_str_t){reviews_answer_audit_json_long_buffer, 372}, out_hash));
    CHECK(test, !reviews_answer_thread_hash((core_str_t){reviews_answer_audit_json_long_buffer, 373}, out_hash));
    CHECK(test, reviews_answer_sender_hash((core_str_t){reviews_answer_audit_json_long_buffer, 374}, out_hash));
    CHECK(test, !reviews_answer_sender_hash((core_str_t){reviews_answer_audit_json_long_buffer, 375}, out_hash));
    CHECK(test, reviews_answer_ext_hash((core_str_t){reviews_answer_audit_json_long_buffer, 354}, &stamp, out_hash));
    CHECK(test, !reviews_answer_ext_hash((core_str_t){reviews_answer_audit_json_long_buffer, 355}, &stamp, out_hash));
}

static void reviews_answer_audit_json_reader_open_refusals(ctest_t *test) {
    core_str_t empty_body = {(const char *)"", 0};
    core_str_t missing_ptr = {NULL, 3};
    CHECK(test, !reviews_answer_reader_open(NULL, empty_body));
    CHECK(test, !reviews_answer_reader_open(&reviews_answer_audit_json_work.reader, missing_ptr));
    memset(&reviews_answer_audit_json_work, 0, sizeof reviews_answer_audit_json_work);
    CHECK(test, reviews_answer_reader_open(&reviews_answer_audit_json_work.reader, (core_str_t){NULL, 0}));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_ERROR);
    CHECK(test, reviews_answer_audit_json_open(""));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_ERROR);
    CHECK(test, reviews_answer_audit_json_open("not json"));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_ERROR);
}

static void reviews_answer_audit_json_next_token_need_more(ctest_t *test) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = 16;
    limits.skip_overlong = true;
    memset(&reviews_answer_audit_json_special_reader, 0, sizeof reviews_answer_audit_json_special_reader);
    CHECK(test, jpull_init(&reviews_answer_audit_json_special_reader.pull,
                           reviews_answer_audit_json_special_reader.text,
                           sizeof reviews_answer_audit_json_special_reader.text, &limits));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_special_reader), JP_ERROR);
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_special_reader), JP_ERROR);
}

static void reviews_answer_audit_json_skip_value_truncated(ctest_t *test) {
    CHECK(test, reviews_answer_audit_json_open("[1"));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_ARR);
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_BEGIN_ARR));
    CHECK(test, reviews_answer_audit_json_open("{\"a\":1"));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_OBJ);
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_BEGIN_OBJ));
}

static void reviews_answer_audit_json_skip_value_bad_first(ctest_t *test) {
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_KEY));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_END));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_END_OBJ));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_END_ARR));
    CHECK(test, !reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_ERROR));
    CHECK(test, reviews_answer_audit_json_open("42"));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_NUMBER);
    CHECK(test, reviews_answer_skip_value(&reviews_answer_audit_json_work.reader, JP_NUMBER));
}

static void reviews_answer_audit_json_read_u64_refusals(ctest_t *test) {
    uint64_t value = 77;
    memset(&reviews_answer_audit_json_special_reader, 0, sizeof reviews_answer_audit_json_special_reader);
    reviews_answer_audit_json_special_reader.tok.kind = JP_NUMBER;
    reviews_answer_audit_json_special_reader.tok.text = (core_str_t){NULL, 0};
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, 100, &value));
    CHECK_EQ_U64(test, value, 77);
    reviews_answer_audit_json_special_reader.tok.text = core_str_from_cstr("12x");
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, 100, &value));
    reviews_answer_audit_json_special_reader.tok.text = core_str_from_cstr("124");
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, 123, &value));
    CHECK_EQ_U64(test, value, 77);
    reviews_answer_audit_json_special_reader.tok.text = core_str_from_cstr("123");
    CHECK(test, reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, 123, &value));
    CHECK_EQ_U64(test, value, 123);
    reviews_answer_audit_json_special_reader.tok.text = core_str_from_cstr("18446744073709551615");
    CHECK(test, reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, UINT64_MAX, &value));
    CHECK_EQ_U64(test, value, UINT64_MAX);
    reviews_answer_audit_json_special_reader.tok.overlong = true;
    reviews_answer_audit_json_special_reader.tok.text = (core_str_t){NULL, 0};
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_audit_json_special_reader, JP_NUMBER, UINT64_MAX, &value));
}

static bool reviews_answer_audit_json_build_long_number(size_t digits) {
    if (digits + 3U > sizeof reviews_answer_audit_json_number_body) return false;
    reviews_answer_audit_json_number_body[0] = '[';
    reviews_answer_audit_json_number_body[1] = '1';
    memset(reviews_answer_audit_json_number_body + 2, '0', digits - 1U);
    reviews_answer_audit_json_number_body[digits + 1U] = ']';
    reviews_answer_audit_json_number_body[digits + 2U] = '\0';
    return true;
}

static void reviews_answer_audit_json_read_u64_overlong_number(ctest_t *test) {
    uint64_t value = 55;
    CHECK(test, reviews_answer_audit_json_build_long_number(16385));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_number_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_ARR);
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_NUMBER);
    CHECK(test, reviews_answer_audit_json_work.reader.tok.overlong);
    CHECK(test, !reviews_answer_read_u64(&reviews_answer_audit_json_work.reader, JP_NUMBER, UINT64_MAX, &value));
    CHECK_EQ_U64(test, value, 55);
}

static bool reviews_answer_audit_json_build_string(size_t decoded) {
    if (decoded + 3U > sizeof reviews_answer_audit_json_string_body) return false;
    reviews_answer_audit_json_string_body[0] = '"';
    memset(reviews_answer_audit_json_string_body + 1, 'a', decoded);
    reviews_answer_audit_json_string_body[decoded + 1U] = '"';
    reviews_answer_audit_json_string_body[decoded + 2U] = '\0';
    return true;
}

static void reviews_answer_audit_json_read_str_overlong(ctest_t *test) {
    core_str_t text;
    CHECK(test, reviews_answer_audit_json_build_string(16384));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_string_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_STRING);
    CHECK(test, !reviews_answer_audit_json_work.reader.tok.overlong);
    CHECK(test, reviews_answer_read_str(&reviews_answer_audit_json_work.reader, JP_STRING, &text));
    CHECK_EQ_U64(test, text.len, 16384);
    CHECK(test, reviews_answer_audit_json_build_string(16385));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_string_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_STRING);
    CHECK(test, reviews_answer_audit_json_work.reader.tok.overlong);
    CHECK(test, !reviews_answer_read_str(&reviews_answer_audit_json_work.reader, JP_STRING, &text));
}

static bool reviews_answer_audit_json_build_key(size_t key_bytes) {
    if (key_bytes + 6U > sizeof reviews_answer_audit_json_key_body) return false;
    reviews_answer_audit_json_key_body[0] = '{';
    reviews_answer_audit_json_key_body[1] = '"';
    memset(reviews_answer_audit_json_key_body + 2, 'k', key_bytes);
    reviews_answer_audit_json_key_body[key_bytes + 2U] = '"';
    reviews_answer_audit_json_key_body[key_bytes + 3U] = ':';
    reviews_answer_audit_json_key_body[key_bytes + 4U] = '1';
    reviews_answer_audit_json_key_body[key_bytes + 5U] = '}';
    reviews_answer_audit_json_key_body[key_bytes + 6U] = '\0';
    return true;
}

static void reviews_answer_audit_json_save_key_31(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    memset(room, 'z', sizeof room);
    CHECK(test, reviews_answer_audit_json_build_key(31));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_key_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_KEY);
    CHECK(test, reviews_answer_save_key(&reviews_answer_audit_json_work.reader, room, &saved));
    CHECK(test, !saved.overlong);
    CHECK_EQ_U64(test, saved.text.len, 31);
    CHECK_EQ_U64(test, (unsigned char)room[31], 0);
    CHECK_EQ_MEM(test, saved.text.ptr, 31, reviews_answer_audit_json_key_body + 2, 31);
}

static void reviews_answer_audit_json_save_key_32_overlong(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    CHECK(test, reviews_answer_audit_json_build_key(32));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_key_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_KEY);
    CHECK(test, reviews_answer_save_key(&reviews_answer_audit_json_work.reader, room, &saved));
    CHECK(test, saved.overlong);
    CHECK_EQ_U64(test, saved.text.len, 0);
    CHECK(test, !reviews_answer_key_is(&saved, "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk"));
}

static void reviews_answer_audit_json_save_key_16385_overlong(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    CHECK(test, reviews_answer_audit_json_build_key(16385));
    CHECK(test, reviews_answer_audit_json_open(reviews_answer_audit_json_key_body));
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_BEGIN_OBJ);
    CHECK_EQ_U64(test, reviews_answer_next_tok(&reviews_answer_audit_json_work.reader), JP_KEY);
    CHECK(test, reviews_answer_save_key(&reviews_answer_audit_json_work.reader, room, &saved));
    CHECK(test, saved.overlong);
}

static void reviews_answer_audit_json_save_key_null_text(ctest_t *test) {
    char room[32];
    jpull_tok_t saved;
    memset(room, 'z', sizeof room);
    memset(&reviews_answer_audit_json_special_reader, 0, sizeof reviews_answer_audit_json_special_reader);
    reviews_answer_audit_json_special_reader.tok.kind = JP_ERROR;
    reviews_answer_audit_json_special_reader.tok.text = (core_str_t){NULL, 0};
    CHECK(test, reviews_answer_save_key(&reviews_answer_audit_json_special_reader, room, &saved));
    CHECK(test, !saved.overlong);
    CHECK_EQ_U64(test, saved.text.len, 0);
    CHECK_EQ_U64(test, (unsigned char)room[0], 0);
    reviews_answer_audit_json_special_reader.tok.text = (core_str_t){NULL, 3};
    CHECK(test, reviews_answer_save_key(&reviews_answer_audit_json_special_reader, room, &saved));
    CHECK(test, saved.overlong);
    CHECK_EQ_U64(test, saved.text.len, 0);
}

static void reviews_answer_audit_json_raw_str_len_refusals(ctest_t *test) {
    core_str_t plain = core_str_from_cstr("\"a\"");
    core_str_t open = core_str_from_cstr("\"abc");
    core_str_t escaped_open = core_str_from_cstr("\"a\\\"");
    CHECK_EQ_U64(test, reviews_answer_raw_str_len((core_str_t){NULL, 10}, 0), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(plain, 3), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(plain, 4), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(plain, 1), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(open, 0), 0);
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(escaped_open, 0), 0);
}

static void reviews_answer_audit_json_raw_str_len_limit(ctest_t *test) {
    size_t allowed_content = 1048574;
    size_t refused_content = 1048575;
    reviews_answer_audit_json_raw_body[0] = '"';
    memset(reviews_answer_audit_json_raw_body + 1, 'a', refused_content);
    reviews_answer_audit_json_raw_body[refused_content + 1U] = '"';
    reviews_answer_audit_json_raw_body[refused_content + 2U] = '\0';
    reviews_answer_audit_json_raw_body[allowed_content + 1U] = '"';
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(
                         (core_str_t){reviews_answer_audit_json_raw_body, allowed_content + 2U}, 0),
                 1048576);
    reviews_answer_audit_json_raw_body[allowed_content + 1U] = 'a';
    CHECK_EQ_U64(test, reviews_answer_raw_str_len(
                         (core_str_t){reviews_answer_audit_json_raw_body, refused_content + 2U}, 0),
                 0);
}

CTEST_SUITE("reviews_answer_audit_json",
            {"hash_argument_thread_sender", reviews_answer_audit_json_hash_argument_thread_sender},
            {"hash_argument_ext_text", reviews_answer_audit_json_hash_argument_ext_text},
            {"hash_preimage_limits", reviews_answer_audit_json_hash_preimage_limits},
            {"reader_open_refusals", reviews_answer_audit_json_reader_open_refusals},
            {"next_token_need_more", reviews_answer_audit_json_next_token_need_more},
            {"skip_value_truncated", reviews_answer_audit_json_skip_value_truncated},
            {"skip_value_bad_first", reviews_answer_audit_json_skip_value_bad_first},
            {"read_u64_refusals", reviews_answer_audit_json_read_u64_refusals},
            {"read_u64_overlong_number", reviews_answer_audit_json_read_u64_overlong_number},
            {"read_str_overlong", reviews_answer_audit_json_read_str_overlong},
            {"save_key_31", reviews_answer_audit_json_save_key_31},
            {"save_key_32_overlong", reviews_answer_audit_json_save_key_32_overlong},
            {"save_key_16385_overlong", reviews_answer_audit_json_save_key_16385_overlong},
            {"save_key_null_text", reviews_answer_audit_json_save_key_null_text},
            {"raw_str_len_refusals", reviews_answer_audit_json_raw_str_len_refusals},
            {"raw_str_len_limit", reviews_answer_audit_json_raw_str_len_limit})
