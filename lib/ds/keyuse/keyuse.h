#ifndef LIB_DS_KEYUSE_KEYUSE_H
#define LIB_DS_KEYUSE_KEYUSE_H

#include <stdbool.h>
#include <stdint.h>

enum { KEYUSE_KEYS = 64, KEYUSE_PLACES = 16, KEYUSE_ROWS = KEYUSE_KEYS * KEYUSE_PLACES };

static const int64_t KEYUSE_HOUR_US = 3600000000;

typedef struct keyuse_use {
    int64_t at_us;
    uint32_t version;
    uint16_t key;
    uint16_t place;
} keyuse_use;

typedef struct keyuse_report {
    int64_t last_us;
    uint32_t times;
    uint32_t version;
    uint16_t key;
    uint16_t place;
} keyuse_report;

typedef struct keyuse_row {
    keyuse_report open;
    int64_t told_us;
} keyuse_row;

_Static_assert(sizeof(keyuse_row) == 32, "a row is 32 bytes");

typedef enum { KEYUSE_REFUSED = 0, KEYUSE_ADDED, KEYUSE_PUSHED } keyuse_answer;

__attribute__((warn_unused_result)) keyuse_answer keyuse_add(keyuse_row *rows, uint32_t capacity, const keyuse_use *use, keyuse_report *pushed);
__attribute__((warn_unused_result)) bool keyuse_take(keyuse_row *rows, uint32_t capacity, int64_t now_us, keyuse_report *next);

#endif
