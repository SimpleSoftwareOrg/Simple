#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hooksig/hooksig.h"

enum { OUT_BYTES = 600, QUERY_BYTES = 2100, TOKEN_BYTES = 257 };

static uint8_t hooksig_challenge_test_out_bytes[OUT_BYTES];
static uint8_t hooksig_challenge_test_query_bytes[QUERY_BYTES];
static uint8_t hooksig_challenge_test_token_bytes[TOKEN_BYTES];

static const uint8_t HOOKSIG_CHALLENGE_PREFIX[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=";
static const uint8_t HOOKSIG_PADDED_PREFIX[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc&pad=";
static const uint8_t HOOKSIG_TOKEN_PREFIX[] = "hub.mode=subscribe&hub.verify_token=";
static const uint8_t HOOKSIG_TOKEN_SUFFIX[] = "&hub.challenge=abc";
static const uint8_t HOOKSIG_TOKEN_QUERY[] = "verify-token";

typedef struct hooksig_challenge_expect_t {
    const uint8_t *query;
    size_t query_length;
    const uint8_t *token;
    size_t token_length;
    size_t capacity;
    hooksig_rc_t wanted;
    const uint8_t *answer;
    size_t answer_length;
} hooksig_challenge_expect_t;

static void hooksig_challenge_test_run(ctest_t *test, const hooksig_challenge_expect_t *expect) {
    hooksig_out_t out = {hooksig_challenge_test_out_bytes, expect->capacity, 0xAB};
    hooksig_bytes_t query = {expect->query, expect->query_length};
    hooksig_bytes_t token = {expect->token, expect->token_length};
    hooksig_rc_t result = hooksig_challenge(query, token, &out);
    CHECK_EQ_I64(test, result, expect->wanted);
    if (expect->wanted == HOOKSIG_ANSWER) {
        CHECK_EQ_U64(test, out.length, expect->answer_length);
        if (out.bytes != NULL) {
            CHECK_EQ_MEM(test, out.bytes, out.length, expect->answer, expect->answer_length);
        }
    } else {
        CHECK_EQ_U64(test, out.length, 0xAB);
    }
}

static void hooksig_challenge_test_run_text(ctest_t *test, const char *query, hooksig_rc_t wanted) {
    hooksig_challenge_expect_t expect = {(const uint8_t *)query,
                                         strlen(query),
                                         HOOKSIG_TOKEN_QUERY,
                                         sizeof HOOKSIG_TOKEN_QUERY - 1,
                                         OUT_BYTES,
                                         wanted,
                                         NULL,
                                         0};
    hooksig_challenge_test_run(test, &expect);
}

static void hooksig_challenge_test_run_answer(ctest_t *test, const char *query, const char *answer) {
    hooksig_challenge_expect_t expect = {(const uint8_t *)query,
                                         strlen(query),
                                         HOOKSIG_TOKEN_QUERY,
                                         sizeof HOOKSIG_TOKEN_QUERY - 1,
                                         OUT_BYTES,
                                         HOOKSIG_ANSWER,
                                         (const uint8_t *)answer,
                                         strlen(answer)};
    hooksig_challenge_test_run(test, &expect);
}

static size_t hooksig_challenge_test_build_padded(size_t total) {
    size_t prefix_length = sizeof HOOKSIG_PADDED_PREFIX - 1;
    memcpy(hooksig_challenge_test_query_bytes, HOOKSIG_PADDED_PREFIX, prefix_length);
    memset(hooksig_challenge_test_query_bytes + prefix_length, 'x', total - prefix_length);
    return total;
}

static size_t hooksig_challenge_test_build_challenge(size_t length) {
    size_t prefix_length = sizeof HOOKSIG_CHALLENGE_PREFIX - 1;
    memcpy(hooksig_challenge_test_query_bytes, HOOKSIG_CHALLENGE_PREFIX, prefix_length);
    memset(hooksig_challenge_test_query_bytes + prefix_length, 'a', length);
    return prefix_length + length;
}

static size_t hooksig_challenge_test_build_token(size_t length) {
    size_t prefix_length = sizeof HOOKSIG_TOKEN_PREFIX - 1;
    size_t suffix_length = sizeof HOOKSIG_TOKEN_SUFFIX - 1;
    memcpy(hooksig_challenge_test_query_bytes, HOOKSIG_TOKEN_PREFIX, prefix_length);
    memset(hooksig_challenge_test_query_bytes + prefix_length, 'b', length);
    memcpy(hooksig_challenge_test_query_bytes + prefix_length + length, HOOKSIG_TOKEN_SUFFIX, suffix_length);
    return prefix_length + length + suffix_length;
}

static void hooksig_challenge_test_good_handshake(ctest_t *test) {
    hooksig_challenge_test_run_answer(test,
                                      "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc-123",
                                      "abc-123");
}

static void hooksig_challenge_test_names_in_any_order(ctest_t *test) {
    static const char *const queries[] = {
        "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=one",
        "hub.mode=subscribe&hub.challenge=two&hub.verify_token=verify-token",
        "hub.verify_token=verify-token&hub.mode=subscribe&hub.challenge=three",
        "hub.verify_token=verify-token&hub.challenge=four&hub.mode=subscribe",
        "hub.challenge=five&hub.mode=subscribe&hub.verify_token=verify-token",
        "hub.challenge=six&hub.verify_token=verify-token&hub.mode=subscribe",
    };
    static const char *const answers[] = {"one", "two", "three", "four", "five", "six"};
    for (size_t index = 0; index < sizeof queries / sizeof queries[0]; index++) {
        hooksig_challenge_test_run_answer(test, queries[index], answers[index]);
    }
}

static void hooksig_challenge_test_percent_encoded_values(ctest_t *test) {
    hooksig_challenge_test_run_answer(
        test, "hub.mode=%73ubscribe&hub.verify_token=verify%2Dtoken&hub.challenge=caf%20%7E%2B%2b",
        "caf ~++");
    hooksig_challenge_expect_t plus = {
        (const uint8_t *)"hub.mode=subscribe&hub.verify_token=a+b&hub.challenge=x+y%20z",
        strlen("hub.mode=subscribe&hub.verify_token=a+b&hub.challenge=x+y%20z"),
        (const uint8_t *)"a+b",
        3,
        OUT_BYTES,
        HOOKSIG_ANSWER,
        (const uint8_t *)"x+y z",
        5};
    hooksig_challenge_test_run(test, &plus);
}

static void hooksig_challenge_test_printable_challenge_boundaries(ctest_t *test) {
    hooksig_challenge_test_run_answer(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%20%7e", " ~");
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%1f", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%7f", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%80", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%00", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=a\nb", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=a\xff" "b", HOOKSIG_BAD_BYTES);
}

static void hooksig_challenge_test_good_token(ctest_t *test) {
    hooksig_challenge_test_run_answer(test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok",
                                      "ok");
}

static void hooksig_challenge_test_bad_token_is_mismatch(ctest_t *test) {
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.verify_token=wrong-token&hub.challenge=ok",
                                    HOOKSIG_TOKEN_MISMATCH);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.verify_token=verify-tokeN&hub.challenge=ok",
                                    HOOKSIG_TOKEN_MISMATCH);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.verify_token=verify&hub.challenge=ok",
                                    HOOKSIG_TOKEN_MISMATCH);
    hooksig_challenge_test_run_text(test,
                                    "hub.mode=subscribe&hub.verify_token=verify-token-long&hub.challenge=ok",
                                    HOOKSIG_TOKEN_MISMATCH);
}

