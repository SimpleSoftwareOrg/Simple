#ifndef SYSTEMS_FACTORY_WORK_RUN_PULL_PULL_H
#define SYSTEMS_FACTORY_WORK_RUN_PULL_PULL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PULL_OPEN = 1, PULL_MERGED = 2, PULL_CLOSED = 3, PULL_COUNT_MAX = 9999 };

enum { PULL_MERGE_UNTOLD = 0, PULL_MERGE_CLEAR = 1, PULL_MERGE_CONFLICT = 2, PULL_MERGE_UNKNOWN = 3 };

typedef struct pull_state {
    uint16_t total;
    uint16_t passed;
    uint16_t failed;
    uint16_t pending;
    uint8_t state;
    uint8_t merge;
    uint8_t reserved[2];
} pull_state;

_Static_assert(sizeof(pull_state) == 12, "a pull state is 12 bytes");

__attribute__((warn_unused_result)) bool pull_read(const unsigned char *bytes, size_t len, pull_state *into);
__attribute__((warn_unused_result)) bool pull_same(const pull_state *one, const pull_state *two);

#endif
