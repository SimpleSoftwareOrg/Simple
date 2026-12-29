#ifndef LIB_VIEW_PAGESWITCH_PAGESWITCH_H
#define LIB_VIEW_PAGESWITCH_PAGESWITCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { PAGESWITCH_MAX_NAMES = 64, PAGESWITCH_BAD_BYTES = 32 };

typedef struct pageswitch_result {
    uint64_t bits;
    bool understood;
    uint8_t bad_len;
    char bad[PAGESWITCH_BAD_BYTES + 1];
    uint8_t reserved[5];
} pageswitch_result;

__attribute__((warn_unused_result)) bool pageswitch_read(core_str_t line, const char *const *names, size_t count, pageswitch_result *result);
__attribute__((warn_unused_result)) bool pageswitch_read_known(core_str_t line, const char *const *names, size_t count, pageswitch_result *result);

#endif