static void hooksig_challenge_test_not_subscribe_refused(ctest_t *test) {
    hooksig_challenge_test_run_text(test,
                                    "hub.mode=unsubscribe&hub.verify_token=verify-token&hub.challenge=ok",
                                    HOOKSIG_NOT_SUBSCRIBE);
    hooksig_challenge_test_run_text(test, "hub.mode=&hub.verify_token=verify-token&hub.challenge=ok",
                                    HOOKSIG_NOT_SUBSCRIBE);
    hooksig_challenge_test_run_text(test, "hub.mode=not%20subscribe&hub.verify_token=verify-token&hub.challenge=ok",
                                    HOOKSIG_NOT_SUBSCRIBE);
    hooksig_challenge_test_run_text(test, "hub.mode=Subscribe&hub.verify_token=verify-token&hub.challenge=ok",
                                    HOOKSIG_NOT_SUBSCRIBE);
}

static void hooksig_challenge_test_missing_fields_refused(ctest_t *test) {
    hooksig_challenge_test_run_text(test, "", HOOKSIG_MISSING);
    hooksig_challenge_test_run_text(test, "hub.verify_token=verify-token&hub.challenge=ok", HOOKSIG_MISSING);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.challenge=ok", HOOKSIG_MISSING);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.verify_token=verify-token", HOOKSIG_MISSING);
    hooksig_challenge_test_run_text(test, "other=value", HOOKSIG_MISSING);
    hooksig_challenge_test_run_text(test, "hub.mode=other&hub.mode=other", HOOKSIG_REPEATED);
    hooksig_challenge_test_run_text(test, "hub.mode=other&hub.challenge=ok", HOOKSIG_MISSING);
}

