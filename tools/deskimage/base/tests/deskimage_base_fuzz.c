#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/deskimage/base/deskimage_base.h"

enum { DIBASE_TEST_FUZZ_BYTES = 512 };

static char dibase_test_fuzz_text[DIBASE_TEST_FUZZ_BYTES];
static deskimage_error dibase_test_fuzz_error;
static deskimage_address dibase_test_fuzz_first;
static deskimage_address dibase_test_fuzz_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void dibase_test_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void dibase_test_fuzz_address(core_str_t candidate) {
    bool accepted = deskimage_address_parse(&dibase_test_fuzz_error, "fuzz", candidate,
                                            &dibase_test_fuzz_first);
    if (!accepted) {
        dibase_test_fuzz_require(dibase_test_fuzz_error.set);
        return;
    }
    dibase_test_fuzz_require(!dibase_test_fuzz_error.set);
    dibase_test_fuzz_require(dibase_test_fuzz_first.version == 4u ||
                             dibase_test_fuzz_first.version == 6u);
    dibase_test_fuzz_require(dibase_test_fuzz_first.text_len > 0u);
    dibase_test_fuzz_require(dibase_test_fuzz_first.text_len <= 45u);
    core_str_t canonical = {dibase_test_fuzz_first.text, dibase_test_fuzz_first.text_len};
    bool again = deskimage_address_parse(&dibase_test_fuzz_error, "fuzz", canonical,
                                         &dibase_test_fuzz_second);
    dibase_test_fuzz_require(again);
    dibase_test_fuzz_require(!dibase_test_fuzz_error.set);
    dibase_test_fuzz_require(dibase_test_fuzz_second.version == dibase_test_fuzz_first.version);
    dibase_test_fuzz_require(dibase_test_fuzz_second.text_len == dibase_test_fuzz_first.text_len);
    dibase_test_fuzz_require(memcmp(dibase_test_fuzz_second.text, dibase_test_fuzz_first.text,
                                    dibase_test_fuzz_first.text_len) == 0);
}

static bool dibase_test_fuzz_hostname_byte_ok(unsigned char byte) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return lower || digit || byte == '.' || byte == '-';
}

static void dibase_test_fuzz_hostname(core_str_t candidate) {
    deskimage_error_clear(&dibase_test_fuzz_error);
    bool accepted = deskimage_hostname_check(&dibase_test_fuzz_error, candidate, NULL, 0u);
    if (accepted) {
        dibase_test_fuzz_require(!dibase_test_fuzz_error.set);
        dibase_test_fuzz_require(candidate.len >= 4u);
        dibase_test_fuzz_require(candidate.len <= 128u);
        for (size_t index = 0; index < candidate.len; index++) {
            unsigned char byte = (unsigned char)candidate.ptr[index];
            dibase_test_fuzz_require(dibase_test_fuzz_hostname_byte_ok(byte));
        }
        return;
    }
    dibase_test_fuzz_require(dibase_test_fuzz_error.set);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size < sizeof dibase_test_fuzz_text ? size : sizeof dibase_test_fuzz_text;
    if (length > 0u) {
        memcpy(dibase_test_fuzz_text, data, length);
    }
    core_str_t candidate = {dibase_test_fuzz_text, length};
    dibase_test_fuzz_address(candidate);
    dibase_test_fuzz_hostname(candidate);
    return 0;
}
