#ifndef LIB_DS_DAYPLAN_DAYPLAN_H
#define LIB_DS_DAYPLAN_DAYPLAN_H

#include <stdbool.h>
#include <stdint.h>

enum { DAYPLAN_WORKS = 256, DAYPLAN_ROWS = 10 };

static const uint32_t DAYPLAN_NO_FORECAST = UINT32_MAX;
static const uint64_t DAYPLAN_NO_TIME = UINT64_MAX;

typedef enum { DAYPLAN_WAITING = 0, DAYPLAN_RUNNING, DAYPLAN_FOR_PERSON } dayplan_state;

typedef struct dayplan_work {
    dayplan_state state;
    uint32_t runs_left;
    uint32_t run_ms;
    uint32_t agent_ms;
    uint32_t ran_ms;
} dayplan_work;

typedef struct dayplan_question {
    const dayplan_work *works;
    uint32_t count;
    uint32_t free_places;
    uint64_t now_ms;
    uint64_t agent_left_ms;
    uint64_t reset_ms;
} dayplan_question;

typedef enum { DAYPLAN_NOTHING = 0, DAYPLAN_MACHINE, DAYPLAN_ACCOUNT, DAYPLAN_PERSON } dayplan_holder;

typedef struct dayplan_laid {
    uint64_t start_ms;
    uint64_t end_ms;
    dayplan_holder held_by;
    bool begun;
} dayplan_laid;

typedef struct dayplan_table {
    uint64_t time_ms;
    uint64_t agent_left_ms;
    uint64_t free_places;
    dayplan_laid laid[DAYPLAN_WORKS];
} dayplan_table;

typedef struct dayplan_row {
    uint64_t start_ms;
    uint64_t end_ms;
    uint32_t work;
    uint32_t runs_left;
    dayplan_holder held_by;
} dayplan_row;

typedef struct dayplan_answer {
    uint32_t count;
    dayplan_row rows[DAYPLAN_ROWS];
} dayplan_answer;

__attribute__((warn_unused_result)) bool dayplan_lay(dayplan_table *table, const dayplan_question *question, dayplan_answer *answer);

#endif
