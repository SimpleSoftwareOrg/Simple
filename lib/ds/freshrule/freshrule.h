#ifndef LIB_DS_FRESHRULE_FRESHRULE_H
#define LIB_DS_FRESHRULE_FRESHRULE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/buildask/buildask.h"

enum { FRESHRULE_LISTED = 256, FRESHRULE_RUNS = 3, FRESHRULE_LOUD_NIGHTS = 2 };

typedef enum { FRESHRULE_NO_RESULT = 0, FRESHRULE_GREEN, FRESHRULE_RED } freshrule_said;

typedef struct freshrule_target {
    uint64_t target;
    freshrule_said said;
} freshrule_target;

typedef struct freshrule_list {
    const freshrule_target *targets;
    uint32_t count;
} freshrule_list;

typedef struct freshrule_build {
    freshrule_list list;
    buildask_digest tree;
    buildask_digest engine;
    buildask_digest image;
} freshrule_build;

typedef struct freshrule_night {
    freshrule_build fresh;
    freshrule_build stored;
    buildask_verdict fresh_verdict;
    uint64_t oldest_answer;
    uint32_t run_count;
    freshrule_list runs[FRESHRULE_RUNS];
} freshrule_night;

typedef struct freshrule_past {
    uint64_t trusted;
    buildask_digest engine;
    buildask_digest image;
    uint32_t nights_not_done;
} freshrule_past;

typedef enum {
    FRESHRULE_NOT_DONE = 0,
    FRESHRULE_SAME,
    FRESHRULE_ASK_AGAIN,
    FRESHRULE_UNSTEADY,
    FRESHRULE_DIFFERS
} freshrule_verdict;

typedef struct freshrule_difference {
    uint64_t target;
    freshrule_said stored;
    freshrule_said fresh;
    bool unsteady;
} freshrule_difference;

typedef struct freshrule_doubt {
    uint64_t from;
    buildask_digest engine;
    buildask_digest image;
} freshrule_doubt;

typedef struct freshrule_result {
    freshrule_verdict verdict;
    bool loud;
    uint32_t compared;
    uint32_t different;
    uint32_t unsteady;
    uint32_t without_fresh;
    uint32_t without_stored;
    freshrule_past next;
    freshrule_doubt doubt;
    freshrule_difference differences[FRESHRULE_LISTED];
} freshrule_result;

typedef struct freshrule_proof {
    uint64_t answer;
    buildask_digest engine;
    buildask_digest image;
} freshrule_proof;

typedef struct freshrule_row {
    uint64_t first;
    uint64_t last;
    uint32_t count;
} freshrule_row;

void freshrule_judge(const freshrule_past *past, const freshrule_night *night, freshrule_result *result);
__attribute__((warn_unused_result)) freshrule_row freshrule_concerned(const freshrule_doubt *doubt, const freshrule_proof *proofs, uint32_t count);

#endif
