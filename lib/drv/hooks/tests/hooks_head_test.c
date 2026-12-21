#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_HEAD_TEST_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_HEAD_TEST_INSTAGRAM_PATH[] = "/hooks/instagram";
static const uint8_t HOOKS_HEAD_TEST_POST[] = "POST";
static const uint8_t HOOKS_HEAD_TEST_GET[] = "GET";
static const uint8_t HOOKS_HEAD_TEST_PUT[] = "PUT";
static const uint8_t HOOKS_HEAD_TEST_PAGE_TARGET[] = "/hooks/page";
static const uint8_t HOOKS_HEAD_TEST_INSTAGRAM_TARGET[] = "/hooks/instagram";
static const uint8_t HOOKS_HEAD_TEST_UNKNOWN_TARGET[] = "/hooks/other";
static const uint8_t HOOKS_HEAD_TEST_UPPER_TARGET[] = "/hooks/Page";
static const uint8_t HOOKS_HEAD_TEST_PAGE_QUERY_TARGET[] =
    "/hooks/page?hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc";
static const uint8_t HOOKS_HEAD_TEST_PAGE_QUERY[] = "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=abc";
static const uint8_t HOOKS_HEAD_TEST_INSTAGRAM_QUERY_TARGET[] = "/hooks/instagram?x=1&y=2";
static const uint8_t HOOKS_HEAD_TEST_INSTAGRAM_QUERY[] = "x=1&y=2";
static const uint8_t HOOKS_HEAD_TEST_SIGNATURE_VALUE[] =
    "sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
static const uint8_t HOOKS_HEAD_TEST_SIGNATURE_LINE[] =
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n";
static const uint8_t HOOKS_HEAD_TEST_SIGNATURE_LOWER_LINE[] =
    "x-hub-signature-256: \t sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843 \t\r\n";
static const uint8_t HOOKS_HEAD_TEST_DOUBLE_SIGNATURE[] =
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n"
    "x-hub-signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n";
static const uint8_t HOOKS_HEAD_TEST_DOUBLE_LENGTH[] =
    "Content-Length: 28\r\nX-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n";
static const uint8_t HOOKS_HEAD_TEST_CHUNKED[] =
    "Transfer-Encoding: chunked\r\nX-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_28[] = "28";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_MAX[] = "1048576";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_OVER[] = "1048577";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_ZERO[] = "0";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_LEADING_ZERO[] = "01";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_LETTER[] = "1a";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_PLUS[] = "+1";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_MINUS[] = "-1";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_SPACE[] = "1 0";
static const uint8_t HOOKS_HEAD_TEST_LENGTH_1[] = "1";

static const hooks_bytes_t HOOKS_HEAD_TEST_BAD_LENGTHS[] = {
    {HOOKS_HEAD_TEST_LENGTH_ZERO, sizeof HOOKS_HEAD_TEST_LENGTH_ZERO - 1},
    {HOOKS_HEAD_TEST_LENGTH_LEADING_ZERO, sizeof HOOKS_HEAD_TEST_LENGTH_LEADING_ZERO - 1},
    {HOOKS_HEAD_TEST_LENGTH_LETTER, sizeof HOOKS_HEAD_TEST_LENGTH_LETTER - 1},
    {HOOKS_HEAD_TEST_LENGTH_PLUS, sizeof HOOKS_HEAD_TEST_LENGTH_PLUS - 1},
    {HOOKS_HEAD_TEST_LENGTH_MINUS, sizeof HOOKS_HEAD_TEST_LENGTH_MINUS - 1},
    {HOOKS_HEAD_TEST_LENGTH_SPACE, sizeof HOOKS_HEAD_TEST_LENGTH_SPACE - 1}};

static const hooks_config_t HOOKS_HEAD_TEST_CONFIG = {
    {HOOKS_HEAD_TEST_PAGE_PATH, sizeof HOOKS_HEAD_TEST_PAGE_PATH - 1},
    {HOOKS_HEAD_TEST_INSTAGRAM_PATH, sizeof HOOKS_HEAD_TEST_INSTAGRAM_PATH - 1}};

typedef struct hooks_head_test_spec_t {
    const uint8_t *method;
    size_t method_length;
    const uint8_t *target;
    size_t target_length;
    const uint8_t *extra;
    size_t extra_length;
} hooks_head_test_spec_t;

typedef struct hooks_head_test_case_t {
    hooks_head_test_spec_t spec;
    uint16_t status;
} hooks_head_test_case_t;

