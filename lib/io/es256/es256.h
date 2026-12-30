#ifndef LIB_IO_ES256_ES256_H
#define LIB_IO_ES256_ES256_H

#include <stddef.h>
#include <stdint.h>

enum { ES256_COORDINATE_BYTES = 32, ES256_SIGNATURE_MAX_BYTES = 72, ES256_WORK_BYTES = 8192 };

typedef enum {
    ES256_OK = 0,
    ES256_E_ARG,
    ES256_E_KEY,
    ES256_E_FORM,
    ES256_E_MEMORY,
    ES256_E_BAD,
    ES256_E_CRYPTO
} es256_rc_t;

typedef struct es256_key_t {
    uint8_t x[ES256_COORDINATE_BYTES];
    uint8_t y[ES256_COORDINATE_BYTES];
} es256_key_t;

typedef struct es256_bytes_t {
    const uint8_t *bytes;
    size_t size;
} es256_bytes_t;

typedef struct es256_work_t {
    void *bytes;
    size_t size;
    size_t used;
} es256_work_t;

_Static_assert(sizeof(es256_key_t) == 64, "an ES256 public key is 64 bytes");

__attribute__((warn_unused_result)) es256_rc_t es256_key_set(es256_key_t *key, const uint8_t x[ES256_COORDINATE_BYTES],
                                                             const uint8_t y[ES256_COORDINATE_BYTES]);

__attribute__((warn_unused_result)) es256_rc_t es256_verify(const es256_key_t *key, es256_bytes_t message, es256_bytes_t signature, es256_work_t *work);
#endif
