#ifndef LIB_DRV_ROOTLOAD_ROOTORDER_H
#define LIB_DRV_ROOTLOAD_ROOTORDER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { ROOTORDER_DIGEST_BYTES = 32, ROOTORDER_HEX_BYTES = 64, ROOTORDER_NAME_BYTES = ROOTORDER_HEX_BYTES + 4, ROOTORDER_TEXT_BYTES = 128 };

typedef struct rootorder {
    uint64_t number;
    uint8_t digest[ROOTORDER_DIGEST_BYTES];
    char name[ROOTORDER_NAME_BYTES];
} rootorder;

__attribute__((warn_unused_result)) bool rootorder_read(core_str_t text, rootorder *order);
__attribute__((warn_unused_result)) bool rootorder_name(rootorder *order, const char *hex);

#endif