static uint8_t hooks_head_test_buffer[10000];
static uint8_t hooks_head_test_extra[9000];

static size_t hooks_head_test_append(uint8_t *out, size_t used, const uint8_t *bytes, size_t length) {
    if (length > 0) memcpy(out + used, bytes, length);
    return used + length;
}

static hooks_bytes_t hooks_head_test_span(const uint8_t *bytes, size_t length) {
    hooks_bytes_t result = {bytes, length};
    return result;
}

static size_t hooks_head_test_build(const hooks_head_test_spec_t *spec, uint8_t *out) {
    static const uint8_t space[] = " ";
    static const uint8_t version[] = " HTTP/1.1\r\n";
    static const uint8_t ending[] = "\r\n";
    size_t used = 0;
    used = hooks_head_test_append(out, used, spec->method, spec->method_length);
    used = hooks_head_test_append(out, used, space, sizeof space - 1);
    used = hooks_head_test_append(out, used, spec->target, spec->target_length);
    used = hooks_head_test_append(out, used, version, sizeof version - 1);
    used = hooks_head_test_append(out, used, spec->extra, spec->extra_length);
    used = hooks_head_test_append(out, used, ending, sizeof ending - 1);
    return used;
}

static hooks_head_rc_t hooks_head_test_run(const hooks_head_test_spec_t *spec, hooks_request_t *request) {
    size_t length = hooks_head_test_build(spec, hooks_head_test_buffer);
    return hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, length, request);
}

static size_t hooks_head_test_post_extra(const uint8_t *length, size_t length_size, const uint8_t *rest, size_t rest_size) {
    static const uint8_t prefix[] = "Content-Length: ";
    static const uint8_t ending[] = "\r\n";
    size_t used = 0;
    if (length_size > 0) {
        used = hooks_head_test_append(hooks_head_test_extra, used, prefix, sizeof prefix - 1);
        used = hooks_head_test_append(hooks_head_test_extra, used, length, length_size);
        used = hooks_head_test_append(hooks_head_test_extra, used, ending, sizeof ending - 1);
    }
    return hooks_head_test_append(hooks_head_test_extra, used, rest, rest_size);
}

static hooks_head_test_spec_t hooks_head_test_post_spec(size_t extra_length) {
    hooks_head_test_spec_t spec = {HOOKS_HEAD_TEST_POST, sizeof HOOKS_HEAD_TEST_POST - 1, HOOKS_HEAD_TEST_PAGE_TARGET,
                                   sizeof HOOKS_HEAD_TEST_PAGE_TARGET - 1, hooks_head_test_extra, extra_length};
    return spec;
}

static size_t hooks_head_test_padded(size_t total, uint8_t *out) {
    static const uint8_t prefix[] = "POST /hooks/page HTTP/1.1\r\nContent-Length: 1\r\nX-Hub-Signature-256: ";
    static const uint8_t signature[] =
        "sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
    static const uint8_t pad_prefix[] = "\r\nX-Pad: ";
    static const uint8_t ending[] = "\r\n\r\n";
    size_t used = 0;
    used = hooks_head_test_append(out, used, prefix, sizeof prefix - 1);
    used = hooks_head_test_append(out, used, signature, sizeof signature - 1);
    used = hooks_head_test_append(out, used, pad_prefix, sizeof pad_prefix - 1);
    size_t pad_length = total - used - (sizeof ending - 1);
    memset(out + used, 'p', pad_length);
    used += pad_length;
    return hooks_head_test_append(out, used, ending, sizeof ending - 1);
}

static void hooks_head_test_raw_status(ctest_t *test, const uint8_t *bytes, size_t length, uint16_t wanted) {
    hooks_request_t request;
    hooks_head_rc_t result = hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, bytes, length, &request);
    CHECK_EQ_U64(test, result, HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, wanted);
}

