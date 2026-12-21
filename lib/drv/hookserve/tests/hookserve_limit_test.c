#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const uint8_t HOOKSERVE_LIMIT_BODY[] = "{\"object\":\"page\",\"entry\":[]}";
static const uint8_t HOOKSERVE_LIMIT_OTHER_BODY[] = "{\"object\":\"page\",\"entry\":[1]}";
static const uint8_t HOOKSERVE_LIMIT_INSTAGRAM_BODY[] = "{\"object\":\"instagram\",\"entry\":[]}";

static fixture_client_t *hookserve_limit_test_page(ctest_t *test, hooks_bytes_t body) {
    fixture_client_t *client = hookserve_test_post("/hooks/page", body,
                                                   (hooks_bytes_t){fixture_page_secret, fixture_page_secret_bytes});
    CHECK(test, client != NULL && hookserve_test_settle(5));
    return client;
}

static fixture_client_t *hookserve_limit_test_instagram(ctest_t *test, hooks_bytes_t body) {
    fixture_client_t *client = hookserve_test_post("/hooks/instagram", body,
                                                   (hooks_bytes_t){fixture_instagram_secret,
                                                                   fixture_instagram_secret_bytes});
    CHECK(test, client != NULL && hookserve_test_settle(5));
    return client;
}

static void hookserve_limit_test_sixty_then_429(ctest_t *test) {
    fixture_client_t *client = NULL;
    hooks_bytes_t body = {HOOKSERVE_LIMIT_BODY, sizeof HOOKSERVE_LIMIT_BODY - 1u};
    hooks_bytes_t other = {HOOKSERVE_LIMIT_OTHER_BODY, sizeof HOOKSERVE_LIMIT_OTHER_BODY - 1u};
    CHECK(test, hookserve_test_start());
    for (uint32_t count = 0; count < HOOKSERVE_LIMIT_BODIES; count++) {
        client = hookserve_limit_test_page(test, body);
        if (client == NULL || hookserve_test_status(client) != 200) return;
    }
    CHECK_EQ_U64(test, fixture_book.hooks, 60);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    client = hookserve_limit_test_page(test, other);
    CHECK_EQ_U64(test, hookserve_test_status(client), 429);
    CHECK(test, hookserve_test_says(client, "Retry-After: 2\r\n"));
    CHECK(test, hookserve_test_says(client, "Too Many Requests\n"));
    CHECK_EQ_U64(test, fixture_book.hooks, 60);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].limited, 1);
    CHECK_EQ_U64(test, fixture_driver.counters.hooks.accepted, 60);
    hookserve_test_wait(HOOKSERVE_LIMIT_WINDOW_MS);
    client = hookserve_limit_test_page(test, body);
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK_EQ_U64(test, fixture_book.hooks, 61);
}

static void hookserve_limit_test_instagram_has_its_own_limit(ctest_t *test) {
    fixture_client_t *client = NULL;
    hooks_bytes_t body = {HOOKSERVE_LIMIT_BODY, sizeof HOOKSERVE_LIMIT_BODY - 1u};
    hooks_bytes_t instagram = {HOOKSERVE_LIMIT_INSTAGRAM_BODY, sizeof HOOKSERVE_LIMIT_INSTAGRAM_BODY - 1u};
    CHECK(test, hookserve_test_start());
    for (uint32_t count = 0; count < HOOKSERVE_LIMIT_BODIES; count++) {
        client = hookserve_limit_test_page(test, body);
        if (client == NULL || hookserve_test_status(client) != 200) return;
    }
    client = hookserve_limit_test_instagram(test, instagram);
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK_EQ_U64(test, fixture_book.hooks, 61);
    CHECK_EQ_U64(test, fixture_book.last_hook.product, HOOKS_RECEIVED_PRODUCT_INSTAGRAM);
    CHECK_EQ_U64(test, fixture_driver.counters.product[0].limited, 0);
    CHECK_EQ_U64(test, fixture_driver.counters.product[1].accepted, 1);
}

CTEST_SUITE("hookserve_limit",
            {"hookserve_limit_sixty_then_429", hookserve_limit_test_sixty_then_429},
            {"hookserve_limit_instagram_has_its_own_limit", hookserve_limit_test_instagram_has_its_own_limit})