static void hooksig_challenge_test_repeated_names_refused(ctest_t *test) {
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok",
        HOOKSIG_REPEATED);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.verify_token=verify-token&hub.challenge=ok",
        HOOKSIG_REPEATED);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok&hub.challenge=ok",
        HOOKSIG_REPEATED);
    hooksig_challenge_test_run_text(test, "x=1&x=2", HOOKSIG_REPEATED);
    hooksig_challenge_test_run_text(test, "x=1&x=%zz", HOOKSIG_REPEATED);
}

static void hooksig_challenge_test_malformed_pairs_refused(ctest_t *test) {
    hooksig_challenge_test_run_text(test, "&", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "&hub.mode=subscribe", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&&hub.verify_token=verify-token", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "hub.mode", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "=subscribe", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%4", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=%zz", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(
        test, "hub.mode=subscribe&hub.verify_token=%zz&hub.challenge=ok", HOOKSIG_BAD_BYTES);
    hooksig_challenge_test_run_text(test, "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok&x=%zz",
                                    HOOKSIG_BAD_BYTES);
}

static void hooksig_challenge_test_unknown_parameters_and_extra_equals(ctest_t *test) {
    hooksig_challenge_test_run_answer(
        test, "extra=1&hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=a=b&other=", "a=b");
    hooksig_challenge_test_run_text(
        test, "hub%2Emode=subscribe&hub.verify_token=verify-token&hub.challenge=ok", HOOKSIG_MISSING);
}

static void hooksig_challenge_test_query_limit_is_2048(ctest_t *test) {
    size_t length = hooksig_challenge_test_build_padded(2048);
    hooksig_challenge_expect_t fits = {hooksig_challenge_test_query_bytes,
                                       length,
                                       HOOKSIG_TOKEN_QUERY,
                                       sizeof HOOKSIG_TOKEN_QUERY - 1,
                                       OUT_BYTES,
                                       HOOKSIG_ANSWER,
                                       (const uint8_t *)"abc",
                                       3};
    hooksig_challenge_test_run(test, &fits);
    length = hooksig_challenge_test_build_padded(2049);
    hooksig_challenge_expect_t over = {hooksig_challenge_test_query_bytes,
                                       length,
                                       HOOKSIG_TOKEN_QUERY,
                                       sizeof HOOKSIG_TOKEN_QUERY - 1,
                                       OUT_BYTES,
                                       HOOKSIG_TOO_LONG,
                                       NULL,
                                       0};
    hooksig_challenge_test_run(test, &over);
}

