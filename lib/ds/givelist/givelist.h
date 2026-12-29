#ifndef LIB_DS_GIVELIST_GIVELIST_H
#define LIB_DS_GIVELIST_GIVELIST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { GIVELIST_RECORDS_MOST = 8, GIVELIST_CURES_MOST = 3, GIVELIST_BYTES_MOST = 6144, GIVELIST_ONE_IN = 5 };

typedef enum { GIVELIST_DECISION = 1, GIVELIST_CURE, GIVELIST_LESSON } givelist_kind;

typedef enum { GIVELIST_UNCHECKED = 1, GIVELIST_CHECKED, GIVELIST_DOUBTED, GIVELIST_REPLACED } givelist_state;

typedef enum { GIVELIST_OWNER = 1, GIVELIST_USER, GIVELIST_FACTORY, GIVELIST_FOREIGN } givelist_origin;

typedef enum { GIVELIST_AT_START = 1, GIVELIST_CHECK_FAILED } givelist_when;

typedef enum { GIVELIST_GETS = 1, GIVELIST_CONTROL } givelist_group;

typedef struct givelist_record {
    core_str_t key;
    uint64_t number;
    uint32_t size;
    uint32_t helped;
    uint32_t harmed;
    givelist_kind kind;
    givelist_state state;
    givelist_origin origin;
    bool contradicted;
} givelist_record;

typedef struct givelist_book {
    const givelist_record *records;
    uint32_t count;
} givelist_book;

typedef struct givelist_moment {
    const core_str_t *folders;
    core_str_t error;
    uint64_t run;
    uint64_t seed;
    uint32_t folder_count;
    givelist_when when;
} givelist_moment;

typedef struct givelist_answer {
    uint64_t numbers[GIVELIST_RECORDS_MOST];
    uint32_t count;
    uint32_t bytes;
    givelist_group group;
} givelist_answer;

__attribute__((warn_unused_result)) givelist_group givelist_group_of(uint64_t run, uint64_t seed);
__attribute__((warn_unused_result)) givelist_answer givelist_choose(const givelist_book *book, const givelist_moment *moment);

#endif
