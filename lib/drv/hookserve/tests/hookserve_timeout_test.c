#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const uint8_t HOOKSERVE_TIMEOUT_PARTIAL_HEAD[] = "POST /hooks/page HTTP/1.1\r\nContent-Length: 10\r\n";
static const uint8_t HOOKSERVE_TIMEOUT_ONE_BYTE[] = "x";
static const char HOOKSERVE_TIMEOUT_HANDSHAKE[] =
    "/hooks/page?hub.mode=subscribe&hub.verify_token=fixture-page-token-0001&hub.challenge=abc";

static void hookserve_timeout_test_slow_head_is_closed(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_connect(HOOKSERVE_TIMEOUT_PARTIAL_HEAD, sizeof HOOKSERVE_TIMEOUT_PARTIAL_HEAD - 1u);
    CHECK(test, hookserve_test_settle(3));
    CHECK(test, client->accepted && !client->closed);
    hookserve_test_wait(HOOKSERVE_HEAD_MS);
    CHECK(test, hookserve_test_settle(3));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, client->out_len, 0);
    CHECK_EQ_U64(test, fixture_driver.counters.timeout_unrouted, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
}

static void hookserve_timeout_test_slow_body_is_closed(ctest_t *test) {
    fixture_client_t *client;
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post_partial("/hooks/page", 10, HOOKSERVE_TIMEOUT_ONE_BYTE,
                                         sizeof HOOKSERVE_TIMEOUT_ONE_BYTE - 1u);
    CHECK(test, hookserve_test_settle(3));
    CHECK(test, client->accepted && !client->closed);
    hookserve_test_wait(HOOKSERVE_BODY_MS);
    CHECK(test, hookserve_test_settle(3));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, client->out_len, 0);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].timeout, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.timeout_unrouted, 0);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 0);
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
}

static bool hookserve_timeout_test_open_busy(fixture_client_t *busy[HOOKSERVE_CONNECTIONS]) {
    for (size_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        busy[index] = hookserve_test_connect(HOOKSERVE_TIMEOUT_PARTIAL_HEAD,
                                             sizeof HOOKSERVE_TIMEOUT_PARTIAL_HEAD - 1u);
        if (busy[index] == NULL) return false;
    }
    return true;
}

static void hookserve_timeout_test_expect_waiting(ctest_t *test, const fixture_client_t *fifth,
                                                  fixture_client_t *const busy[HOOKSERVE_CONNECTIONS]) {
    CHECK(test, !fifth->accepted);
    CHECK(test, !fifth->closed);
    CHECK_EQ_U64(test, fifth->out_len, 0);
    for (size_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) CHECK(test, busy[index]->accepted);
}

static void hookserve_timeout_test_fifth_connection_waits(ctest_t *test) {
    fixture_client_t *busy[HOOKSERVE_CONNECTIONS];
    fixture_client_t *fifth;
    CHECK(test, hookserve_test_start());
    CHECK(test, hookserve_timeout_test_open_busy(busy));
    CHECK(test, hookserve_test_settle(3));
    fifth = hookserve_test_get(HOOKSERVE_TIMEOUT_HANDSHAKE);
    CHECK(test, hookserve_test_settle(3));
    hookserve_timeout_test_expect_waiting(test, fifth, busy);
    busy[0]->gone = true;
    CHECK(test, hookserve_test_settle(4));
    CHECK(test, fifth->accepted);
    CHECK(test, fifth->closed);
    CHECK_EQ_U64(test, hookserve_test_status(fifth), 200);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].handshake, 1);
}

CTEST_SUITE("hookserve_timeout",
            {"hookserve_timeout_slow_head_is_closed", hookserve_timeout_test_slow_head_is_closed},
            {"hookserve_timeout_slow_body_is_closed", hookserve_timeout_test_slow_body_is_closed},
            {"hookserve_timeout_fifth_connection_waits", hookserve_timeout_test_fifth_connection_waits})
