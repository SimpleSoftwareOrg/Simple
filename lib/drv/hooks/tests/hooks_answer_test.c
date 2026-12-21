#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_ANSWER_TEST_STORED[] =
    "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const uint8_t HOOKS_ANSWER_TEST_CHALLENGE[] =
    "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 7\r\n"
    "Connection: close\r\n\r\nabc-123";
static const uint8_t HOOKS_ANSWER_TEST_CHALLENGE_BYTES[] = "abc-123";
static const uint8_t HOOKS_ANSWER_TEST_BAD_REQUEST[] =
    "HTTP/1.1 400 Bad Request\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 12\r\n"
    "Connection: close\r\n\r\nBad Request\n";
static const uint8_t HOOKS_ANSWER_TEST_FORBIDDEN[] =
    "HTTP/1.1 403 Forbidden\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 10\r\n"
    "Connection: close\r\n\r\nForbidden\n";
static const uint8_t HOOKS_ANSWER_TEST_NOT_FOUND[] =
    "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 10\r\n"
    "Connection: close\r\n\r\nNot Found\n";
static const uint8_t HOOKS_ANSWER_TEST_TOO_LARGE[] =
    "HTTP/1.1 413 Content Too Large\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 18\r\n"
    "Connection: close\r\n\r\nContent Too Large\n";
static const uint8_t HOOKS_ANSWER_TEST_INTERNAL[] =
    "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 22\r\n"
    "Connection: close\r\n\r\nInternal Server Error\n";
static const uint8_t HOOKS_ANSWER_TEST_UNAVAILABLE[] =
    "HTTP/1.1 503 Service Unavailable\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 20\r\n"
    "Retry-After: 2\r\nConnection: close\r\n\r\nService Unavailable\n";
static const uint8_t HOOKS_ANSWER_TEST_CHALLENGE_MAX_PREFIX[] =
    "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 256\r\n"
    "Connection: close\r\n\r\n";

static uint8_t hooks_answer_test_out[1024];
static uint8_t hooks_answer_test_body[257];

static hooks_bytes_t hooks_answer_test_span(const uint8_t *bytes, size_t length) {
    hooks_bytes_t result = {bytes, length};
    return result;
}

static void hooks_answer_test_exact(ctest_t *test, const hooks_answer_t *answer, const uint8_t *expected,
                                    size_t expected_length) {
    memset(hooks_answer_test_out, 0x5A, sizeof hooks_answer_test_out);
    size_t written = hooks_answer_write(answer, hooks_answer_test_out, sizeof hooks_answer_test_out);
    CHECK_EQ_U64(test, written, expected_length);
    CHECK_EQ_MEM(test, hooks_answer_test_out, written, expected, expected_length);
}

static void hooks_answer_test_stored_and_challenge(ctest_t *test) {
    hooks_answer_t stored = {HOOKS_ANSWER_STORED, 200, {NULL, 0}};
    hooks_answer_test_exact(test, &stored, HOOKS_ANSWER_TEST_STORED, sizeof HOOKS_ANSWER_TEST_STORED - 1);
    hooks_answer_t challenge = {HOOKS_ANSWER_CHALLENGE, 200,
                                hooks_answer_test_span(HOOKS_ANSWER_TEST_CHALLENGE_BYTES,
                                                       sizeof HOOKS_ANSWER_TEST_CHALLENGE_BYTES - 1)};
    hooks_answer_test_exact(test, &challenge, HOOKS_ANSWER_TEST_CHALLENGE, sizeof HOOKS_ANSWER_TEST_CHALLENGE - 1);
    challenge.body = hooks_answer_test_span(NULL, 0);
    hooks_answer_test_exact(test, &challenge, HOOKS_ANSWER_TEST_STORED, sizeof HOOKS_ANSWER_TEST_STORED - 1);
}

static void hooks_answer_test_challenge_max_bytes(ctest_t *test) {
    memset(hooks_answer_test_body, 'a', 256);
    hooks_answer_t challenge = {HOOKS_ANSWER_CHALLENGE, 200, hooks_answer_test_span(hooks_answer_test_body, 256)};
    size_t written = hooks_answer_write(&challenge, hooks_answer_test_out, sizeof hooks_answer_test_out);
    size_t prefix_length = sizeof HOOKS_ANSWER_TEST_CHALLENGE_MAX_PREFIX - 1;
    CHECK_EQ_U64(test, written, prefix_length + 256);
    CHECK_EQ_MEM(test, hooks_answer_test_out, prefix_length, HOOKS_ANSWER_TEST_CHALLENGE_MAX_PREFIX, prefix_length);
    CHECK_EQ_MEM(test, hooks_answer_test_out + prefix_length, 256, hooks_answer_test_body, 256);
}

