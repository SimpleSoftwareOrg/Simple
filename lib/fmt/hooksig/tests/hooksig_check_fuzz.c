#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/hooksig/hooksig.h"

enum { CUT_BYTES = 2 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool hooksig_check_fuzz_known(hooksig_rc_t result) {
    return result >= HOOKSIG_OK && result <= HOOKSIG_MISMATCH;
}

static void hooksig_check_fuzz_valid(void) {
    static const uint8_t header[] =
        "sha256=5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
    static const uint8_t key[] = "Jefe";
    static const uint8_t body[] = "what do ya want for nothing?";
    hooksig_bytes_t header_value = {header, sizeof header - 1};
    hooksig_bytes_t key_value = {key, sizeof key - 1};
    hooksig_bytes_t body_value = {body, sizeof body - 1};
    if (hooksig_check(header_value, key_value, body_value) != HOOKSIG_OK) abort();
}

static void hooksig_check_fuzz_split(const uint8_t *data, size_t size) {
    if (size < CUT_BYTES) return;
    size_t available = size - CUT_BYTES;
    size_t header_length = data[0] % (available + 1);
    size_t rest = available - header_length;
    size_t key_length = data[1] % (rest + 1);
    hooksig_bytes_t header = {data + CUT_BYTES, header_length};
    hooksig_bytes_t key = {data + CUT_BYTES + header_length, key_length};
    hooksig_bytes_t body = {data + CUT_BYTES + header_length + key_length, rest - key_length};
    hooksig_rc_t result = hooksig_check(header, key, body);
    if (!hooksig_check_fuzz_known(result)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hooksig_check_fuzz_valid();
    hooksig_check_fuzz_split(data, size);
    return 0;
}
