#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_audit_root_work;
static uint16_t reviews_answer_audit_root_sink_count;
static char reviews_answer_audit_root_scalar_body[256];
static char reviews_answer_audit_root_token_body[4096];
static char reviews_answer_audit_root_token_value[1030];
static char reviews_answer_audit_root_nested_body[256];

static void reviews_answer_audit_root_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    (void)item;
    reviews_answer_audit_root_sink_count += 1U;
}

static void reviews_answer_audit_root_reset(void) {
    memset(&reviews_answer_audit_root_work, 0, sizeof reviews_answer_audit_root_work);
    reviews_answer_audit_root_sink_count = 0;
}

static bool reviews_answer_audit_root_parse_envelope(const char *body) {
    reviews_answer_audit_root_reset();
    static const reviews_answer_sink_ops sink_ops = {.sink = reviews_answer_audit_root_sink};
    return reviews_answer_parse_envelope(&reviews_answer_audit_root_work, core_str_from_cstr(body),
                                         &sink_ops, NULL);
}

static bool reviews_answer_audit_root_raw_body(char *room, size_t cap, const char *key, const char *raw_value) {
    size_t used = 0;
    size_t key_len = strlen(key);
    size_t value_len = strlen(raw_value);
    if (key_len + value_len + 7U > cap) return false;
    room[used++] = '{';
    room[used++] = '"';
    memcpy(room + used, key, key_len);
    used += key_len;
    room[used++] = '"';
    room[used++] = ':';
    memcpy(room + used, raw_value, value_len);
    used += value_len;
    room[used++] = '}';
    room[used] = '\0';
    return true;
}

static bool reviews_answer_audit_root_string_body(char *room, size_t cap, const char *key, const char *value) {
    size_t used = 0;
    size_t key_len = strlen(key);
    size_t value_len = strlen(value);
    if (key_len + value_len + 9U > cap) return false;
    room[used++] = '{';
    room[used++] = '"';
    memcpy(room + used, key, key_len);
    used += key_len;
    room[used++] = '"';
    room[used++] = ':';
    room[used++] = '"';
    memcpy(room + used, value, value_len);
    used += value_len;
    room[used++] = '"';
    room[used++] = '}';
    room[used] = '\0';
    return true;
}

static bool reviews_answer_audit_root_nested(char *room, size_t cap, size_t total_depth) {
    size_t arrays = total_depth - 1U;
    if (total_depth < 2U || arrays * 2U + 9U > cap) return false;
    memcpy(room, "{\"x\":", 5);
    size_t used = 5;
    for (size_t index = 0; index < arrays; index++) room[used++] = '[';
    room[used++] = '0';
    for (size_t index = 0; index < arrays; index++) room[used++] = ']';
    room[used++] = '}';
    room[used] = '\0';
    return true;
}

static void reviews_answer_audit_root_reviews_error_wrong_types_refused(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"reviews\":5}", "{\"reviews\":null}", "{\"reviews\":\"x\"}",
        "{\"reviews\":{}}", "{\"reviews\":true}",
        "{\"error\":5}", "{\"error\":null}", "{\"error\":\"x\"}", "{\"error\":[]}", "{\"error\":true}"
    };
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.accepted, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_error, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, 0);
    }
}

static void reviews_answer_audit_root_scalar_wrong_types_refused(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"averageRating\":\"5\"}", "{\"averageRating\":null}", "{\"averageRating\":true}",
        "{\"averageRating\":[]}", "{\"averageRating\":{}}",
        "{\"totalReviewCount\":\"1\"}", "{\"totalReviewCount\":null}", "{\"totalReviewCount\":true}",
        "{\"totalReviewCount\":[]}", "{\"totalReviewCount\":{}}",
        "{\"nextPageToken\":5}", "{\"nextPageToken\":null}", "{\"nextPageToken\":true}",
        "{\"nextPageToken\":[]}", "{\"nextPageToken\":{}}"
    };
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_rating, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_total, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.total_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 0);
    }
}

static void reviews_answer_audit_root_rating_boundaries(ctest_t *test) {
    static const char *const ratings[] = {"0", "5", "5.0000", "5.0001", "4.9999", "0.9999"};
    static const uint16_t expected[] = {0, 5000, 5000, 5000, 4999, 999};
    for (size_t index = 0; index < sizeof ratings / sizeof ratings[0]; index++) {
        CHECK(test, reviews_answer_audit_root_raw_body(reviews_answer_audit_root_scalar_body,
                                                      sizeof reviews_answer_audit_root_scalar_body,
                                                      "averageRating", ratings[index]));
        CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_scalar_body));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_rating, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.average_milli, expected[index]);
    }
}

