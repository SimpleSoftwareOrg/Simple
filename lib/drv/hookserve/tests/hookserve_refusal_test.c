#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const uint8_t HOOKSERVE_REFUSAL_BODY[] = "{\"object\":\"page\",\"entry\":[]}";
static const uint8_t HOOKSERVE_REFUSAL_WRONG_SECRET[] = "fixture-page-secret-0002";
static const uint8_t HOOKSERVE_REFUSAL_MALFORMED_HEAD[] = "POST /hooks/page HTTP/1.1\r\nBad\r\n\r\n";

static void hookserve_refusal_test_bad_signature_stores_nothing(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_REFUSAL_BODY, sizeof HOOKSERVE_REFUSAL_BODY - 1u};
    hooks_bytes_t secret = {HOOKSERVE_REFUSAL_WRONG_SECRET, sizeof HOOKSERVE_REFUSAL_WRONG_SECRET - 1u};
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 403);
    CHECK(test, hookserve_test_says(client, "Forbidden\n"));
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    CHECK_EQ_U64(test, fixture_book.stored, 0);
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.forbidden, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].forbidden, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.accepted, 0);
}

static void hookserve_refusal_test_bad_head_maps_to_400(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_connect(HOOKSERVE_REFUSAL_MALFORMED_HEAD, sizeof HOOKSERVE_REFUSAL_MALFORMED_HEAD - 1u);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 400);
    CHECK(test, hookserve_test_says(client, "Bad Request\n"));
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.bad_request, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
}

static void hookserve_refusal_test_unknown_path_maps_to_404(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_get("/hooks/other");
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 404);
    CHECK(test, hookserve_test_says(client, "Not Found\n"));
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.not_found, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
}

static void hookserve_refusal_test_oversized_body_maps_to_413(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post_partial("/hooks/page", (size_t)HOOKS_RECEIVED_BODY_BYTES_MAX + 1u, NULL, 0);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 413);
    CHECK(test, hookserve_test_says(client, "Content Too Large\n"));
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.too_large, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
}

static void hookserve_refusal_test_blob_failure_answers_503(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_REFUSAL_BODY, sizeof HOOKSERVE_REFUSAL_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    CHECK(test, hookserve_test_start());
    hookserve_test_blobs_low_space(true);
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 503);
    CHECK(test, hookserve_test_says(client, "Retry-After: 2\r\n"));
    CHECK(test, hookserve_test_says(client, "Service Unavailable\n"));
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.internal, 1);
}

CTEST_SUITE("hookserve_refusal",
            {"hookserve_refusal_bad_signature_stores_nothing",
             hookserve_refusal_test_bad_signature_stores_nothing},
            {"hookserve_refusal_bad_head_maps_to_400", hookserve_refusal_test_bad_head_maps_to_400},
            {"hookserve_refusal_unknown_path_maps_to_404", hookserve_refusal_test_unknown_path_maps_to_404},
            {"hookserve_refusal_oversized_body_maps_to_413", hookserve_refusal_test_oversized_body_maps_to_413},
            {"hookserve_refusal_blob_failure_answers_503", hookserve_refusal_test_blob_failure_answers_503})
