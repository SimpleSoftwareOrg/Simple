#include "lib/ds/buildtimes/tests/buildtimes_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { LAST = 512, FEW = 20 };

static const uint64_t UNKNOWN_MS = UINT32_MAX;

buildtimes_goal buildtimes_kit_goal(void) {
    return (buildtimes_goal){.project = 1, .kind = BUILDTIMES_FOLDER, .figure = BUILDTIMES_ENDED, .within_ms = 100};
}

buildtimes_line buildtimes_kit_line(uint64_t at_ms, uint32_t ended_ms) {
    return (buildtimes_line){.at_ms = at_ms, .project = 1, .kind = BUILDTIMES_FOLDER, .targets = 1, .ended_ms = ended_ms};
}

bool buildtimes_kit_feed(buildtimes_series *series, uint32_t count, uint32_t ended_ms) {
    for (uint32_t index = 0; index < count; index++) {
        buildtimes_line line = buildtimes_kit_line(series->count + UINT64_C(1), ended_ms);
        if (buildtimes_add(series, 1, &line) != 1u) return false;
    }
    return true;
}

void buildtimes_plain_begin(buildtimes_plain *plain, const buildtimes_goal *goal) {
    memset(plain, 0, sizeof *plain);
    plain->goal = *goal;
}

static bool plain_time(buildtimes_figure figure, const buildtimes_line *line, uint64_t *time_ms) {
    uint64_t waited = line->waited_ms == UNKNOWN_MS ? 0 : line->waited_ms;
    switch (figure) {
        case BUILDTIMES_WAITED:
            *time_ms = line->waited_ms;
            return line->waited_ms != UNKNOWN_MS;
        case BUILDTIMES_FIRST_RED:
            *time_ms = waited + line->first_red_ms;
            return line->first_red_ms > 0 && line->first_red_ms < UNKNOWN_MS;
        case BUILDTIMES_ENDED:
            *time_ms = waited + line->ended_ms;
            return line->ended_ms < UNKNOWN_MS;
        case BUILDTIMES_GREEN:
            *time_ms = waited + line->ended_ms;
            return line->ended_ms < UNKNOWN_MS && line->first_red_ms == 0;
    }
    return false;
}

static uint32_t first_kept(const buildtimes_plain *plain) {
    return plain->count > LAST ? plain->count - LAST : 0;
}

static uint32_t plain_within(const buildtimes_plain *plain) {
    uint32_t within = 0;
    for (uint32_t index = first_kept(plain); index < plain->count; index++) {
        if (plain->times_ms[index] <= plain->goal.within_ms) within++;
    }
    return within;
}

static void plain_follow(buildtimes_plain *plain, uint64_t at_ms) {
    uint32_t kept = plain->count - first_kept(plain);
    uint32_t late = kept - plain_within(plain);
    bool missed = late * 10 > kept;
    if (kept < FEW) return;
    if (missed && !plain->missed) plain->since_ms = at_ms;
    if (!missed) plain->since_ms = 0;
    plain->missed = missed;
}

bool buildtimes_plain_add(buildtimes_plain *plain, const buildtimes_line *line) {
    uint64_t time_ms = 0;
    bool any_size = plain->goal.targets_most == 0;
    if (line->project != plain->goal.project || line->kind != plain->goal.kind) return false;
    if (!any_size && line->targets > plain->goal.targets_most) return false;
    if (line->fault) {
        plain->faults++;
        return false;
    }
    if (!plain_time(plain->goal.figure, line, &time_ms)) return false;
    plain->times_ms[plain->count] = (time_ms < UNKNOWN_MS ? time_ms : UNKNOWN_MS) & UINT32_MAX;
    plain->count++;
    plain_follow(plain, line->at_ms);
    return true;
}

static void sort_last(const buildtimes_plain *plain, uint32_t sorted[LAST]) {
    uint32_t count = 0;
    for (uint32_t index = first_kept(plain); index < plain->count; index++) {
        uint32_t place = count;
        for (; place > 0 && sorted[place - 1] > plain->times_ms[index]; place--) sorted[place] = sorted[place - 1];
        sorted[place] = plain->times_ms[index];
        count++;
    }
}

static bool figures_agree(const buildtimes_plain *plain, const buildtimes_answer *answer, uint32_t count) {
    static uint32_t sorted[LAST];
    sort_last(plain, sorted);
    if (answer->share_permille != plain_within(plain) * 1000 / count) return false;
    if (answer->middle_ms != sorted[(count + 1) / 2 - 1]) return false;
    return answer->nine_of_ten_ms == sorted[(count * 9 + 9) / 10 - 1];
}

bool buildtimes_plain_agrees(const buildtimes_plain *plain, const buildtimes_series *series) {
    buildtimes_answer answer = buildtimes_look(series);
    uint32_t count = plain->count - first_kept(plain);
    if (answer.count != count || answer.faults != plain->faults || answer.missed_since_ms != plain->since_ms) return false;
    if (count < FEW) {
        bool empty = answer.share_permille == 0 && answer.middle_ms == 0 && answer.nine_of_ten_ms == 0;
        return empty && answer.state == BUILDTIMES_TOO_FEW;
    }
    if (answer.state != (plain->missed ? BUILDTIMES_MISSED : BUILDTIMES_REACHED)) return false;
    return figures_agree(plain, &answer, count);
}
