#ifndef LIB_FMT_BAOREAD_SRC_BAOREAD_INTERNAL_H
#define LIB_FMT_BAOREAD_SRC_BAOREAD_INTERNAL_H

#include <stdbool.h>

#include "lib/fmt/baoread/baoread.h"

enum {
    BAOREAD_SAW_SEALED = 1,
    BAOREAD_SAW_INITIALIZED = 2,
    BAOREAD_SAW_CURRENT = 4,
    BAOREAD_SAW_TEXT = 8,
    BAOREAD_SAW_FIELDS = 16
};

__attribute__((warn_unused_result)) bool baoread_token(baoread *reader, const jpull_tok_t *token);

#endif