static void reviews_answer_audit_root_rating_invalid_refused(ctest_t *test) {
    static const char *const bad_ratings[] = {"5.001", "6", "-1", "4e0", "4.", "x"};
    for (size_t index = 0; index < sizeof bad_ratings / sizeof bad_ratings[0]; index++) {
        CHECK(test, reviews_answer_audit_root_raw_body(reviews_answer_audit_root_scalar_body,
                                                      sizeof reviews_answer_audit_root_scalar_body,
                                                      "averageRating", bad_ratings[index]));
        CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_scalar_body));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_rating, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.average_milli, 0);
    }
}

static void reviews_answer_audit_root_total_boundaries(ctest_t *test) {
    static const char *const counts[] = {"0", "4294967295"};
    static const uint32_t expected[] = {0, 4294967295U};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        CHECK(test, reviews_answer_audit_root_raw_body(reviews_answer_audit_root_scalar_body,
                                                      sizeof reviews_answer_audit_root_scalar_body,
                                                      "totalReviewCount", counts[index]));
        CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_scalar_body));
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_total, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.total_count, expected[index]);
    }
}

static void reviews_answer_audit_root_total_invalid_refused(ctest_t *test) {
    static const char *const bad_counts[] = {"4294967296", "-1", "1.5", "1e3", "\"1\"", "null", "true"};
    for (size_t index = 0; index < sizeof bad_counts / sizeof bad_counts[0]; index++) {
        CHECK(test, reviews_answer_audit_root_raw_body(reviews_answer_audit_root_scalar_body,
                                                      sizeof reviews_answer_audit_root_scalar_body,
                                                      "totalReviewCount", bad_counts[index]));
        CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_scalar_body));
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_total, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.total_count, 0);
    }
}

static void reviews_answer_audit_root_token_empty_ignored(ctest_t *test) {
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", ""));
    CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 0);
}

static void reviews_answer_audit_root_token_1023_accepted(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, 'a', 1023);
    reviews_answer_audit_root_token_value[1023] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 1023);
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[1022], 'a');
}

static void reviews_answer_audit_root_token_1024_accepted(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, 'a', 1024);
    reviews_answer_audit_root_token_value[1024] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 1024);
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[1023], 'a');
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[1024], 0);
}

static void reviews_answer_audit_root_token_1025_refused(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, 'a', 1025);
    reviews_answer_audit_root_token_value[1025] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 0);
}

static void reviews_answer_audit_root_token_encoded_341_accepted(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, '/', 341);
    reviews_answer_audit_root_token_value[341] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 1023);
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[0], '%');
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[1], '2');
    CHECK_EQ_U64(test, (unsigned char)reviews_answer_audit_root_work.token_enc[2], 'F');
}

static void reviews_answer_audit_root_token_encoded_342_refused(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, '/', 342);
    reviews_answer_audit_root_token_value[342] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 0);
}

static void reviews_answer_audit_root_token_encoded_slash_refused(ctest_t *test) {
    memset(reviews_answer_audit_root_token_value, 'a', 1023);
    reviews_answer_audit_root_token_value[1023] = '/';
    reviews_answer_audit_root_token_value[1024] = '\0';
    CHECK(test, reviews_answer_audit_root_string_body(reviews_answer_audit_root_token_body,
                                                      sizeof reviews_answer_audit_root_token_body,
                                                      "nextPageToken", reviews_answer_audit_root_token_value));
    CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_token_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_next_token, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.token_bytes, 0);
}

static void reviews_answer_audit_root_error_shapes_accepted(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"error\":{\"code\":0}}", "{\"error\":{\"code\":599}}",
        "{\"error\":{\"code\":403,\"message\":\"x\",\"status\":true,\"detail\":[1,2]}}"
    };
    static const uint32_t expected[] = {0, 599, 403};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.has_error, 1);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, expected[index]);
    }
    CHECK(test, reviews_answer_audit_root_parse_envelope(
                    "{\"error\":{\"code\":403,\"detail\":{\"a\":[1,true,null]},\"note\":\"x\"}}"));
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, 403);
}

static void reviews_answer_audit_root_error_missing_code_refused(ctest_t *test) {
    static const char *const bodies[] = {"{\"error\":{}}", "{\"error\":{\"message\":\"x\"}}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, 0);
    }
}

