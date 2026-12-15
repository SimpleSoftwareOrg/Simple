#include "lib/fmt/sha256/sha256.h"

#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0 };

bool sha256_of(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]) {
    if (out == NULL || (bytes == NULL && len > 0u)) return false;
    return mbedtls_sha256(bytes, len, out, SHA256_NOT_224) == 0;
}