static void hooks_head_test_limits_and_status_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, HOOKS_HEAD_BYTES_MAX, 8192);
    CHECK_EQ_U64(test, HOOKS_BODY_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, HOOKS_PATH_BYTES_MAX, 64);
    CHECK_EQ_U64(test, HOOKS_CHALLENGE_BYTES_MAX, 256);
    CHECK_EQ_U64(test, HOOKS_STATUS_OK, 200);
    CHECK_EQ_U64(test, HOOKS_STATUS_BAD_REQUEST, 400);
    CHECK_EQ_U64(test, HOOKS_STATUS_FORBIDDEN, 403);
    CHECK_EQ_U64(test, HOOKS_STATUS_NOT_FOUND, 404);
    CHECK_EQ_U64(test, HOOKS_STATUS_TOO_LARGE, 413);
    CHECK_EQ_U64(test, HOOKS_STATUS_INTERNAL, 500);
    CHECK_EQ_U64(test, HOOKS_STATUS_UNAVAILABLE, 503);
    CHECK_EQ_U64(test, HOOKS_PRODUCT_NONE, 0);
    CHECK_EQ_U64(test, HOOKS_PRODUCT_PAGE, 1);
    CHECK_EQ_U64(test, HOOKS_PRODUCT_INSTAGRAM, 2);
    CHECK_EQ_U64(test, HOOKS_ROUTE_NONE, 0);
    CHECK_EQ_U64(test, HOOKS_ROUTE_DELIVERY_PAGE, 1);
    CHECK_EQ_U64(test, HOOKS_ROUTE_DELIVERY_INSTAGRAM, 2);
    CHECK_EQ_U64(test, HOOKS_ROUTE_HANDSHAKE_PAGE, 3);
    CHECK_EQ_U64(test, HOOKS_ROUTE_HANDSHAKE_INSTAGRAM, 4);
    CHECK_EQ_U64(test, sizeof HOOKS_HEAD_TEST_SIGNATURE_VALUE - 1, 71);
}

static void hooks_head_test_codes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, HOOKS_HEAD_NEED_MORE, 0);
    CHECK_EQ_U64(test, HOOKS_HEAD_ADMITTED, 1);
    CHECK_EQ_U64(test, HOOKS_HEAD_REFUSED, 2);
    CHECK_EQ_U64(test, HOOKS_BODY_STORE, 0);
    CHECK_EQ_U64(test, HOOKS_BODY_REFUSED_SIGNATURE, 1);
    CHECK_EQ_U64(test, HOOKS_HANDSHAKE_CHALLENGE, 0);
    CHECK_EQ_U64(test, HOOKS_HANDSHAKE_REFUSED, 1);
    CHECK_EQ_U64(test, HOOKS_ANSWER_STORED, 0);
    CHECK_EQ_U64(test, HOOKS_ANSWER_CHALLENGE, 1);
    CHECK_EQ_U64(test, HOOKS_ANSWER_REFUSAL, 2);
    CHECK_EQ_U64(test, HOOKS_RESULT_BAD_REQUEST, 0);
    CHECK_EQ_U64(test, HOOKS_RESULT_NOT_FOUND, 1);
    CHECK_EQ_U64(test, HOOKS_RESULT_TOO_LARGE, 2);
    CHECK_EQ_U64(test, HOOKS_RESULT_FORBIDDEN, 3);
    CHECK_EQ_U64(test, HOOKS_RESULT_INTERNAL, 4);
    CHECK_EQ_U64(test, HOOKS_RESULT_ACCEPTED, 5);
    CHECK_EQ_U64(test, HOOKS_RESULT_HANDSHAKE, 6);
}

static void hooks_head_test_post_page_route(ctest_t *test) {
    size_t extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_28, sizeof HOOKS_HEAD_TEST_LENGTH_28 - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    hooks_request_t request;
    size_t head_length = hooks_head_test_build(&spec, hooks_head_test_buffer);
    memcpy(hooks_head_test_buffer + head_length, "body", 4);
    hooks_head_rc_t result =
        hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, head_length + 4, &request);
    CHECK_EQ_U64(test, result, HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.route, HOOKS_ROUTE_DELIVERY_PAGE);
    CHECK_EQ_U64(test, request.product, 1);
    CHECK_EQ_U64(test, request.head_bytes, head_length);
    CHECK_EQ_U64(test, request.body_bytes, 28);
    CHECK_EQ_U64(test, request.signature.length, 71);
    CHECK_EQ_MEM(test, request.signature.bytes, request.signature.length, HOOKS_HEAD_TEST_SIGNATURE_VALUE, 71);
    CHECK_EQ_U64(test, request.query.length, 0);
}

static void hooks_head_test_post_instagram_route(ctest_t *test) {
    size_t extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_28, sizeof HOOKS_HEAD_TEST_LENGTH_28 - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    hooks_request_t request;
    spec.target = HOOKS_HEAD_TEST_INSTAGRAM_TARGET;
    spec.target_length = sizeof HOOKS_HEAD_TEST_INSTAGRAM_TARGET - 1;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.route, HOOKS_ROUTE_DELIVERY_INSTAGRAM);
    CHECK_EQ_U64(test, request.product, 2);
    CHECK_EQ_U64(test, request.body_bytes, 28);
}

