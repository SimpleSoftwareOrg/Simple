#ifndef LIB_DS_BUILDTIMES_BUILDTIMES_H
#define LIB_DS_BUILDTIMES_BUILDTIMES_H

#include <stdbool.h>
#include <stdint.h>

enum { BUILDTIMES_KEPT = 512, BUILDTIMES_ENOUGH = 20, BUILDTIMES_SHARE_PERMILLE = 900, BUILDTIMES_START_GOALS = 5 };

typedef enum { BUILDTIMES_FOLDER = 1, BUILDTIMES_LATEST, BUILDTIMES_GOOD } buildtimes_kind;

typedef enum { BUILDTIMES_WAITED = 0, BUILDTIMES_FIRST_RED, BUILDTIMES_ENDED, BUILDTIMES_GREEN } buildtimes_figure;

typedef enum { BUILDTIMES_TOO_FEW = 0, BUILDTIMES_REACHED, BUILDTIMES_MISSED } buildtimes_state;

typedef struct buildtimes_goal {
    uint32_t project;
    uint32_t kind;
    buildtimes_figure figure;
    uint32_t targets_most;
    uint32_t within_ms;
} buildtimes_goal;

typedef struct buildtimes_line {
    uint64_t at_ms;
    uint32_t project;
    uint32_t kind;
    uint32_t targets;
    uint32_t waited_ms;
    uint32_t first_red_ms;
    uint32_t ended_ms;
    bool fault;
} buildtimes_line;

typedef struct buildtimes_series {
    buildtimes_goal goal;
    uint32_t count;
    uint32_t next;
    uint32_t within;
    uint64_t faults;
    uint64_t missed_since_ms;
    bool missed;
    uint32_t times_ms[BUILDTIMES_KEPT];
} buildtimes_series;

typedef struct buildtimes_answer {
    uint64_t missed_since_ms;
    uint64_t faults;
    uint32_t count;
    uint32_t share_permille;
    uint32_t middle_ms;
    uint32_t nine_of_ten_ms;
    buildtimes_state state;
} buildtimes_answer;

void buildtimes_start_goals(uint32_t project, uint32_t small, buildtimes_goal goals[BUILDTIMES_START_GOALS]);
void buildtimes_begin(buildtimes_series *series, const buildtimes_goal *goals, uint32_t count);
__attribute__((warn_unused_result)) uint32_t buildtimes_add(buildtimes_series *series, uint32_t count, const buildtimes_line *line);
__attribute__((warn_unused_result)) buildtimes_answer buildtimes_look(const buildtimes_series *series);

#endif
