#include "lib/fmt/hooksig/hooksig.h"

#include <stdbool.h>
#include <string.h>

#include "lib/fmt/hmac/hmac.h"

enum {
    PREFIX_BYTES = 7,
    HEX_DIGITS = 64,
    DIGEST_BYTES = 32,
    HEADER_BYTES = PREFIX_BYTES + HEX_DIGITS
};

static const uint8_t HOOKSIG_PREFIX[] = "sha256=";

static bool hooksig_prefix_matches(hooksig_bytes_t header_value) {
    return memcmp(header_value.bytes, HOOKSIG_PREFIX, PREFIX_BYTES) == 0;
}

hooksig_rc_t hooksig_check(hooksig_bytes_t header_value, hooksig_bytes_t key, hooksig_bytes_t body) {
    uint8_t tag[DIGEST_BYTES];
    char digits[HEX_DIGITS];
    if (header_value.bytes == NULL || header_value.length != HEADER_BYTES) {
        return HOOKSIG_MALFORMED;
    }
    if (!hooksig_prefix_matches(header_value)) {
        return HOOKSIG_MALFORMED;
    }
    memcpy(digits, header_value.bytes + PREFIX_BYTES, HEX_DIGITS);
    if (!hmac_hex_decode(digits, HEX_DIGITS, tag)) {
        return HOOKSIG_MALFORMED;
    }
    if (!hmac_sha256_verify((hmac_bytes_t){key.bytes, key.length}, (hmac_bytes_t){body.bytes, body.length},
                            (hmac_bytes_t){tag, DIGEST_BYTES})) {
        return HOOKSIG_MISMATCH;
    }
    return HOOKSIG_OK;
}
