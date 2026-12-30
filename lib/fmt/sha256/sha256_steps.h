#ifndef LIB_FMT_SHA256_SHA256_STEPS_H
#define LIB_FMT_SHA256_SHA256_STEPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/sha256/sha256.h"
#include "mbedtls/sha256.h"

typedef struct sha256_steps {
    mbedtls_sha256_context whole;
    bool is_fine;
} sha256_steps;

void sha256_steps_begin(sha256_steps *steps);
void sha256_steps_add(sha256_steps *steps, const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool sha256_steps_end(sha256_steps *steps, uint8_t out[SHA256_BYTES]);

#endif
