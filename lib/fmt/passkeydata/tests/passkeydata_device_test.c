#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/passkeydata/passkeydata.h"
#include "lib/fmt/passkeydata/tests/examples.h"

enum { ROOM = 1300, FLAGS_PLACE = 32, COUNTER_PLACE = 33, ID_SIZE_PLACE = 53, ID_PLACE = 55 };

static uint8_t bytes[ROOM];

static size_t example_with(size_t which, uint8_t flags) {
    const passkeydata_example *example = &passkeydata_examples[which];
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, example->device, example->device_size);
    bytes[FLAGS_PLACE] |= flags;
    return example->device_size;
}

static passkeydata_code read(size_t size) {
    passkeydata_device device;
    return passkeydata_device_read(bytes, size, &device);
}

static void t_the_counter_is_big_endian(ctest_t *t) {
    static const uint8_t counter[] = {0xfe, 0x02, 0x03, 0x04};
    size_t size = example_with(1, 0);
    passkeydata_device device;
    memcpy(bytes + COUNTER_PLACE, counter, sizeof counter);
    CHECK_EQ_I64(t, passkeydata_device_read(bytes, size, &device), PASSKEYDATA_OK);
    CHECK_EQ_U64(t, device.counter, 0xfe020304u);
}

static void t_bytes_behind_are_allowed_only_with_their_flag(ctest_t *t) {
    for (size_t which = 0; which < 2; which++) {
        size_t size = example_with(which, 0);
        CHECK_EQ_I64(t, read(size + 1), PASSKEYDATA_E_SIZE);
        size = example_with(which, PASSKEYDATA_MORE);
        CHECK_EQ_I64(t, read(size), PASSKEYDATA_E_SIZE);
        CHECK_EQ_I64(t, read(size + 1), PASSKEYDATA_OK);
        CHECK_EQ_I64(t, read(size + 40), PASSKEYDATA_OK);
    }
}

static void t_a_new_key_without_its_flag_is_refused(ctest_t *t) {
    size_t size = example_with(0, 0);
    bytes[FLAGS_PLACE] &= (uint8_t)~PASSKEYDATA_NEW_KEY;
    CHECK_EQ_I64(t, read(size), PASSKEYDATA_E_SIZE);
}

static void t_every_other_form_of_the_key_has_its_own_code(ctest_t *t) {
    static const uint8_t other_curve[] = {0xa4, 0x01, 0x01, 0x03, 0x27, 0x20, 0x06, 0x21, 0x58, 0x20};
    const size_t key = ID_PLACE + passkeydata_examples[0].id_size;
    for (size_t at = 0; at < PASSKEYDATA_KEY_BYTES; at++) {
        size_t size = example_with(0, 0);
        bool head = at < 10 || (at >= 42 && at < 45);
        bytes[key + at] ^= 1u;
        CHECK_EQ_I64(t, read(size), head ? PASSKEYDATA_E_KEY_FORM : PASSKEYDATA_OK);
    }
    (void)example_with(0, 0);
    memcpy(bytes + key, other_curve, sizeof other_curve);
    CHECK_EQ_I64(t, read(key + 42), PASSKEYDATA_E_KEY_FORM);
}

static void t_an_id_has_at_most_1023_bytes(ctest_t *t) {
    const passkeydata_example *longest = &passkeydata_examples[8];
    size_t size = example_with(8, 0);
    const size_t key = ID_PLACE + PASSKEYDATA_ID_MAX_BYTES;
    CHECK_EQ_U64(t, longest->id_size, PASSKEYDATA_ID_MAX_BYTES);
    CHECK_EQ_I64(t, read(size), PASSKEYDATA_OK);
    memmove(bytes + key + 1, longest->device + key, PASSKEYDATA_KEY_BYTES);
    bytes[ID_SIZE_PLACE] = 0x04;
    bytes[ID_SIZE_PLACE + 1] = 0x00;
    CHECK_EQ_I64(t, read(size + 1), PASSKEYDATA_E_SIZE);
}

static void t_a_missing_argument_is_refused(ctest_t *t) {
    passkeydata_device device;
    CHECK_EQ_I64(t, passkeydata_device_read(NULL, 0, &device), PASSKEYDATA_E_ARG);
    CHECK_EQ_I64(t, passkeydata_device_read(bytes, sizeof bytes, NULL), PASSKEYDATA_E_ARG);
}

CTEST_SUITE("passkeydata_device", {"the_counter_is_big_endian", t_the_counter_is_big_endian},
            {"bytes_behind_are_allowed_only_with_their_flag", t_bytes_behind_are_allowed_only_with_their_flag},
            {"a_new_key_without_its_flag_is_refused", t_a_new_key_without_its_flag_is_refused},
            {"every_other_form_of_the_key_has_its_own_code", t_every_other_form_of_the_key_has_its_own_code},
            {"an_id_has_at_most_1023_bytes", t_an_id_has_at_most_1023_bytes},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused})
