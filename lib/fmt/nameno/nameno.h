#ifndef LIB_FMT_NAMENO_NAMENO_H
#define LIB_FMT_NAMENO_NAMENO_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/sha256/sha256.h"

enum { NAMENO_HEX_DIGITS = 16 };

__attribute__((warn_unused_result)) bool nameno_of(core_str_t name, uint64_t *number);
__attribute__((warn_unused_result)) bool nameno_cause(core_str_t name, uint64_t *number);
__attribute__((warn_unused_result)) bool nameno_check(core_str_t name, uint64_t *number);

__attribute__((warn_unused_result)) uint64_t nameno_of_digest(const uint8_t digest[SHA256_BYTES]);
__attribute__((warn_unused_result)) uint64_t nameno_as_cause(uint64_t number);
__attribute__((warn_unused_result)) bool nameno_is_check(uint64_t number);

void nameno_hex(uint64_t number, char text[NAMENO_HEX_DIGITS]);

#endif
