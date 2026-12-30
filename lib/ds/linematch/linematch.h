#ifndef LIB_DS_LINEMATCH_LINEMATCH_H
#define LIB_DS_LINEMATCH_LINEMATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    LINEMATCH_STEPS = 2048,
    LINEMATCH_SETS = 128,
    LINEMATCH_SET_WORDS = 8,
    LINEMATCH_GROUPS = 9,
    LINEMATCH_MARKS_OF_GROUP = 2,
    LINEMATCH_MARKS = LINEMATCH_MARKS_OF_GROUP * (LINEMATCH_GROUPS + 1),
    LINEMATCH_REPEATS = 255,
    LINEMATCH_DEPTH = 16,
    LINEMATCH_PREFIX = 64
};

static const uint32_t linematch_none = UINT32_MAX;

typedef enum linematch_spelling { LINEMATCH_BASIC = 0, LINEMATCH_EXTENDED, LINEMATCH_FIXED } linematch_spelling;

typedef struct linematch_options {
    linematch_spelling spelling;
    bool ignore_case;
    bool whole_word;
    bool whole_line;
} linematch_options;

typedef enum linematch_rc {
    LINEMATCH_GOOD = 0,
    LINEMATCH_TOO_LARGE,
    LINEMATCH_BAD_GROUP,
    LINEMATCH_BAD_SET,
    LINEMATCH_BAD_COUNT,
    LINEMATCH_NOTHING_TO_REPEAT,
    LINEMATCH_UNKNOWN_ESCAPE,
    LINEMATCH_BACK_REFERENCE,
    LINEMATCH_LOOK_AROUND,
    LINEMATCH_OUTSIDE_ASCII
} linematch_rc;

typedef struct linematch_step {
    uint32_t kind;
    uint32_t value;
    uint32_t first;
    uint32_t second;
} linematch_step;

typedef struct linematch_set {
    uint32_t words[LINEMATCH_SET_WORDS];
} linematch_set;

typedef struct linematch_program {
    linematch_step steps[LINEMATCH_STEPS];
    linematch_set sets[LINEMATCH_SETS];
    uint32_t step_count;
    uint32_t set_count;
    uint32_t groups;
    uint32_t prefix_length;
    char prefix[LINEMATCH_PREFIX];
    bool backslash_in_set;
    bool digit_escape;
} linematch_program;

typedef struct linematch_threads {
    uint32_t count;
    uint32_t steps[LINEMATCH_STEPS];
    uint32_t marks[LINEMATCH_STEPS][LINEMATCH_MARKS];
} linematch_threads;

typedef struct linematch_wait {
    uint32_t step;
    uint32_t mark;
    uint32_t value;
} linematch_wait;

typedef struct linematch_memory {
    linematch_threads lists[2];
    uint64_t seen[LINEMATCH_STEPS];
    linematch_wait waits[LINEMATCH_STEPS];
    uint32_t waiting;
    uint32_t marks[LINEMATCH_MARKS];
    uint32_t found[LINEMATCH_MARKS];
    bool is_found;
    uint64_t turn;
    uint64_t visited;
} linematch_memory;

typedef struct linematch_line {
    core_str_t text;
    size_t from;
} linematch_line;

__attribute__((warn_unused_result)) linematch_rc linematch_compile(core_str_t pattern, const linematch_options *options, linematch_program *program);

__attribute__((warn_unused_result)) bool linematch_find(const linematch_program *program, linematch_line line, linematch_memory *memory);

#endif
