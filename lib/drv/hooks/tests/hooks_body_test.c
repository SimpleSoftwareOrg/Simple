#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hooks/hooks.h"

static const uint8_t HOOKS_BODY_TEST_PAGE_PATH[] = "/hooks/page";
static const uint8_t HOOKS_BODY_TEST_INSTAGRAM_PATH[] = "/hooks/instagram";
static const uint8_t HOOKS_BODY_TEST_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 28\r\n"
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_INSTAGRAM_HEAD[] =
    "POST /hooks/instagram HTTP/1.1\r\nContent-Length: 28\r\n"
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_BAD_TAG_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 28\r\n"
    "X-Hub-Signature-256: sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3844\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_MISSING_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 28\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_MALFORMED_HEAD[] =
    "POST /hooks/page HTTP/1.1\r\nContent-Length: 28\r\nX-Hub-Signature-256: sha256=xyz\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_GET_HEAD[] = "GET /hooks/page?x=1 HTTP/1.1\r\n\r\n";
static const uint8_t HOOKS_BODY_TEST_BODY[] = "what do ya want for nothing?";
static const uint8_t HOOKS_BODY_TEST_SECRET[] = "Jefe";
static const uint8_t HOOKS_BODY_TEST_BAD_SECRET[] = "JefE";

static const hooks_config_t HOOKS_BODY_TEST_CONFIG = {
    {HOOKS_BODY_TEST_PAGE_PATH, sizeof HOOKS_BODY_TEST_PAGE_PATH - 1},
    {HOOKS_BODY_TEST_INSTAGRAM_PATH, sizeof HOOKS_BODY_TEST_INSTAGRAM_PATH - 1}};

static hooks_bytes_t hooks_body_test_span(const uint8_t *bytes, size_t length) {
    hooks_bytes_t result = {bytes, length};
    return result;
}

static void hooks_body_test_good_page_signature(ctest_t *test) {
    hooks_request_t request;
    hooks_bytes_t body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 1);
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_HEAD,
                                        sizeof HOOKS_BODY_TEST_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_body_decision_t decision = hooks_body_decide(&request, body, secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_STORE);
    CHECK_EQ_U64(test, decision.product, 1);
}

static void hooks_body_test_good_instagram_signature(ctest_t *test) {
    hooks_request_t request;
    hooks_bytes_t body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 1);
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_INSTAGRAM_HEAD,
                                        sizeof HOOKS_BODY_TEST_INSTAGRAM_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_body_decision_t decision = hooks_body_decide(&request, body, secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_STORE);
    CHECK_EQ_U64(test, decision.product, 2);
}

static void hooks_body_test_bad_signature_refused(ctest_t *test) {
    hooks_request_t request;
    hooks_bytes_t body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 1);
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_BAD_TAG_HEAD,
                                        sizeof HOOKS_BODY_TEST_BAD_TAG_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_body_decision_t decision = hooks_body_decide(&request, body, secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, decision.product, 0);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_HEAD,
                                        sizeof HOOKS_BODY_TEST_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_bytes_t wrong_secret = hooks_body_test_span(HOOKS_BODY_TEST_BAD_SECRET, sizeof HOOKS_BODY_TEST_BAD_SECRET - 1);
    decision = hooks_body_decide(&request, body, wrong_secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, decision.product, 0);
}

static void hooks_body_test_missing_and_malformed_signature_refused(ctest_t *test) {
    hooks_request_t request;
    hooks_bytes_t body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 1);
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_MISSING_HEAD,
                                        sizeof HOOKS_BODY_TEST_MISSING_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_body_decision_t decision = hooks_body_decide(&request, body, secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_MALFORMED_HEAD,
                                        sizeof HOOKS_BODY_TEST_MALFORMED_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    decision = hooks_body_decide(&request, body, secret);
    CHECK_EQ_U64(test, decision.result, HOOKS_BODY_REFUSED_SIGNATURE);
}

static void hooks_body_test_wrong_body_refused(ctest_t *test) {
    uint8_t modified[sizeof HOOKS_BODY_TEST_BODY];
    hooks_request_t request;
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    memcpy(modified, HOOKS_BODY_TEST_BODY, sizeof modified);
    modified[sizeof modified - 2] = '!';
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_HEAD,
                                        sizeof HOOKS_BODY_TEST_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    hooks_bytes_t body = hooks_body_test_span(modified, sizeof modified - 1);
    CHECK_EQ_U64(test, hooks_body_decide(&request, body, secret).result, HOOKS_BODY_REFUSED_SIGNATURE);
    body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 2);
    CHECK_EQ_U64(test, hooks_body_decide(&request, body, secret).result, HOOKS_BODY_REFUSED_SIGNATURE);
}

static void hooks_body_test_non_delivery_and_bad_arguments_refused(ctest_t *test) {
    hooks_request_t request;
    hooks_bytes_t body = hooks_body_test_span(HOOKS_BODY_TEST_BODY, sizeof HOOKS_BODY_TEST_BODY - 1);
    hooks_bytes_t secret = hooks_body_test_span(HOOKS_BODY_TEST_SECRET, sizeof HOOKS_BODY_TEST_SECRET - 1);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_GET_HEAD,
                                        sizeof HOOKS_BODY_TEST_GET_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, hooks_body_decide(&request, body, secret).result, HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, hooks_head_check(&HOOKS_BODY_TEST_CONFIG, HOOKS_BODY_TEST_HEAD,
                                        sizeof HOOKS_BODY_TEST_HEAD - 1, &request), HOOKS_HEAD_ADMITTED);
    CHECK_EQ_U64(test, hooks_body_decide(NULL, body, secret).result, HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, hooks_body_decide(&request, hooks_body_test_span(NULL, 1), secret).result,
                 HOOKS_BODY_REFUSED_SIGNATURE);
    CHECK_EQ_U64(test, hooks_body_decide(&request, body, hooks_body_test_span(NULL, 1)).result,
                 HOOKS_BODY_REFUSED_SIGNATURE);
}

CTEST_SUITE("hooks_body",
    {"good_page_signature", hooks_body_test_good_page_signature},
    {"good_instagram_signature", hooks_body_test_good_instagram_signature},
    {"bad_signature_refused", hooks_body_test_bad_signature_refused},
    {"missing_and_malformed_signature_refused", hooks_body_test_missing_and_malformed_signature_refused},
    {"wrong_body_refused", hooks_body_test_wrong_body_refused},
    {"non_delivery_and_bad_arguments_refused", hooks_body_test_non_delivery_and_bad_arguments_refused})
