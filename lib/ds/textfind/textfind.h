#ifndef LIB_DS_TEXTFIND_TEXTFIND_H
#define LIB_DS_TEXTFIND_TEXTFIND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    TEXTFIND_POOL_MAX = 4194304,
    TEXTFIND_NEEDLE_MAX = 256,
    TEXTFIND_OFFSETS_MAX = 4096
};

__attribute__((warn_unused_result)) bool textfind_fold(core_str_t text, char *out, uint32_t cap, uint32_t *written);

__attribute__((warn_unused_result)) uint32_t textfind_all(core_str_t pool, core_str_t needle, uint32_t *offsets, uint32_t cap);

__attribute__((warn_unused_result)) bool textfind_contains(core_str_t hay, core_str_t needle);

#endif
