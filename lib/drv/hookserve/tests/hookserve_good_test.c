#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const uint8_t HOOKSERVE_GOOD_BODY[] = "{\"object\":\"page\",\"entry\":[]}";
static const uint8_t HOOKSERVE_GOOD_INSTAGRAM_BODY[] = "{\"object\":\"instagram\",\"entry\":[]}";

static bool hookserve_good_test_key_wiped(void) {
    for (size_t index = 0; index < sizeof fixture_driver.key_bytes; index++) {
        if (fixture_driver.key_bytes[index] != 0) return false;
    }
    return true;
}

static void hookserve_good_test_store_pushes_one_entry(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_GOOD_BODY, sizeof HOOKSERVE_GOOD_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK(test, hookserve_test_says(client, "Content-Length: 0\r\n"));
    CHECK(test, hookserve_test_says(client, "Connection: close\r\n"));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, fixture_book.hooks, 1);
    CHECK_EQ_U64(test, fixture_book.last_hook.byte_count, sizeof HOOKSERVE_GOOD_BODY - 1u);
    CHECK_EQ_U64(test, fixture_book.last_hook.arrived_utc, FIXTURE_WALL_SECONDS);
    CHECK_EQ_U64(test, fixture_book.last_hook.product, HOOKS_RECEIVED_PRODUCT_PAGE);
    CHECK_EQ_U64(test, fixture_book.last_hook.reserved[0] + fixture_book.last_hook.reserved[1] +
                           fixture_book.last_hook.reserved[2], 0);
    CHECK(test, hookserve_test_blob_is(fixture_book.last_hook.blob_hash, body.bytes, (uint32_t)body.length));
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK_EQ_U64(test, fixture_book.stored, 1);
    CHECK(test, hookserve_good_test_key_wiped());
}

static void hookserve_good_test_secret_never_reaches_blob_or_entry(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_GOOD_BODY, sizeof HOOKSERVE_GOOD_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK(test, hookserve_test_blob_hides(fixture_book.last_hook.blob_hash, fixture_page_secret,
                                           fixture_page_secret_bytes));
    CHECK(test, hookserve_test_hook_hides(&fixture_book.last_hook, fixture_page_secret,
                                           fixture_page_secret_bytes));
    CHECK(test, hookserve_good_test_key_wiped());
}

static void hookserve_good_test_instagram_product_is_two(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_GOOD_INSTAGRAM_BODY, sizeof HOOKSERVE_GOOD_INSTAGRAM_BODY - 1u};
    hooks_bytes_t secret = {fixture_instagram_secret, fixture_instagram_secret_bytes};
    CHECK(test, hookserve_test_start());
    client = hookserve_test_post("/hooks/instagram", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK_EQ_U64(test, fixture_book.hooks, 1);
    CHECK_EQ_U64(test, fixture_book.last_hook.product, HOOKS_RECEIVED_PRODUCT_INSTAGRAM);
    CHECK(test, hookserve_test_blob_is(fixture_book.last_hook.blob_hash, body.bytes, (uint32_t)body.length));
    CHECK(test, hookserve_test_blob_hides(fixture_book.last_hook.blob_hash, fixture_instagram_secret,
                                           fixture_instagram_secret_bytes));
}

CTEST_SUITE("hookserve_good",
            {"hookserve_good_store_pushes_one_entry", hookserve_good_test_store_pushes_one_entry},
            {"hookserve_good_secret_never_reaches_blob_or_entry",
             hookserve_good_test_secret_never_reaches_blob_or_entry},
            {"hookserve_good_instagram_product_is_two", hookserve_good_test_instagram_product_is_two})
