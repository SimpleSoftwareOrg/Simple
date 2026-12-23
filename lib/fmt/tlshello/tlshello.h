#ifndef LIB_FMT_TLSHELLO_TLSHELLO_H
#define LIB_FMT_TLSHELLO_TLSHELLO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    TLSHELLO_RAW_MAX = 16384,
    TLSHELLO_NAME_MAX = 253
};

typedef enum tlshello_result {
    TLSHELLO_MORE = 0,
    TLSHELLO_READY,
    TLSHELLO_REFUSED
} tlshello_result;

typedef enum tlshello_why {
    TLSHELLO_WHY_NONE = 0,
    TLSHELLO_WHY_NOT_TLS,
    TLSHELLO_WHY_LONG,
    TLSHELLO_WHY_BROKEN,
    TLSHELLO_WHY_NO_NAME,
    TLSHELLO_WHY_TWO_NAMES,
    TLSHELLO_WHY_BAD_NAME
} tlshello_why;

typedef struct tlshello_facts {
    uint32_t used;
    uint16_t name_len;
    uint8_t why;
    uint8_t encrypted;
    char name[TLSHELLO_NAME_MAX + 1];
    uint8_t reserved[2];
} tlshello_facts;

tlshello_result tlshello_read(const unsigned char *bytes, size_t len, tlshello_facts *facts);
bool tlshello_asks(const tlshello_facts *facts, core_str_t host);

#endif
