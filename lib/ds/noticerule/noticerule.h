#ifndef LIB_DS_NOTICERULE_NOTICERULE_H
#define LIB_DS_NOTICERULE_NOTICERULE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    NOTICERULE_STEP_AGENT = 1,
    NOTICERULE_STEP_LEAD,
    NOTICERULE_STEP_OWNERS,
    NOTICERULE_STEP_PERSON
} noticerule_step;

typedef enum {
    NOTICERULE_ACTION_NONE = 1,
    NOTICERULE_ACTION_ANSWER,
    NOTICERULE_ACTION_OPEN,
    NOTICERULE_ACTION_LOOK
} noticerule_action;

typedef enum {
    NOTICERULE_FACT_NO_UNDO = 1,
    NOTICERULE_FACT_USERS_HURT = 2,
    NOTICERULE_FACT_STANDSTILL = 4
} noticerule_fact;

typedef enum {
    NOTICERULE_WAY_OWN = 1,
    NOTICERULE_WAY_TOUCH,
    NOTICERULE_WAY_LEAD,
    NOTICERULE_WAY_SILENCE
} noticerule_way;

typedef enum { NOTICERULE_NOW = 1, NOTICERULE_FOR_YOU, NOTICERULE_NEWS } noticerule_loudness;

typedef enum { NOTICERULE_WAIT = 1, NOTICERULE_TAKE, NOTICERULE_STAY, NOTICERULE_REFUSED } noticerule_end;

typedef struct noticerule_row {
    noticerule_step first;
    noticerule_action action;
    uint32_t may_claim;
    noticerule_way answer;
    bool at_once_by_day;
} noticerule_row;

typedef struct noticerule_entry {
    uint64_t until;
    uint32_t facts;
    uint32_t choices;
    uint32_t proposal;
    bool can_undo;
} noticerule_entry;

__attribute__((warn_unused_result)) noticerule_loudness noticerule_level(const noticerule_row *row, uint32_t facts, uint32_t choices);
__attribute__((warn_unused_result)) noticerule_end noticerule_silence(const noticerule_entry *entry, uint64_t now);
__attribute__((warn_unused_result)) bool noticerule_counts(const noticerule_row *row, const noticerule_entry *entry, noticerule_step step, noticerule_way way);

#endif
