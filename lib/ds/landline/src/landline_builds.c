#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

static landline_build *build_of(landline *line, uint32_t number) {
    for (uint32_t index = 0; number != 0 && index < LANDLINE_BUILDS; index++) {
        if (line->builds[index].number == number) return &line->builds[index];
    }
    return NULL;
}

static landline_build *place_for(landline *line, uint64_t digest) {
    landline_build *oldest = NULL;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        landline_build *build = &line->builds[index];
        uint32_t depth;
        if (build->digest == digest) return build;
        if (landline_depth_of(line, build->digest, &depth)) continue;
        if (oldest == NULL || build->number < oldest->number) oldest = build;
    }
    return oldest;
}

uint32_t landline_tried(const landline *line) {
    uint32_t deepest = 0;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &line->builds[index];
        uint32_t depth;
        if (build->number == 0 || (build->how != LANDLINE_RUNNING && build->how != LANDLINE_DONE)) continue;
        if (landline_depth_of(line, build->digest, &depth) && depth > deepest) deepest = depth;
    }
    return deepest;
}

landline_rc landline_start_build(landline *line, const landline_fact *fact) {
    landline_build *build;
    if (fact->build <= line->newest_build) return LANDLINE_BUILD_KNOWN;
    if (fact->digest == 0 || landline_digest(line, fact->depth) != fact->digest) return LANDLINE_NO_SUCH_STACK;
    build = place_for(line, fact->digest);
    if (build == NULL) return LANDLINE_BUILDS_FULL;
    line->newest_build = fact->build;
    *build = (landline_build){.digest = fact->digest, .number = fact->build, .machine = fact->machine, .started_s = fact->time_s};
    return LANDLINE_APPLIED;
}

static bool is_end(landline_how how) {
    return how == LANDLINE_DONE || how == LANDLINE_MACHINE_FAILED || how == LANDLINE_VOID;
}

landline_rc landline_end_build(landline *line, const landline_fact *fact) {
    landline_build *build = build_of(line, fact->build);
    if (!is_end(fact->how)) return LANDLINE_UNKNOWN_FACT;
    if (build == NULL) return LANDLINE_NO_SUCH_BUILD;
    if (build->how != LANDLINE_RUNNING) return LANDLINE_BUILD_OVER;
    build->how = fact->how;
    build->required = fact->required;
    build->seen = fact->seen;
    build->reds = fact->reds;
    memcpy(build->named_reds, fact->named_reds, sizeof build->named_reds);
    return LANDLINE_APPLIED;
}

landline_rc landline_clear_red(landline *line, const landline_fact *fact) {
    landline_build *build = build_of(line, fact->build);
    uint32_t reds = 0;
    if (build == NULL) return LANDLINE_NO_SUCH_BUILD;
    for (uint32_t index = 0; index < build->reds && index < LANDLINE_NAMED_REDS; index++) {
        if (build->named_reds[index] == fact->check) reds |= UINT32_C(1) << index;
    }
    if ((reds & ~build->cleared) == 0) return LANDLINE_NO_SUCH_RED;
    build->cleared |= reds;
    return LANDLINE_APPLIED;
}
