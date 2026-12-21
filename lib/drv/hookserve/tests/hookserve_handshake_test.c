#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const char HOOKSERVE_HANDSHAKE_PAGE[] =
    "/hooks/page?hub.mode=subscribe&hub.verify_token=fixture-page-token-0001&hub.challenge=challenge-123";
static const char HOOKSERVE_HANDSHAKE_INSTAGRAM[] =
    "/hooks/instagram?hub.mode=subscribe&hub.verify_token=fixture-instagram-token-0001&hub.challenge=abc";
static const char HOOKSERVE_HANDSHAKE_WRONG[] =
    "/hooks/page?hub.mode=subscribe&hub.verify_token=fixture-page-token-0002&hub.challenge=challenge-123";
static const uint8_t HOOKSERVE_HANDSHAKE_ANSWER[] = "challenge-123";

static bool hookserve_handshake_test_key_wiped(void) {
    for (size_t index = 0; index < sizeof fixture_driver.key_bytes; index++) {
        if (fixture_driver.key_bytes[index] != 0) return false;
    }
    return true;
}

static void hookserve_handshake_test_good_page_echoes_challenge(ctest_t *test) {
    fixture_client_t *client;
    const uint8_t *body = NULL;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_get(HOOKSERVE_HANDSHAKE_PAGE);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK(test, hookserve_test_says(client, "Content-Type: text/plain; charset=utf-8\r\n"));
    CHECK_EQ_U64(test, hookserve_test_body(client, &body), sizeof HOOKSERVE_HANDSHAKE_ANSWER - 1u);
    CHECK_EQ_MEM(test, body, sizeof HOOKSERVE_HANDSHAKE_ANSWER - 1u, HOOKSERVE_HANDSHAKE_ANSWER,
                 sizeof HOOKSERVE_HANDSHAKE_ANSWER - 1u);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].handshake, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    CHECK(test, hookserve_handshake_test_key_wiped());
}

static void hookserve_handshake_test_good_instagram_echoes_challenge(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_get(HOOKSERVE_HANDSHAKE_INSTAGRAM);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK(test, hookserve_test_says(client, "\r\n\r\nabc"));
    CHECK_EQ_U64(test, fixture_driver.counters.product[1].handshake, 1);
    CHECK(test, hookserve_handshake_test_key_wiped());
}

static void hookserve_handshake_test_wrong_token_is_403(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_get(HOOKSERVE_HANDSHAKE_WRONG);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 403);
    CHECK(test, hookserve_test_says(client, "Forbidden\n"));
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.forbidden, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].forbidden, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].handshake, 0);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    CHECK(test, hookserve_handshake_test_key_wiped());
}

CTEST_SUITE("hookserve_handshake",
            {"hookserve_handshake_good_page_echoes_challenge",
             hookserve_handshake_test_good_page_echoes_challenge},
            {"hookserve_handshake_good_instagram_echoes_challenge",
             hookserve_handshake_test_good_instagram_echoes_challenge},
            {"hookserve_handshake_wrong_token_is_403", hookserve_handshake_test_wrong_token_is_403})
