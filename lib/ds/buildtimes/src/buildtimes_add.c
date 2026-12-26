#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildtimes/buildtimes.h"

enum { WHOLE_PERMILLE = 1000, SMALL_GOAL = 2 };

void buildtimes_start_goals(uint32_t project, uint32_t small, buildtimes_goal goals[BUILDTIMES_START_GOALS]) {
    static const buildtimes_goal start[BUILDTIMES_START_GOALS] = {
        {0, BUILDTIMES_FOLDER, BUILDTIMES_WAITED, 0, 2000},  {0, BUILDTIMES_FOLDER, BUILDTIMES_FIRST_RED, 0, 20000},
        {0, BUILDTIMES_LATEST, BUILDTIMES_GREEN, 0, 180000}, {0, BUILDTIMES_LATEST, BUILDTIMES_GREEN, 0, 600000},
        {0, BUILDTIMES_GOOD, BUILDTIMES_ENDED, 0, 600000},
    };
    for (uint32_t index = 0; index < BUILDTIMES_START_GOALS; index++) {
        goals[index] = start[index];
        goals[index].project = project;
    }
    goals[SMALL_GOAL].targets_most = small;
}

void buildtimes_begin(buildtimes_series *series, const buildtimes_goal *goals, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        memset(&series[index], 0, sizeof series[index]);
        series[index].goal = goals[index];
    }
}

static bool is_judged(const buildtimes_goal *goal, const buildtimes_line *line) {
    if (goal->project != line->project || goal->kind != line->kind) return false;
    return goal->targets_most == 0 || line->targets <= goal->targets_most;
}

static bool has_time(const buildtimes_goal *goal, const buildtimes_line *line) {
    if (goal->figure == BUILDTIMES_WAITED) return line->waited_ms != UINT32_MAX;
    if (goal->figure == BUILDTIMES_FIRST_RED) return line->first_red_ms != 0;
    return goal->figure != BUILDTIMES_GREEN || line->first_red_ms == 0;
}

static uint32_t part_of(const buildtimes_goal *goal, const buildtimes_line *line) {
    if (goal->figure == BUILDTIMES_WAITED) return 0;
    return goal->figure == BUILDTIMES_FIRST_RED ? line->first_red_ms : line->ended_ms;
}

static bool time_of(const buildtimes_goal *goal, const buildtimes_line *line, uint32_t *time_ms) {
    uint32_t part = part_of(goal, line);
    uint64_t sum = part;
    if (!has_time(goal, line) || part == UINT32_MAX) return false;
    if (line->waited_ms != UINT32_MAX) sum += line->waited_ms;
    *time_ms = sum > UINT32_MAX ? UINT32_MAX : sum & UINT32_MAX;
    return true;
}

static void follow(buildtimes_series *series, uint64_t at_ms) {
    if (series->count < BUILDTIMES_ENOUGH) return;
    if (series->within * WHOLE_PERMILLE >= series->count * BUILDTIMES_SHARE_PERMILLE) {
        series->missed = false;
        series->missed_since_ms = 0;
    } else if (!series->missed) {
        series->missed = true;
        series->missed_since_ms = at_ms;
    }
}

static void enter(buildtimes_series *series, uint32_t time_ms) {
    if (series->count < BUILDTIMES_KEPT) {
        series->count++;
    } else if (series->times_ms[series->next] <= series->goal.within_ms) {
        series->within--;
    }
    if (time_ms <= series->goal.within_ms) series->within++;
    series->times_ms[series->next] = time_ms;
    series->next = (series->next + 1u) % BUILDTIMES_KEPT;
}

uint32_t buildtimes_add(buildtimes_series *series, uint32_t count, const buildtimes_line *line) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t time_ms;
        if (!is_judged(&series[index].goal, line)) continue;
        if (line->fault) series[index].faults++;
        if (line->fault || !time_of(&series[index].goal, line, &time_ms)) continue;
        enter(&series[index], time_ms);
        follow(&series[index], line->at_ms);
        taken++;
    }
    return taken;
}