static void hooks_head_test_get_page_route(ctest_t *test) {
    hooks_head_test_spec_t spec = {HOOKS_HEAD_TEST_GET, sizeof HOOKS_HEAD_TEST_GET - 1,
                                   HOOKS_HEAD_TEST_PAGE_QUERY_TARGET, sizeof HOOKS_HEAD_TEST_PAGE_QUERY_TARGET - 1,
                                   NULL, 0};
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.route, HOOKS_ROUTE_HANDSHAKE_PAGE);
    CHECK_EQ_U64(test, request.product, 1);
    CHECK_EQ_U64(test, request.body_bytes, 0);
    CHECK_EQ_U64(test, request.signature.length, 0);
    CHECK_EQ_U64(test, request.query.length, sizeof HOOKS_HEAD_TEST_PAGE_QUERY - 1);
    CHECK_EQ_MEM(test, request.query.bytes, request.query.length, HOOKS_HEAD_TEST_PAGE_QUERY,
                 sizeof HOOKS_HEAD_TEST_PAGE_QUERY - 1);
}

static void hooks_head_test_get_instagram_route(ctest_t *test) {
    hooks_head_test_spec_t spec = {HOOKS_HEAD_TEST_GET, sizeof HOOKS_HEAD_TEST_GET - 1,
                                   HOOKS_HEAD_TEST_INSTAGRAM_QUERY_TARGET,
                                   sizeof HOOKS_HEAD_TEST_INSTAGRAM_QUERY_TARGET - 1, NULL, 0};
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.route, HOOKS_ROUTE_HANDSHAKE_INSTAGRAM);
    CHECK_EQ_U64(test, request.product, 2);
    CHECK_EQ_U64(test, request.query.length, sizeof HOOKS_HEAD_TEST_INSTAGRAM_QUERY - 1);
    CHECK_EQ_MEM(test, request.query.bytes, request.query.length, HOOKS_HEAD_TEST_INSTAGRAM_QUERY,
                 sizeof HOOKS_HEAD_TEST_INSTAGRAM_QUERY - 1);
}

static void hooks_head_test_get_without_query_is_handshake(ctest_t *test) {
    hooks_head_test_spec_t spec = {HOOKS_HEAD_TEST_GET, sizeof HOOKS_HEAD_TEST_GET - 1, HOOKS_HEAD_TEST_PAGE_TARGET,
                                   sizeof HOOKS_HEAD_TEST_PAGE_TARGET - 1, NULL, 0};
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.route, HOOKS_ROUTE_HANDSHAKE_PAGE);
    CHECK_EQ_U64(test, request.query.length, 0);
}

static void hooks_head_test_other_routes_are_not_found(ctest_t *test) {
    size_t extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_28, sizeof HOOKS_HEAD_TEST_LENGTH_28 - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_case_t cases[] = {
        {{HOOKS_HEAD_TEST_PUT, 3, HOOKS_HEAD_TEST_PAGE_TARGET, 11, hooks_head_test_extra, extra_length}, 404},
        {{HOOKS_HEAD_TEST_POST, 4, HOOKS_HEAD_TEST_PAGE_QUERY_TARGET, sizeof HOOKS_HEAD_TEST_PAGE_QUERY_TARGET - 1,
          hooks_head_test_extra, extra_length}, 404},
        {{HOOKS_HEAD_TEST_GET, 3, HOOKS_HEAD_TEST_UNKNOWN_TARGET, sizeof HOOKS_HEAD_TEST_UNKNOWN_TARGET - 1, NULL, 0},
         404},
        {{HOOKS_HEAD_TEST_POST, 4, HOOKS_HEAD_TEST_UNKNOWN_TARGET, sizeof HOOKS_HEAD_TEST_UNKNOWN_TARGET - 1,
          hooks_head_test_extra, extra_length}, 404},
        {{HOOKS_HEAD_TEST_GET, 3, HOOKS_HEAD_TEST_UPPER_TARGET, sizeof HOOKS_HEAD_TEST_UPPER_TARGET - 1, NULL, 0},
         404}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        hooks_request_t request;
        CHECK_EQ_U64(test, hooks_head_test_run(&cases[index].spec, &request), HOOKS_HEAD_REFUSED);
        CHECK_EQ_U64(test, request.status, cases[index].status);
    }
}

static void hooks_head_test_head_limit(ctest_t *test) {
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_test_padded(8192, hooks_head_test_buffer), 8192);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 8192, &request),
                 HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.head_bytes, 8192);
    CHECK_EQ_U64(test, hooks_head_test_padded(8193, hooks_head_test_buffer), 8193);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 8193, &request),
                 HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
}

