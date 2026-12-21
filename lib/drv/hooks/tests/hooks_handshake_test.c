#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_HANDSHAKE_TEST_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_HANDSHAKE_TEST_INSTAGRAM_PATH[] = "/hooks/instagram";
static const uint8_t HOOKS_HANDSHAKE_TEST_QUERY[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc-123";
static const uint8_t HOOKS_HANDSHAKE_TEST_BAD_QUERY[] =
    "hub.mode=subscribe&hub.verify_token=wrong-token&hub.challenge=abc-123";
static const uint8_t HOOKS_HANDSHAKE_TEST_MISSING_QUERY[] = "hub.mode=subscribe&hub.challenge=abc-123";
static const uint8_t HOOKS_HANDSHAKE_TEST_REPEATED_QUERY[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.verify_token=verify-token&hub.challenge=abc-123";
static const uint8_t HOOKS_HANDSHAKE_TEST_BAD_PERCENT_QUERY[] =
    "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc%zz";
static const uint8_t HOOKS_HANDSHAKE_TEST_TOKEN[] = "verify-token";
static const uint8_t HOOKS_HANDSHAKE_TEST_ANSWER[] = "abc-123";
static const uint8_t HOOKS_HANDSHAKE_TEST_HEAD[] =
    "GET /hooks/page?hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc-123 HTTP/1.1\r\n\r\n";

static const hooks_config_t HOOKS_HANDSHAKE_TEST_CONFIG = {
    {HOOKS_HANDSHAKE_TEST_PAGE_PATH, sizeof HOOKS_HANDSHAKE_TEST_PAGE_PATH - 1},
    {HOOKS_HANDSHAKE_TEST_INSTAGRAM_PATH, sizeof HOOKS_HANDSHAKE_TEST_INSTAGRAM_PATH - 1}};

static uint8_t hooks_handshake_test_out[300];

static hooks_bytes_t hooks_handshake_test_span(const uint8_t *bytes, size_t length) {
    hooks_bytes_t result = {bytes, length};
    return result;
}

static hooks_challenge_t hooks_handshake_test_challenge(size_t capacity) {
    hooks_challenge_t out = {hooks_handshake_test_out, capacity, 123};
    return out;
}

static void hooks_handshake_test_good_handshake(ctest_t *test) {
    hooks_bytes_t query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_QUERY, sizeof HOOKS_HANDSHAKE_TEST_QUERY - 1);
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    hooks_challenge_t out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_CHALLENGE);
    CHECK_EQ_U64(test, out.length, 7);
    CHECK_EQ_MEM(test, out.bytes, out.length, HOOKS_HANDSHAKE_TEST_ANSWER, sizeof HOOKS_HANDSHAKE_TEST_ANSWER - 1);
}

static void hooks_handshake_test_good_handshake_from_head(ctest_t *test) {
    hooks_request_t request;
    hooks_challenge_t out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HANDSHAKE_TEST_CONFIG, HOOKS_HANDSHAKE_TEST_HEAD,
                                        sizeof HOOKS_HANDSHAKE_TEST_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, hooks_handshake_decide(request.query, token, &out), HOOKS_HANDSHAKE_CHALLENGE);
    CHECK_EQ_U64(test, out.length, 7);
    CHECK_EQ_MEM(test, out.bytes, out.length, HOOKS_HANDSHAKE_TEST_ANSWER, 7);
}

static void hooks_handshake_test_bad_token_refused(ctest_t *test) {
    hooks_bytes_t query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_BAD_QUERY,
                                                    sizeof HOOKS_HANDSHAKE_TEST_BAD_QUERY - 1);
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    hooks_challenge_t out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, out.length, 0);
}

static void hooks_handshake_test_bad_queries_refused(ctest_t *test) {
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    hooks_challenge_t out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    hooks_bytes_t query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_MISSING_QUERY,
                                                    sizeof HOOKS_HANDSHAKE_TEST_MISSING_QUERY - 1);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_REFUSED);
    query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_REPEATED_QUERY,
                                      sizeof HOOKS_HANDSHAKE_TEST_REPEATED_QUERY - 1);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_REFUSED);
    query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_BAD_PERCENT_QUERY,
                                      sizeof HOOKS_HANDSHAKE_TEST_BAD_PERCENT_QUERY - 1);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, out.length, 0);
}

static void hooks_handshake_test_output_capacity_and_empty_challenge(ctest_t *test) {
    static const uint8_t empty_query[] = "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=";
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    hooks_bytes_t query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_QUERY, sizeof HOOKS_HANDSHAKE_TEST_QUERY - 1);
    hooks_challenge_t out = hooks_handshake_test_challenge(6);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, out.length, 0);
    out = hooks_handshake_test_challenge(7);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_CHALLENGE);
    out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    query = hooks_handshake_test_span(empty_query, sizeof empty_query - 1);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_CHALLENGE);
    CHECK_EQ_U64(test, out.length, 0);
    hooks_challenge_t empty_out = {NULL, 0, 123};
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &empty_out), HOOKS_HANDSHAKE_CHALLENGE);
    CHECK_EQ_U64(test, empty_out.length, 0);
}

static void hooks_handshake_test_bad_arguments_refused(ctest_t *test) {
    hooks_bytes_t token = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_TOKEN, sizeof HOOKS_HANDSHAKE_TEST_TOKEN - 1);
    hooks_bytes_t query = hooks_handshake_test_span(HOOKS_HANDSHAKE_TEST_QUERY, sizeof HOOKS_HANDSHAKE_TEST_QUERY - 1);
    hooks_challenge_t out = hooks_handshake_test_challenge(sizeof hooks_handshake_test_out);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, NULL), HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, hooks_handshake_decide(hooks_handshake_test_span(NULL, 1), token, &out),
                 HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, hooks_handshake_test_span(NULL, 1), &out),
                 HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &out), HOOKS_HANDSHAKE_CHALLENGE);
    hooks_challenge_t bad_out = {NULL, 5, 123};
    CHECK_EQ_U64(test, hooks_handshake_decide(query, token, &bad_out), HOOKS_HANDSHAKE_REFUSED);
    CHECK_EQ_U64(test, bad_out.length, 0);
}

CTEST_SUITE("hooks_handshake",
    {"good_handshake", hooks_handshake_test_good_handshake},
    {"good_handshake_from_head", hooks_handshake_test_good_handshake_from_head},
    {"bad_token_refused", hooks_handshake_test_bad_token_refused},
    {"bad_queries_refused", hooks_handshake_test_bad_queries_refused},
    {"output_capacity_and_empty_challenge", hooks_handshake_test_output_capacity_and_empty_challenge},
    {"bad_arguments_refused", hooks_handshake_test_bad_arguments_refused})
