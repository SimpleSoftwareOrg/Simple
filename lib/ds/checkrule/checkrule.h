#ifndef LIB_DS_CHECKRULE_CHECKRULE_H
#define LIB_DS_CHECKRULE_CHECKRULE_H

#include <stdbool.h>
#include <stdint.h>

enum { CHECKRULE_EVERY_EDIT = 1000, CHECKRULE_LOOKS = 3 };

typedef enum { CHECKRULE_TRIAL = 1, CHECKRULE_ALWAYS, CHECKRULE_DRAWN, CHECKRULE_REMOVED } checkrule_state;

typedef enum { CHECKRULE_RECORD = 1, CHECKRULE_REPAIR, CHECKRULE_ADD, CHECKRULE_SWITCH } checkrule_stage;

typedef enum {
    CHECKRULE_NO_GROUP = 1,
    CHECKRULE_SECURITY,
    CHECKRULE_MEMORY,
    CHECKRULE_LOST_DATA,
    CHECKRULE_SECRETS,
    CHECKRULE_SANDBOX,
    CHECKRULE_OLD_LOGS,
    CHECKRULE_WAY_BACK,
    CHECKRULE_INCIDENT
} checkrule_group;

typedef enum {
    CHECKRULE_QUIET = 1,
    CHECKRULE_MISSED,
    CHECKRULE_RED_DRAWN,
    CHECKRULE_RED_BEFORE_GOOD,
    CHECKRULE_YES_AND_PROOF,
    CHECKRULE_TRIAL_PASSED,
    CHECKRULE_PROTECTED,
    CHECKRULE_SHARE_REFUSED,
    CHECKRULE_STATE_UNKNOWN,
    CHECKRULE_NOT_THIS_STAGE,
    CHECKRULE_FEW_RUNS,
    CHECKRULE_NO_LOOK,
    CHECKRULE_FEW_DAYS,
    CHECKRULE_MAY_CATCH,
    CHECKRULE_SHORT_WAIT,
    CHECKRULE_WEEK_FULL,
    CHECKRULE_TRIAL_YOUNG,
    CHECKRULE_TRIAL_NOISY,
    CHECKRULE_LOOK_AT_IT,
    CHECKRULE_GONE
} checkrule_reason;

typedef struct checkrule_figures {
    uint64_t wait_ms;
    uint32_t runs;
    uint32_t wait_timed;
    uint32_t asked_runs;
    uint32_t back_runs;
    uint32_t first_day;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t chance;
} checkrule_figures;

typedef struct checkrule_facts {
    checkrule_state state;
    checkrule_group group;
    checkrule_stage stage;
    uint32_t today;
    const uint32_t *moves;
    uint32_t move_count;
    uint32_t misses;
    uint32_t reds_drawn;
    uint32_t reds_before_good;
    uint64_t yes;
    uint64_t proof;
} checkrule_facts;

typedef struct checkrule_limits {
    uint32_t record_days;
    uint32_t start_share;
    uint32_t drawn_runs;
    uint32_t drawn_days;
    uint32_t drawn_chance;
    uint32_t drawn_wait_ms;
    uint32_t looks[CHECKRULE_LOOKS];
    uint32_t look_every;
    uint32_t week_days;
    uint32_t week_moves;
    uint32_t trial_reds;
    uint32_t trial_days;
    uint32_t trial_false_share;
    uint32_t trial_look_days;
} checkrule_limits;

typedef struct checkrule_answer {
    checkrule_state state;
    checkrule_reason reason;
    uint32_t share;
    bool moves;
} checkrule_answer;

__attribute__((warn_unused_result)) checkrule_limits checkrule_usual(void);
__attribute__((warn_unused_result)) checkrule_answer checkrule_next(const checkrule_figures *figures, const checkrule_facts *facts,
                                                                    const checkrule_limits *limits);
__attribute__((warn_unused_result)) bool checkrule_stage_may_follow(checkrule_stage stage, checkrule_stage asked, uint32_t days,
                                                                    const checkrule_limits *limits);

#endif