static void hooks_answer_test_each_refusal_exact(ctest_t *test) {
    hooks_answer_t bad_request = {HOOKS_ANSWER_REFUSAL, 400, {NULL, 0}};
    hooks_answer_test_exact(test, &bad_request, HOOKS_ANSWER_TEST_BAD_REQUEST,
                            sizeof HOOKS_ANSWER_TEST_BAD_REQUEST - 1);
    hooks_answer_t forbidden = {HOOKS_ANSWER_REFUSAL, 403, {NULL, 0}};
    hooks_answer_test_exact(test, &forbidden, HOOKS_ANSWER_TEST_FORBIDDEN, sizeof HOOKS_ANSWER_TEST_FORBIDDEN - 1);
    hooks_answer_t not_found = {HOOKS_ANSWER_REFUSAL, 404, {NULL, 0}};
    hooks_answer_test_exact(test, &not_found, HOOKS_ANSWER_TEST_NOT_FOUND, sizeof HOOKS_ANSWER_TEST_NOT_FOUND - 1);
    hooks_answer_t too_large = {HOOKS_ANSWER_REFUSAL, 413, {NULL, 0}};
    hooks_answer_test_exact(test, &too_large, HOOKS_ANSWER_TEST_TOO_LARGE, sizeof HOOKS_ANSWER_TEST_TOO_LARGE - 1);
    hooks_answer_t internal = {HOOKS_ANSWER_REFUSAL, 500, {NULL, 0}};
    hooks_answer_test_exact(test, &internal, HOOKS_ANSWER_TEST_INTERNAL, sizeof HOOKS_ANSWER_TEST_INTERNAL - 1);
    hooks_answer_t unavailable = {HOOKS_ANSWER_REFUSAL, 503, {NULL, 0}};
    hooks_answer_test_exact(test, &unavailable, HOOKS_ANSWER_TEST_UNAVAILABLE,
                            sizeof HOOKS_ANSWER_TEST_UNAVAILABLE - 1);
}

static void hooks_answer_test_refusal_body_is_per_status(ctest_t *test) {
    hooks_answer_t first = {HOOKS_ANSWER_REFUSAL, 403, {NULL, 0}};
    hooks_answer_t second = {HOOKS_ANSWER_REFUSAL, 403, {NULL, 0}};
    size_t first_length = hooks_answer_write(&first, hooks_answer_test_out, sizeof hooks_answer_test_out);
    memcpy(hooks_answer_test_body, hooks_answer_test_out, first_length);
    memset(hooks_answer_test_out, 0, sizeof hooks_answer_test_out);
    size_t second_length = hooks_answer_write(&second, hooks_answer_test_out, sizeof hooks_answer_test_out);
    CHECK_EQ_U64(test, first_length, sizeof HOOKS_ANSWER_TEST_FORBIDDEN - 1);
    CHECK_EQ_U64(test, second_length, first_length);
    CHECK_EQ_MEM(test, hooks_answer_test_out, second_length, hooks_answer_test_body, first_length);
}

static void hooks_answer_test_unsound_answers_write_nothing(ctest_t *test) {
    hooks_answer_t answer = {HOOKS_ANSWER_STORED, 403, {NULL, 0}};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_STORED, 200, hooks_answer_test_span(hooks_answer_test_body, 1)};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_CHALLENGE, 403, hooks_answer_test_span(hooks_answer_test_body, 1)};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_CHALLENGE, 200, hooks_answer_test_span(hooks_answer_test_body, 257)};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_REFUSAL, 200, {NULL, 0}};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_REFUSAL, 418, {NULL, 0}};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_REFUSAL, 403, hooks_answer_test_span(hooks_answer_test_body, 1)};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    CHECK_EQ_U64(test, hooks_answer_write(NULL, hooks_answer_test_out, sizeof hooks_answer_test_out), 0);
    answer = (hooks_answer_t){HOOKS_ANSWER_STORED, 200, {NULL, 0}};
    CHECK_EQ_U64(test, hooks_answer_write(&answer, NULL, sizeof hooks_answer_test_out), 0);
}

static void hooks_answer_test_short_buffer_returns_zero(ctest_t *test) {
    hooks_answer_t challenge = {HOOKS_ANSWER_CHALLENGE, 200,
                                hooks_answer_test_span(HOOKS_ANSWER_TEST_CHALLENGE_BYTES,
                                                       sizeof HOOKS_ANSWER_TEST_CHALLENGE_BYTES - 1)};
    size_t needed = sizeof HOOKS_ANSWER_TEST_CHALLENGE - 1;
    memset(hooks_answer_test_out, 0x5A, sizeof hooks_answer_test_out);
    CHECK_EQ_U64(test, hooks_answer_write(&challenge, hooks_answer_test_out, needed), needed);
    memset(hooks_answer_test_out, 0x5A, sizeof hooks_answer_test_out);
    CHECK_EQ_U64(test, hooks_answer_write(&challenge, hooks_answer_test_out, needed - 1), 0);
    CHECK_EQ_U64(test, hooks_answer_test_out[needed - 1], 0x5A);
    CHECK_EQ_U64(test, hooks_answer_write(&challenge, hooks_answer_test_out, 0), 0);
}

CTEST_SUITE("hooks_answer",
    {"stored_and_challenge", hooks_answer_test_stored_and_challenge},
    {"challenge_max_bytes", hooks_answer_test_challenge_max_bytes},
    {"each_refusal_exact", hooks_answer_test_each_refusal_exact},
    {"refusal_body_is_per_status", hooks_answer_test_refusal_body_is_per_status},
    {"unsound_answers_write_nothing", hooks_answer_test_unsound_answers_write_nothing},
    {"short_buffer_returns_zero", hooks_answer_test_short_buffer_returns_zero})
