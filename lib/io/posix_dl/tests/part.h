#ifndef LIB_IO_POSIX_DL_TESTS_PART_H
#define LIB_IO_POSIX_DL_TESTS_PART_H

#include <stdint.h>

enum { PART_NUMBERS = 2, PART_CONTRACT = 7 };

typedef struct part_table {
    uint32_t numbers[PART_NUMBERS];
    int32_t (*join)(int32_t left, int32_t right);
} part_table;

extern const part_table part_shown;

#endif
