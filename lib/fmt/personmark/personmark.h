#ifndef LIB_FMT_PERSONMARK_PERSONMARK_H
#define LIB_FMT_PERSONMARK_PERSONMARK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    PERSONMARK_BYTES = 32,
    PERSONMARK_KEY_BYTES = 32,
    PERSONMARK_VERSION_BYTES = 32,
    PERSONMARK_ADDRESS_MAX = 254
};

typedef struct personmark_key {
    const uint8_t *bytes;
    size_t length;
} personmark_key;

typedef struct personmark_keys {
    personmark_key current;
    personmark_key other;
} personmark_keys;

__attribute__((warn_unused_result)) bool personmark_make(const personmark_keys *keys, const uint8_t version[PERSONMARK_VERSION_BYTES], core_str_t address,
                                                         uint8_t mark[PERSONMARK_BYTES]);

__attribute__((warn_unused_result)) bool personmark_is(const personmark_keys *keys, const uint8_t mark[PERSONMARK_BYTES],
                                                       const uint8_t version[PERSONMARK_VERSION_BYTES], core_str_t address);

#endif
