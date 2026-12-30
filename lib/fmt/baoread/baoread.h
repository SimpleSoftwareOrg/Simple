#ifndef LIB_FMT_BAOREAD_BAOREAD_H
#define LIB_FMT_BAOREAD_BAOREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum { BAOREAD_TEXT_MAX = 1024, BAOREAD_DEPTH = 16 };

typedef enum baoread_want {
    BAOREAD_SEAL = 1,
    BAOREAD_TOKEN,
    BAOREAD_VALUE,
    BAOREAD_VERSION
} baoread_want;

typedef enum baoread_rc {
    BAOREAD_OK = 0,
    BAOREAD_LACKS,
    BAOREAD_OTHER_KIND,
    BAOREAD_TOO_LONG,
    BAOREAD_BAD
} baoread_rc;

typedef struct baoread_version {
    uint32_t number;
    bool gone;
    bool destroyed;
    uint8_t reserved[2];
} baoread_version;

typedef struct baoread {
    jpull_t pull;
    baoread_want want;
    baoread_rc found;
    uint32_t depth;
    uint32_t text_len;
    uint32_t current;
    baoread_version open;
    baoread_version newest;
    uint8_t seen;
    bool ended;
    bool broken;
    bool sealed;
    bool prepared;
    uint8_t at[BAOREAD_DEPTH + 1];
    uint8_t reserved[2];
    char text[BAOREAD_TEXT_MAX];
    char scratch[BAOREAD_TEXT_MAX];
} baoread;

__attribute__((warn_unused_result)) bool baoread_start(baoread *reader, baoread_want want);
__attribute__((warn_unused_result)) bool baoread_feed(baoread *reader, core_str_t chunk);
__attribute__((warn_unused_result)) baoread_rc baoread_end(baoread *reader);
__attribute__((warn_unused_result)) core_str_t baoread_text(const baoread *reader);
__attribute__((warn_unused_result)) bool baoread_locked(const baoread *reader);
__attribute__((warn_unused_result)) uint32_t baoread_number(const baoread *reader);

#endif
