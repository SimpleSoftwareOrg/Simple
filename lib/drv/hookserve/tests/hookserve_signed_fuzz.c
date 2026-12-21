#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/hookserve/tests/fixture.h"

enum {
    HOOKSERVE_SIGNED_FUZZ_BODY_MAX = 1048576,
    HOOKSERVE_SIGNED_FUZZ_STATUS_OK = 200,
    HOOKSERVE_SIGNED_FUZZ_STATUS_BAD_REQUEST = 400,
    HOOKSERVE_SIGNED_FUZZ_STATUS_TOO_LARGE = 413
};

static void hookserve_signed_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void hookserve_signed_fuzz_check_stored(const uint8_t *data, size_t size, const fixture_client_t *client) {
    unsigned char digest[IO_HASH_BYTES];
    hookserve_signed_fuzz_require(size >= 1 && size <= HOOKSERVE_SIGNED_FUZZ_BODY_MAX);
    hookserve_signed_fuzz_require(hookserve_test_status(client) == HOOKSERVE_SIGNED_FUZZ_STATUS_OK);
    hookserve_signed_fuzz_require(client->closed);
    hookserve_signed_fuzz_require(fixture_book.hooks == 1);
    hookserve_signed_fuzz_require(fixture_book.stored == 1);
    hookserve_signed_fuzz_require(hookserve_test_blob_files() == 1);
    hookserve_signed_fuzz_require(fixture_book.last_hook.byte_count == size);
    hookserve_signed_fuzz_require(fixture_book.last_hook.product == HOOKS_RECEIVED_PRODUCT_PAGE);
    hookserve_signed_fuzz_require(hookserve_test_hash(data, size, digest));
    hookserve_signed_fuzz_require(memcmp(fixture_book.last_hook.blob_hash, digest, IO_HASH_BYTES) == 0);
    hookserve_signed_fuzz_require(hookserve_test_blob_is(digest, data, (uint32_t)size));
}

static void hookserve_signed_fuzz_check_refused(const fixture_client_t *client, uint32_t status) {
    hookserve_signed_fuzz_require(hookserve_test_status(client) == status);
    hookserve_signed_fuzz_require(client->closed);
    hookserve_signed_fuzz_require(fixture_book.hooks == 0);
    hookserve_signed_fuzz_require(fixture_book.stored == 0);
    hookserve_signed_fuzz_require(hookserve_test_blob_files() == 0);
}

static void hookserve_signed_fuzz_run(const uint8_t *data, size_t size) {
    fixture_client_t *client;
    hooks_bytes_t body = {data, size};
    hooks_bytes_t secret = {fixture_page_secret, fixture_page_secret_bytes};
    hookserve_signed_fuzz_require(hookserve_test_start());
    client = hookserve_test_post("/hooks/page", body, secret);
    hookserve_signed_fuzz_require(client != NULL);
    hookserve_signed_fuzz_require(hookserve_test_settle(8));
    if (size == 0) {
        hookserve_signed_fuzz_check_refused(client, HOOKSERVE_SIGNED_FUZZ_STATUS_BAD_REQUEST);
        return;
    }
    if (size > HOOKSERVE_SIGNED_FUZZ_BODY_MAX) {
        hookserve_signed_fuzz_check_refused(client, HOOKSERVE_SIGNED_FUZZ_STATUS_TOO_LARGE);
        return;
    }
    hookserve_signed_fuzz_check_stored(data, size, client);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hookserve_signed_fuzz_run(data, size);
    return 0;
}
