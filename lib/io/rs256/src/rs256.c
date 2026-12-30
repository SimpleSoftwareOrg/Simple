#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/io/rs256/rs256.h"

#include <string.h>

enum { EXPONENT_LEAST = 3 };

static bool modulus_ok(const uint8_t *n, size_t n_len) {
    return n_len >= RS256_MODULUS_MIN_BYTES && n_len <= RS256_MODULUS_MAX_BYTES && n[0] != 0 &&
           (n[n_len - 1] & 1U) != 0;
}

static bool exponent_ok(uint32_t exponent) {
    return exponent >= EXPONENT_LEAST && (exponent & 1U) != 0;
}

static bool all_zero(const uint8_t *bytes, size_t len) {
    size_t index;
    for (index = 0; index < len; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

static uint32_t exponent_value(const uint8_t *e, size_t e_len) {
    uint32_t value = 0;
    size_t index;
    for (index = 0; index < e_len; index++) {
        value = value << CORE_BITS_OF_BYTE | e[index];
    }
    return value;
}

rs256_rc_t rs256_key_set(rs256_key_t *key, rs256_bytes_t modulus, rs256_bytes_t exponent) {
    if (key == NULL || modulus.data == NULL || exponent.data == NULL) {
        return RS256_E_ARG;
    }
    if (!modulus_ok(modulus.data, modulus.len) || exponent.len < 1 || exponent.len > RS256_EXPONENT_MAX_BYTES ||
        exponent.data[0] == 0) {
        return RS256_E_KEY;
    }
    uint32_t value = exponent_value(exponent.data, exponent.len);
    if (!exponent_ok(value)) {
        return RS256_E_KEY;
    }
    memset(key, 0, sizeof *key);
    if (!core_narrow_u16(modulus.len, &key->n_len)) {
        return RS256_E_KEY;
    }
    key->e = value;
    memcpy(key->n, modulus.data, modulus.len);
    return RS256_OK;
}

bool rs256_key_ok(const rs256_key_t *key) {
    return key != NULL && modulus_ok(key->n, key->n_len) && exponent_ok(key->e) && key->reserved[0] == 0 &&
           key->reserved[1] == 0 && all_zero(key->n + key->n_len, RS256_MODULUS_MAX_BYTES - key->n_len);
}
