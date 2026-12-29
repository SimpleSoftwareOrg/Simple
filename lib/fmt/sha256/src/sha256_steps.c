#include "lib/fmt/sha256/sha256_steps.h"

enum { SHA256_STEPS_NOT_224 = 0 };

void sha256_steps_begin(sha256_steps *steps) {
    mbedtls_sha256_init(&steps->whole);
    steps->is_fine = mbedtls_sha256_starts(&steps->whole, SHA256_STEPS_NOT_224) == 0;
}

void sha256_steps_add(sha256_steps *steps, const void *bytes, size_t len) {
    if (len == 0u) return;
    steps->is_fine = steps->is_fine && bytes != NULL && mbedtls_sha256_update(&steps->whole, bytes, len) == 0;
}

bool sha256_steps_end(sha256_steps *steps, uint8_t out[SHA256_BYTES]) {
    const bool is_fine = steps->is_fine && out != NULL && mbedtls_sha256_finish(&steps->whole, out) == 0;
    mbedtls_sha256_free(&steps->whole);
    steps->is_fine = false;
    return is_fine;
}
