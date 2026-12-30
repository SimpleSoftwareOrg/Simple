#ifndef LIB_DS_CHECKPICK_CHECKPICK_H
#define LIB_DS_CHECKPICK_CHECKPICK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkrule/checkrule.h"

enum { CHECKPICK_MOST = 4096 };

typedef struct checkpick_check {
    uint64_t number;
    checkrule_state state;
    uint32_t expected_ms;
    uint32_t share;
    uint32_t chance;
    bool is_protected;
} checkpick_check;

typedef struct checkpick_question {
    const checkpick_check *checks;
    uint64_t random;
    uint32_t count;
    uint32_t budget_ms;
} checkpick_question;

typedef enum {
    CHECKPICK_ALWAYS = 1,
    CHECKPICK_DRAWN,
    CHECKPICK_TRIAL,
    CHECKPICK_NOT_DRAWN,
    CHECKPICK_NO_ROOM,
    CHECKPICK_REMOVED
} checkpick_reason;

typedef struct checkpick_pick {
    uint32_t row;
    checkpick_reason reason;
} checkpick_pick;

typedef struct checkpick_answer {
    checkpick_pick picks[CHECKPICK_MOST];
    uint64_t expected_ms;
    uint32_t picked;
    uint32_t left_out;
    bool over_budget;
} checkpick_answer;

__attribute__((warn_unused_result)) bool checkpick_choose(const checkpick_question *question, checkpick_answer *answer);

#endif
