#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/passkeydata/passkeydata.h"
#include "lib/fmt/passkeydata/tests/examples.h"

enum { MODEL_PLACE = 37, ID_PLACE = 55, X_IN_KEY = 10, Y_IN_KEY = 45, LARGEST = 1200 };

static char scratch[PASSKEYDATA_SCRATCH_BYTES];

static void check_text(ctest_t *t, core_str_t got, const char *wanted) {
    CHECK_EQ_MEM(t, got.ptr, got.len, wanted, strlen(wanted));
}

static void check_new_key(ctest_t *t, const passkeydata_device *device, const uint8_t *bytes) {
    const uint8_t *key = bytes + ID_PLACE + device->id_size;
    CHECK(t, device->model == bytes + MODEL_PLACE && device->id == bytes + ID_PLACE);
    CHECK(t, device->x == key + X_IN_KEY && device->y == key + Y_IN_KEY);
}

static void check_device(ctest_t *t, const passkeydata_example *example) {
    const uint8_t *bytes = example->device;
    passkeydata_device device;
    CHECK_EQ_I64(t, passkeydata_device_read(bytes, example->device_size, &device), PASSKEYDATA_OK);
    CHECK(t, device.address_hash == bytes);
    CHECK_EQ_U64(t, device.flags, example->flags);
    CHECK_EQ_U64(t, device.counter, 0);
    CHECK_EQ_U64(t, device.id_size, example->id_size);
    if (example->id_size > 0) {
        check_new_key(t, &device, bytes);
    } else {
        CHECK(t, device.model == NULL && device.id == NULL && device.x == NULL && device.y == NULL);
    }
}

static void check_client(ctest_t *t, const passkeydata_example *example) {
    core_str_t text = core_str_from_cstr(example->client);
    passkeydata_client client;
    CHECK_EQ_I64(t, passkeydata_client_read(text, scratch, sizeof scratch, &client), PASSKEYDATA_OK);
    check_text(t, client.type, example->id_size > 0 ? "webauthn.create" : "webauthn.get");
    check_text(t, client.challenge, example->challenge);
    check_text(t, client.origin, "https://example.org");
    CHECK(t, client.cross_origin == example->cross_origin);
    CHECK(t, (client.top_origin.ptr != NULL) == example->top_origin);
    check_text(t, client.top_origin, example->top_origin ? "https://example.com" : "");
    CHECK(t, client.challenge.ptr >= scratch && client.challenge.ptr < scratch + sizeof scratch);
}

static void t_the_examples_of_the_standard_are_read(ctest_t *t) {
    for (size_t at = 0; at < PASSKEYDATA_EXAMPLES; at++) {
        check_device(t, &passkeydata_examples[at]);
        check_client(t, &passkeydata_examples[at]);
    }
}

static void check_shorter_device(ctest_t *t, const passkeydata_example *example) {
    static const passkeydata_device nothing;
    static uint8_t copy[LARGEST];
    CHECK(t, example->device_size <= sizeof copy);
    for (size_t size = 0; size < example->device_size; size++) {
        uint8_t *shorter = copy + sizeof copy - size;
        passkeydata_device device;
        memcpy(shorter, example->device, size);
        CHECK_EQ_I64(t, passkeydata_device_read(shorter, size, &device), PASSKEYDATA_E_SIZE);
        CHECK(t, device.address_hash == nothing.address_hash && device.y == NULL && device.flags == 0);
    }
}

static void check_shorter_client(ctest_t *t, const passkeydata_example *example) {
    static char copy[PASSKEYDATA_CLIENT_MAX_BYTES];
    size_t whole = strlen(example->client);
    for (size_t size = 0; size < whole; size++) {
        char *shorter = copy + sizeof copy - size;
        passkeydata_client client;
        memcpy(shorter, example->client, size);
        CHECK_EQ_I64(t, passkeydata_client_read((core_str_t){shorter, size}, scratch, sizeof scratch, &client),
                     PASSKEYDATA_E_JSON);
        CHECK(t, client.type.ptr == NULL && client.challenge.ptr == NULL && client.origin.ptr == NULL);
    }
}

static void t_every_shorter_length_is_refused(ctest_t *t) {
    for (size_t at = 0; at < PASSKEYDATA_EXAMPLES; at++) {
        check_shorter_device(t, &passkeydata_examples[at]);
        check_shorter_client(t, &passkeydata_examples[at]);
    }
}

CTEST_SUITE("passkeydata_examples",
            {"the_examples_of_the_standard_are_read", t_the_examples_of_the_standard_are_read},
            {"every_shorter_length_is_refused", t_every_shorter_length_is_refused})
