#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_SIGNS_SRC_TEXT_SIGNS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_SIGNS_SRC_TEXT_SIGNS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { TEXT_SIGNS_SEEN = 0, TEXT_SIGNS_TAB = 1, TEXT_SIGNS_BREAK = 2, TEXT_SIGNS_REFUSED = 3 };

typedef struct text_signs_step {
    size_t width;
    uint8_t kind;
    uint8_t reserved[7];
} text_signs_step;

__attribute__((warn_unused_result)) text_signs_step text_signs_at(core_str_t text, size_t place);
__attribute__((warn_unused_result)) bool text_signs_nobody_sees(const unsigned char *bytes, size_t width);

#endif