static void hooks_head_test_incomplete_and_unterminated_limit(ctest_t *test) {
    hooks_request_t request;
    memset(hooks_head_test_buffer, 'a', sizeof hooks_head_test_buffer);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 0, &request),
                 HOOKS_HEAD_NEED_MORE);
    CHECK_EQ_U64(test, request.status, 0);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 8191, &request),
                 HOOKS_HEAD_NEED_MORE);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 8192, &request),
                 HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_HEAD_TEST_CONFIG, hooks_head_test_buffer, 9000, &request),
                 HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
}

static void hooks_head_test_body_length_limit(ctest_t *test) {
    hooks_request_t request;
    size_t extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_MAX, sizeof HOOKS_HEAD_TEST_LENGTH_MAX - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.body_bytes, 1048576);
    extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_OVER, sizeof HOOKS_HEAD_TEST_LENGTH_OVER - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 413);
}

static void hooks_head_test_bad_body_lengths(ctest_t *test) {
    hooks_request_t request;
    for (size_t index = 0; index < sizeof HOOKS_HEAD_TEST_BAD_LENGTHS / sizeof HOOKS_HEAD_TEST_BAD_LENGTHS[0]; index++) {
        hooks_bytes_t value = HOOKS_HEAD_TEST_BAD_LENGTHS[index];
        size_t extra_length = hooks_head_test_post_extra(
            value.bytes, value.length, HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
        hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
        CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
        CHECK_EQ_U64(test, request.status, 400);
    }
    size_t extra_length =
        hooks_head_test_post_extra(HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1,
                                   HOOKS_HEAD_TEST_SIGNATURE_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.body_bytes, 1);
}

static void hooks_head_test_missing_and_duplicate_framing(ctest_t *test) {
    hooks_request_t request;
    size_t extra_length =
        hooks_head_test_post_extra(HOOKS_HEAD_TEST_LENGTH_1, 0, HOOKS_HEAD_TEST_SIGNATURE_LINE,
                                   sizeof HOOKS_HEAD_TEST_SIGNATURE_LINE - 1);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
    extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1, HOOKS_HEAD_TEST_DOUBLE_LENGTH,
        sizeof HOOKS_HEAD_TEST_DOUBLE_LENGTH - 1);
    spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
    extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1,
        HOOKS_HEAD_TEST_CHUNKED, sizeof HOOKS_HEAD_TEST_CHUNKED - 1);
    spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
    extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1,
        HOOKS_HEAD_TEST_DOUBLE_SIGNATURE, sizeof HOOKS_HEAD_TEST_DOUBLE_SIGNATURE - 1);
    spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
}

static void hooks_head_test_signature_header_rules(ctest_t *test) {
    hooks_request_t request;
    size_t extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1, NULL, 0);
    hooks_head_test_spec_t spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.status, 200);
    CHECK_EQ_U64(test, request.signature.length, 0);
    extra_length = hooks_head_test_post_extra(
        HOOKS_HEAD_TEST_LENGTH_1, sizeof HOOKS_HEAD_TEST_LENGTH_1 - 1,
        HOOKS_HEAD_TEST_SIGNATURE_LOWER_LINE, sizeof HOOKS_HEAD_TEST_SIGNATURE_LOWER_LINE - 1);
    spec = hooks_head_test_post_spec(extra_length);
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.signature.length, 71);
    CHECK_EQ_MEM(test, request.signature.bytes, request.signature.length, HOOKS_HEAD_TEST_SIGNATURE_VALUE, 71);
}