static void reviews_answer_audit_root_error_duplicate_code_refused(ctest_t *test) {
    CHECK(test, !reviews_answer_audit_root_parse_envelope(
                    "{\"error\":{\"code\":403,\"code\":500}}"));
    CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, 403);
}

static void reviews_answer_audit_root_error_object_refusals(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"error\":{\"code\":600}}", "{\"error\":{\"code\":-1}}", "{\"error\":{\"code\":1.5}}",
        "{\"error\":{\"code\":\"403\"}}", "{\"error\":{\"code\":null}}", "{\"error\":{\"code\":true}}",
        "{\"error\":{\"code\":[]}}", "{\"error\":{\"code\":{}}}", "{\"error\":{5}}",
        "{\"error\":{\"x\":}}", "{\"error\":", "{\"error\":{\"code\":}}"
    };
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.accepted, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.error_code, 0);
    }
}

static void reviews_answer_audit_root_trailing_data_refused(ctest_t *test) {
    static const char *const bodies[] = {
        "{} x", "{} []", "{} 1", "{} true", "{} null", "{} {}", "{\"reviews\":[]} trailing", "{} [1]"
    };
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.accepted, 0);
    }
    CHECK(test, reviews_answer_audit_root_parse_envelope("{} \n\t "));
    CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
}

static void reviews_answer_audit_root_malformed_json_refused(ctest_t *test) {
    static const char *const bodies[] = {
        "", "   ", "\xEF\xBB\xBF{}", "{", "{\"reviews\":[}", "{\"a\":}", "{\"a\":1,}",
        "{\"a\":\"\xFF\"}", "not json", "{\"a\":\"unterminated", "{\"a\":[1,]}"
    };
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !reviews_answer_audit_root_parse_envelope(bodies[index]));
        CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.accepted, 0);
    }
}

static void reviews_answer_audit_root_depth_16_and_17(ctest_t *test) {
    CHECK(test, reviews_answer_audit_root_nested(reviews_answer_audit_root_nested_body,
                                                sizeof reviews_answer_audit_root_nested_body, 16));
    CHECK(test, reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_nested_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
    CHECK(test, reviews_answer_audit_root_nested(reviews_answer_audit_root_nested_body,
                                                sizeof reviews_answer_audit_root_nested_body, 17));
    CHECK(test, !reviews_answer_audit_root_parse_envelope(reviews_answer_audit_root_nested_body));
    CHECK_EQ_U64(test, reviews_answer_audit_root_sink_count, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_root_work.sum.reviews, 0);
}

CTEST_SUITE("reviews_answer_audit_root",
            {"reviews_error_wrong_types_refused",
             reviews_answer_audit_root_reviews_error_wrong_types_refused},
            {"scalar_wrong_types_refused", reviews_answer_audit_root_scalar_wrong_types_refused},
            {"rating_boundaries", reviews_answer_audit_root_rating_boundaries},
            {"rating_invalid_refused", reviews_answer_audit_root_rating_invalid_refused},
            {"total_boundaries", reviews_answer_audit_root_total_boundaries},
            {"total_invalid_refused", reviews_answer_audit_root_total_invalid_refused},
            {"token_empty_ignored", reviews_answer_audit_root_token_empty_ignored},
            {"token_1023_accepted", reviews_answer_audit_root_token_1023_accepted},
            {"token_1024_accepted", reviews_answer_audit_root_token_1024_accepted},
            {"token_1025_refused", reviews_answer_audit_root_token_1025_refused},
            {"token_encoded_341_accepted", reviews_answer_audit_root_token_encoded_341_accepted},
            {"token_encoded_342_refused", reviews_answer_audit_root_token_encoded_342_refused},
            {"token_encoded_slash_refused", reviews_answer_audit_root_token_encoded_slash_refused},
            {"error_shapes_accepted", reviews_answer_audit_root_error_shapes_accepted},
            {"error_missing_code_refused", reviews_answer_audit_root_error_missing_code_refused},
            {"error_duplicate_code_refused", reviews_answer_audit_root_error_duplicate_code_refused},
            {"error_object_refusals", reviews_answer_audit_root_error_object_refusals},
            {"trailing_data_refused", reviews_answer_audit_root_trailing_data_refused},
            {"malformed_json_refused", reviews_answer_audit_root_malformed_json_refused},
            {"depth_16_and_17", reviews_answer_audit_root_depth_16_and_17})
