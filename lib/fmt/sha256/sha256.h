#ifndef LIB_FMT_SHA256_SHA256_H
#define LIB_FMT_SHA256_SHA256_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SHA256_BYTES = 32 };

__attribute__((warn_unused_result)) bool sha256_of(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]);
void sha256_must(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]);

#endif