static void hooks_head_test_get_framing_headers_refused(ctest_t *test) {
    static const uint8_t length_line[] = "Content-Length: 1\r\n";
    static const uint8_t transfer_line[] = "Transfer-Encoding: chunked\r\n";
    hooks_head_test_spec_t spec = {HOOKS_HEAD_TEST_GET, sizeof HOOKS_HEAD_TEST_GET - 1,
                                   HOOKS_HEAD_TEST_PAGE_TARGET, sizeof HOOKS_HEAD_TEST_PAGE_TARGET - 1, length_line,
                                   sizeof length_line - 1};
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
    spec.extra = transfer_line;
    spec.extra_length = sizeof transfer_line - 1;
    CHECK_EQ_U64(test, hooks_head_test_run(&spec, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 400);
}

static void hooks_head_test_malformed_heads_refused(ctest_t *test) {
    static const uint8_t bad_version[] = "POST /hooks/page HTTP/1.0\r\n\r\n";
    static const uint8_t bad_ending[] = "POST /hooks/page HTTP/1.1\n\r\nX: y\r\n\r\n";
    static const uint8_t double_space[] = "POST  /hooks/page HTTP/1.1\r\n\r\n";
    static const uint8_t bad_header[] = "POST /hooks/page HTTP/1.1\r\nBad Header: x\r\n\r\n";
    static const uint8_t folded[] = "POST /hooks/page HTTP/1.1\r\nFold: a\r\n b\r\n\r\n";
    static const uint8_t control[] = "POST /hooks/page HTTP/1.1\r\nX: a\x01" "b\r\n\r\n";
    static const uint8_t empty_line[] = "\r\n\r\n";
    hooks_head_test_raw_status(test, bad_version, sizeof bad_version - 1, 400);
    hooks_head_test_raw_status(test, bad_ending, sizeof bad_ending - 1, 400);
    hooks_head_test_raw_status(test, double_space, sizeof double_space - 1, 400);
    hooks_head_test_raw_status(test, bad_header, sizeof bad_header - 1, 400);
    hooks_head_test_raw_status(test, folded, sizeof folded - 1, 400);
    hooks_head_test_raw_status(test, control, sizeof control - 1, 400);
    hooks_head_test_raw_status(test, empty_line, sizeof empty_line - 1, 400);
}

static void hooks_head_test_config_rules(ctest_t *test) {
    uint8_t path_bytes[65];
    hooks_config_t config = HOOKS_HEAD_TEST_CONFIG;
    memset(path_bytes, 'a', sizeof path_bytes);
    path_bytes[0] = '/';
    config.page_path = hooks_head_test_span(path_bytes, 64);
    CHECK(test, hooks_config_ok(&config));
    config.page_path.length = 65;
    CHECK(test, !hooks_config_ok(&config));
    config.page_path.length = 0;
    CHECK(test, !hooks_config_ok(&config));
    config.page_path = hooks_head_test_span(path_bytes, 64);
    path_bytes[0] = 'x';
    CHECK(test, !hooks_config_ok(&config));
    path_bytes[0] = '/';
    path_bytes[1] = 'A';
    CHECK(test, !hooks_config_ok(&config));
    path_bytes[1] = '.';
    CHECK(test, !hooks_config_ok(&config));
    path_bytes[1] = '?';
    CHECK(test, !hooks_config_ok(&config));
    CHECK(test, !hooks_config_ok(NULL));
}

static void hooks_head_test_argument_rules(ctest_t *test) {
    hooks_config_t config = HOOKS_HEAD_TEST_CONFIG;
    hooks_request_t request;
    CHECK_EQ_U64(test, hooks_head_check(NULL, hooks_head_test_buffer, 0, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    CHECK_EQ_U64(test, hooks_head_check(&config, NULL, 0, &request), HOOKS_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    CHECK_EQ_U64(test, hooks_head_check(&config, hooks_head_test_buffer, 1, NULL), HOOKS_HEAD_REFUSED);
}

CTEST_SUITE("hooks_head",
    {"limits_and_status_pinned", hooks_head_test_limits_and_status_pinned},
    {"codes_pinned", hooks_head_test_codes_pinned},
    {"post_page_route", hooks_head_test_post_page_route},
    {"post_instagram_route", hooks_head_test_post_instagram_route},
    {"get_page_route", hooks_head_test_get_page_route},
    {"get_instagram_route", hooks_head_test_get_instagram_route},
    {"get_without_query_is_handshake", hooks_head_test_get_without_query_is_handshake},
    {"other_routes_are_not_found", hooks_head_test_other_routes_are_not_found},
    {"head_limit", hooks_head_test_head_limit},
    {"incomplete_and_unterminated_limit", hooks_head_test_incomplete_and_unterminated_limit},
    {"body_length_limit", hooks_head_test_body_length_limit},
    {"bad_body_lengths", hooks_head_test_bad_body_lengths},
    {"missing_and_duplicate_framing", hooks_head_test_missing_and_duplicate_framing},
    {"signature_header_rules", hooks_head_test_signature_header_rules},
    {"get_framing_headers_refused", hooks_head_test_get_framing_headers_refused},
    {"malformed_heads_refused", hooks_head_test_malformed_heads_refused},
    {"config_rules", hooks_head_test_config_rules},
    {"argument_rules", hooks_head_test_argument_rules})
