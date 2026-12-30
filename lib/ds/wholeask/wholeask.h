#ifndef LIB_DS_WHOLEASK_WHOLEASK_H
#define LIB_DS_WHOLEASK_WHOLEASK_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/buildask/buildask.h"

enum { WHOLEASK_TARGETS = 16384, WHOLEASK_LIST_BYTES = 1048576, WHOLEASK_TIME_MOST_MS = 86400000 };

typedef enum wholeask_rc {
    WHOLEASK_CUT = 0,
    WHOLEASK_BAD_PARTS,
    WHOLEASK_NOT_A_WHOLE,
    WHOLEASK_REFUSED,
    WHOLEASK_TOO_LARGE,
    WHOLEASK_BAD_TIMES,
    WHOLEASK_TOO_FEW
} wholeask_rc;

typedef struct wholeask_time {
    uint64_t expected_ms;
    uint32_t modes;
} wholeask_time;

typedef struct wholeask_case {
    const buildask_question *question;
    const buildask_rules *rules;
    const wholeask_time *times;
    uint32_t count;
} wholeask_case;

typedef struct wholeask_cut {
    uint32_t parts;
    buildask_question questions[BUILDASK_PARTS];
} wholeask_cut;

typedef struct wholeask_room {
    uint64_t keys[WHOLEASK_TARGETS];
    uint64_t times_ms[WHOLEASK_TARGETS];
    uint32_t part_of[WHOLEASK_TARGETS];
    char lists[WHOLEASK_LIST_BYTES];
} wholeask_room;

typedef struct wholeask_answers {
    const buildask_answer *parts[BUILDASK_PARTS];
} wholeask_answers;

typedef struct wholeask_missing {
    core_str_t name;
    uint32_t modes;
    uint64_t pairs;
} wholeask_missing;

typedef struct wholeask_joined {
    buildask_judged judged;
    wholeask_missing missing;
} wholeask_joined;

__attribute__((warn_unused_result)) uint32_t wholeask_parts(const wholeask_case *given, uint64_t goal_ms, wholeask_room *room);
__attribute__((warn_unused_result)) wholeask_rc wholeask_split(const wholeask_case *given, uint32_t parts, wholeask_room *room, wholeask_cut *cut);
__attribute__((warn_unused_result)) wholeask_joined wholeask_join(const wholeask_case *given, const wholeask_cut *cut, const wholeask_answers *answers,
                                                                  buildask_answer *into);

#endif
