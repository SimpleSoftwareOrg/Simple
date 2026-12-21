#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static const uint8_t HOOKSERVE_RETRY_BODY[] = "{\"object\":\"page\",\"entry\":[]}";

static void hookserve_retry_test_refused_push_leaves_blob_then_retry_pushes_once(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_RETRY_BODY, sizeof HOOKSERVE_RETRY_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    unsigned char expected[IO_HASH_BYTES];
    uint64_t steps;
    CHECK(test, hookserve_test_start());
    CHECK(test, hookserve_test_hash(body.bytes, body.length, expected));
    evhost_close(&fixture_host);
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(6));
    CHECK_EQ_U64(test, hookserve_test_status(client), 503);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK(test, hookserve_test_blob_is(expected, body.bytes, (uint32_t)body.length));
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    steps = hookserve_test_blob_steps();
    CHECK(test, hookserve_test_restart());
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK_EQ_U64(test, fixture_book.hooks, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK_EQ_U64(test, hookserve_test_blob_steps(), steps);
    CHECK_EQ_MEM(test, fixture_book.last_hook.blob_hash, IO_HASH_BYTES, expected, IO_HASH_BYTES);
    CHECK_EQ_U64(test, fixture_book.last_hook.byte_count, sizeof HOOKSERVE_RETRY_BODY - 1u);
    CHECK(test, hookserve_test_blob_hides(expected, fixture_page_secret, fixture_page_secret_bytes));
}


static void hookserve_retry_test_crash_between_blob_and_event(ctest_t *test) {
    fixture_client_t *client;
    hooks_bytes_t body = {HOOKSERVE_RETRY_BODY, sizeof HOOKSERVE_RETRY_BODY - 1u};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = 1};
    unsigned char expected[IO_HASH_BYTES];
    uint64_t steps;
    CHECK(test, hookserve_test_start());
    CHECK(test, hookserve_test_hash(body.bytes, body.length, expected));
    CHECK(test, simfs_fault(&fixture_event_fs, &fault));
    client = hookserve_test_post("/hooks/page", body, secret);
    hookserve_test_turn();
    CHECK(test, !hookserve_test_run());
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK(test, hookserve_test_blob_is(expected, body.bytes, (uint32_t)body.length));
    CHECK(test, hookserve_test_restart());
    CHECK_EQ_U64(test, fixture_book.hooks, 0);
    steps = hookserve_test_blob_steps();
    client = hookserve_test_post("/hooks/page", body, secret);
    CHECK(test, hookserve_test_settle(8));
    CHECK_EQ_U64(test, hookserve_test_status(client), 200);
    CHECK_EQ_U64(test, fixture_book.hooks, 1);
    CHECK_EQ_U64(test, hookserve_test_blob_files(), 1);
    CHECK_EQ_U64(test, hookserve_test_blob_steps(), steps);
    CHECK_EQ_MEM(test, fixture_book.last_hook.blob_hash, IO_HASH_BYTES, expected, IO_HASH_BYTES);
}

CTEST_SUITE("hookserve_retry",
            {"hookserve_retry_refused_push_leaves_blob_then_retry_pushes_once",
             hookserve_retry_test_refused_push_leaves_blob_then_retry_pushes_once},
            {"hookserve_retry_crash_between_blob_and_event",
             hookserve_retry_test_crash_between_blob_and_event})