static void hooksig_challenge_test_challenge_limit_is_256(ctest_t *test) {
    size_t length = hooksig_challenge_test_build_challenge(256);
    size_t offset = sizeof HOOKSIG_CHALLENGE_PREFIX - 1;
    hooksig_challenge_expect_t fits = {hooksig_challenge_test_query_bytes,
                                       length,
                                       HOOKSIG_TOKEN_QUERY,
                                       sizeof HOOKSIG_TOKEN_QUERY - 1,
                                       OUT_BYTES,
                                       HOOKSIG_ANSWER,
                                       hooksig_challenge_test_query_bytes + offset,
                                       256};
    hooksig_challenge_test_run(test, &fits);
    length = hooksig_challenge_test_build_challenge(257);
    hooksig_challenge_expect_t over = {hooksig_challenge_test_query_bytes,
                                       length,
                                       HOOKSIG_TOKEN_QUERY,
                                       sizeof HOOKSIG_TOKEN_QUERY - 1,
                                       OUT_BYTES,
                                       HOOKSIG_TOO_LONG,
                                       NULL,
                                       0};
    hooksig_challenge_test_run(test, &over);
}

static void hooksig_challenge_test_short_output_refuses_challenge(ctest_t *test) {
    size_t length = hooksig_challenge_test_build_challenge(256);
    hooksig_challenge_expect_t short_out = {hooksig_challenge_test_query_bytes,
                                            length,
                                            HOOKSIG_TOKEN_QUERY,
                                            sizeof HOOKSIG_TOKEN_QUERY - 1,
                                            255,
                                            HOOKSIG_TOO_LONG,
                                            NULL,
                                            0};
    hooksig_challenge_test_run(test, &short_out);
}

static void hooksig_challenge_test_token_limit_is_256(ctest_t *test) {
    size_t length = hooksig_challenge_test_build_token(256);
    hooksig_challenge_expect_t fits = {hooksig_challenge_test_query_bytes,
                                       length,
                                       hooksig_challenge_test_query_bytes + (sizeof HOOKSIG_TOKEN_PREFIX - 1),
                                       256,
                                       OUT_BYTES,
                                       HOOKSIG_ANSWER,
                                       (const uint8_t *)"abc",
                                       3};
    hooksig_challenge_test_run(test, &fits);
    length = hooksig_challenge_test_build_token(257);
    hooksig_challenge_expect_t over = {hooksig_challenge_test_query_bytes,
                                       length,
                                       hooksig_challenge_test_query_bytes + (sizeof HOOKSIG_TOKEN_PREFIX - 1),
                                       257,
                                       OUT_BYTES,
                                       HOOKSIG_TOO_LONG,
                                       NULL,
                                       0};
    hooksig_challenge_test_run(test, &over);
}

static void hooksig_challenge_test_expected_token_limit_is_256(ctest_t *test) {
    memset(hooksig_challenge_test_token_bytes, 'b', sizeof hooksig_challenge_test_token_bytes);
    hooksig_challenge_expect_t expected_over = {
        (const uint8_t *)"hub.mode=subscribe&hub.verify_token=abc&hub.challenge=ok",
        strlen("hub.mode=subscribe&hub.verify_token=abc&hub.challenge=ok"),
        hooksig_challenge_test_token_bytes,
        sizeof hooksig_challenge_test_token_bytes,
        OUT_BYTES,
        HOOKSIG_TOO_LONG,
        NULL,
        0};
    hooksig_challenge_test_run(test, &expected_over);
}

