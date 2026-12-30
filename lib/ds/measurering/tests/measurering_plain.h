#ifndef LIB_DS_MEASURERING_TESTS_MEASURERING_PLAIN_H
#define LIB_DS_MEASURERING_TESTS_MEASURERING_PLAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/measurering/measurering.h"

enum {
    MEASURERING_PLAIN_ROWS = 4096,
    MEASURERING_PLAIN_SPARE = 256,
    MEASURERING_PLAIN_GUARD = 16
};

typedef struct measurering_plain_row {
    int64_t time_ms;
    uint16_t kind;
    uint16_t count;
    uint8_t first;
} measurering_plain_row;

typedef struct measurering_plain {
    measurering ring;
    measurering_walk reader;
    uint64_t awaited;
    uint64_t count;
    uint64_t gone;
    uint32_t size;
    measurering_plain_row rows[MEASURERING_PLAIN_ROWS];
    uint8_t storage[MEASURERING_STORAGE_LEAST + MEASURERING_PLAIN_SPARE + MEASURERING_PLAIN_GUARD];
    uint8_t bytes[MEASURERING_RECORD_MOST];
} measurering_plain;

__attribute__((warn_unused_result)) bool measurering_plain_begin(measurering_plain *plain, uint32_t size);
__attribute__((warn_unused_result)) bool measurering_plain_add(measurering_plain *plain, const measurering_plain_row *row);
__attribute__((warn_unused_result)) bool measurering_plain_read(measurering_plain *plain);
__attribute__((warn_unused_result)) bool measurering_plain_same(measurering_plain *plain, uint64_t number, int64_t time_ms);

#endif
