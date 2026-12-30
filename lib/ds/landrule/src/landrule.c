#include "lib/ds/landrule/landrule.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static uint32_t least(uint32_t left, uint32_t right) {
    return left < right ? left : right;
}

static uint32_t longest_stack(const landline *line) {
    uint32_t waiting = landline_waiting(line);
    uint32_t depth = 0;
    while (depth < waiting && line->changes[depth].alone == 0) depth++;
    return depth == 0 ? least(1, waiting) : depth;
}

static const landline_build *build_of(const landline *line, uint32_t depth) {
    uint64_t digest = landline_digest(line, depth);
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        if (line->builds[index].number != 0 && line->builds[index].digest == digest) return &line->builds[index];
    }
    return NULL;
}

static landrule_reason judge_build(const landline_build *build) {
    uint32_t named = (UINT32_C(1) << least(build->reds, LANDLINE_NAMED_REDS)) - 1u;
    if (build->how == LANDLINE_RUNNING) return LANDRULE_BUILD_RUNS;
    if (build->how != LANDLINE_DONE) return LANDRULE_BUILD_FAILED;
    if (build->cleared != named) return LANDRULE_RED_OPEN;
    if (build->reds > LANDLINE_NAMED_REDS) return LANDRULE_REDS_UNNAMED;
    if (build->required == 0 || build->seen != build->required) return LANDRULE_CHECKS_DIFFER;
    return LANDRULE_LANDS;
}

static bool began_after_red(const landline *line, const landline_build *build) {
    for (uint32_t index = 0; index < line->mark_count; index++) {
        if (build->started_s <= line->marks[index].time_s) return false;
    }
    return true;
}

static landrule_reason judge(const landline *line, uint32_t depth) {
    const landline_build *build = build_of(line, depth);
    landrule_reason reason = build == NULL ? LANDRULE_NO_BUILD : judge_build(build);
    if (reason != LANDRULE_LANDS || line->mark_count == 0) return reason;
    if (line->changes[0].repair == 0) return LANDRULE_MAIN_RED;
    return began_after_red(line, build) ? LANDRULE_LANDS : LANDRULE_BEFORE_RED;
}

landrule_landing landrule_may_land(const landline *line) {
    landrule_landing landing = {.reason = line->landing != 0 ? LANDRULE_LANDING_OPEN : LANDRULE_NO_BUILD};
    if (line->landing != 0) return landing;
    for (uint32_t depth = longest_stack(line); depth > 0; depth--) {
        landrule_reason reason = judge(line, depth);
        if (reason == LANDRULE_LANDS) return (landrule_landing){depth, reason};
        if (reason != LANDRULE_NO_BUILD) landing.reason = reason;
    }
    return landing;
}

static bool is_late(const landline_build *build, uint32_t now_s) {
    if (build->number == 0 || build->how != LANDLINE_RUNNING) return false;
    return now_s >= build->started_s && now_s - build->started_s >= LANDRULE_VOID_S;
}

static uint32_t running(const landline *line) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &line->builds[index];
        uint32_t depth;
        if (build->number == 0 || build->how != LANDLINE_RUNNING) continue;
        if (landline_depth_of(line, build->digest, &depth)) count++;
    }
    return count;
}

static bool is_missing(landrule_reason reason) {
    return reason != LANDRULE_LANDS && reason != LANDRULE_BUILD_RUNS && reason != LANDRULE_RED_OPEN;
}

static uint32_t missing_among(const landline *line, uint32_t stacks, uint32_t batch, uint32_t changes) {
    for (uint32_t stack = 1; changes != 0 && stack <= stacks; stack++) {
        uint32_t depth = least(stack * batch, changes);
        if (is_missing(judge(line, depth))) return depth;
    }
    return 0;
}

static uint32_t missing(const landline *line) {
    uint32_t longest = longest_stack(line);
    uint32_t repairs = 0;
    if (line->mark_count == 0) return missing_among(line, LANDRULE_BUILDS, LANDRULE_BATCH, longest);
    while (repairs < longest && line->changes[repairs].repair != 0) repairs++;
    return missing_among(line, 1, LANDRULE_REPAIRS, repairs);
}

landrule_build landrule_next_build(const landline *line, uint32_t now_s) {
    uint32_t depth;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &line->builds[index];
        if (is_late(build, now_s)) return (landrule_build){.step = LANDRULE_VOID, .number = build->number};
    }
    if (line->main_number == 0 || running(line) >= LANDRULE_BUILDS) return (landrule_build){0};
    depth = missing(line);
    if (depth == 0) return (landrule_build){0};
    return (landrule_build){.step = LANDRULE_START, .depth = depth, .digest = landline_digest(line, depth)};
}