static void hooksig_challenge_test_output_capacity_and_empty_challenge(ctest_t *test) {
    hooksig_challenge_expect_t small = {(const uint8_t *)"hub.mode=subscribe&hub.verify_token=verify-token"
                                                     "&hub.challenge=abc",
                                        strlen("hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc"),
                                        HOOKSIG_TOKEN_QUERY,
                                        sizeof HOOKSIG_TOKEN_QUERY - 1,
                                        2,
                                        HOOKSIG_TOO_LONG,
                                        NULL,
                                        0};
    hooksig_challenge_test_run(test, &small);
    hooksig_challenge_expect_t exact = {(const uint8_t *)"hub.mode=subscribe&hub.verify_token=verify-token"
                                                     "&hub.challenge=abc",
                                        strlen("hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc"),
                                        HOOKSIG_TOKEN_QUERY,
                                        sizeof HOOKSIG_TOKEN_QUERY - 1,
                                        3,
                                        HOOKSIG_ANSWER,
                                        (const uint8_t *)"abc",
                                        3};
    hooksig_challenge_test_run(test, &exact);
    hooksig_out_t out = {NULL, 0, 0xAB};
    hooksig_bytes_t query = {(const uint8_t *)"hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=",
                             strlen("hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=")};
    hooksig_bytes_t token = {HOOKSIG_TOKEN_QUERY, sizeof HOOKSIG_TOKEN_QUERY - 1};
    CHECK_EQ_I64(test, hooksig_challenge(query, token, &out), HOOKSIG_ANSWER);
    CHECK_EQ_U64(test, out.length, 0);
}

static void hooksig_challenge_test_null_arguments(ctest_t *test) {
    hooksig_out_t out = {hooksig_challenge_test_out_bytes, OUT_BYTES, 0xAB};
    hooksig_bytes_t good = {(const uint8_t *)"hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok",
                            strlen("hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=ok")};
    hooksig_bytes_t token = {HOOKSIG_TOKEN_QUERY, sizeof HOOKSIG_TOKEN_QUERY - 1};
    hooksig_out_t null_bytes = {NULL, 5, 0xAB};
    CHECK_EQ_I64(test, hooksig_challenge(good, token, NULL), HOOKSIG_BAD_BYTES);
    CHECK_EQ_I64(test, hooksig_challenge(good, token, &null_bytes), HOOKSIG_BAD_BYTES);
    CHECK_EQ_I64(test, hooksig_challenge((hooksig_bytes_t){NULL, 1}, token, &out), HOOKSIG_BAD_BYTES);
    CHECK_EQ_I64(test, hooksig_challenge(good, (hooksig_bytes_t){NULL, 1}, &out), HOOKSIG_BAD_BYTES);
    CHECK_EQ_I64(test, hooksig_challenge((hooksig_bytes_t){NULL, 0}, token, &out), HOOKSIG_MISSING);
    CHECK_EQ_I64(test, hooksig_challenge(good, (hooksig_bytes_t){NULL, 0}, &out), HOOKSIG_TOKEN_MISMATCH);
}

CTEST_SUITE("hooksig_challenge",
    {"good_handshake", hooksig_challenge_test_good_handshake},
    {"names_in_any_order", hooksig_challenge_test_names_in_any_order},
    {"percent_encoded_values", hooksig_challenge_test_percent_encoded_values},
    {"printable_challenge_boundaries", hooksig_challenge_test_printable_challenge_boundaries},
    {"good_token", hooksig_challenge_test_good_token},
    {"bad_token_is_mismatch", hooksig_challenge_test_bad_token_is_mismatch},
    {"not_subscribe_refused", hooksig_challenge_test_not_subscribe_refused},
    {"missing_fields_refused", hooksig_challenge_test_missing_fields_refused},
    {"repeated_names_refused", hooksig_challenge_test_repeated_names_refused},
    {"malformed_pairs_refused", hooksig_challenge_test_malformed_pairs_refused},
    {"unknown_parameters_and_extra_equals", hooksig_challenge_test_unknown_parameters_and_extra_equals},
    {"query_limit_is_2048", hooksig_challenge_test_query_limit_is_2048},
    {"challenge_limit_is_256", hooksig_challenge_test_challenge_limit_is_256},
    {"short_output_refuses_challenge", hooksig_challenge_test_short_output_refuses_challenge},
    {"token_limit_is_256", hooksig_challenge_test_token_limit_is_256},
    {"expected_token_limit_is_256", hooksig_challenge_test_expected_token_limit_is_256},
    {"output_capacity_and_empty_challenge", hooksig_challenge_test_output_capacity_and_empty_challenge},
    {"null_arguments", hooksig_challenge_test_null_arguments})
