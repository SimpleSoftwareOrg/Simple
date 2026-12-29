#ifndef LIB_DS_DISPATCHRULE_DISPATCHRULE_H
#define LIB_DS_DISPATCHRULE_DISPATCHRULE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/crewrole/crewrole.h"

enum { DISPATCHRULE_RULES_MOST = 32 };

typedef enum {
    DISPATCHRULE_RUN = 1,
    DISPATCHRULE_CHECK,
    DISPATCHRULE_LANDING,
    DISPATCHRULE_ASKED,
    DISPATCHRULE_ANSWERED,
    DISPATCHRULE_LIMIT,
    DISPATCHRULE_PLACE,
    DISPATCHRULE_INTERFACE,
    DISPATCHRULE_OTHER
} dispatchrule_what;

typedef enum { DISPATCHRULE_DONE = 1, DISPATCHRULE_FAILED, DISPATCHRULE_LOST, DISPATCHRULE_LOST_AGAIN } dispatchrule_state;

typedef enum {
    DISPATCHRULE_TOUCHES_NOTHING = 1,
    DISPATCHRULE_TOUCHES_MONEY,
    DISPATCHRULE_TOUCHES_RIGHTS,
    DISPATCHRULE_TOUCHES_DELETING,
    DISPATCHRULE_TOUCHES_OUTSIDE
} dispatchrule_touches;

typedef enum { DISPATCHRULE_NO = 1, DISPATCHRULE_YES = 2, DISPATCHRULE_EITHER = 3 } dispatchrule_needs;

typedef enum {
    DISPATCHRULE_NEXT_STEP = 1,
    DISPATCHRULE_WAKE,
    DISPATCHRULE_REPEAT,
    DISPATCHRULE_TELL,
    DISPATCHRULE_LEAD
} dispatchrule_answer;

typedef struct dispatchrule_event {
    uint64_t item;
    dispatchrule_what what;
    dispatchrule_state state;
    crewrole_job job;
    dispatchrule_touches touches;
    bool open;
} dispatchrule_event;

typedef struct dispatchrule_rule {
    dispatchrule_what what;
    dispatchrule_state state;
    uint32_t jobs;
    dispatchrule_needs item;
    dispatchrule_needs open;
    dispatchrule_answer answer;
} dispatchrule_rule;

typedef struct dispatchrule_table {
    uint32_t count;
    dispatchrule_rule rows[DISPATCHRULE_RULES_MOST];
} dispatchrule_table;

typedef struct dispatchrule_decision {
    dispatchrule_answer answer;
    uint32_t rule;
} dispatchrule_decision;

__attribute__((warn_unused_result)) const dispatchrule_table *dispatchrule_first_table(void);
__attribute__((warn_unused_result)) bool dispatchrule_fits(const dispatchrule_rule *rule, const dispatchrule_event *event);
__attribute__((warn_unused_result)) dispatchrule_decision dispatchrule_decide(const dispatchrule_table *table, const dispatchrule_event *event);

#endif
