#include "lib/ds/landline/tests/landline_kit.h"

#include <stddef.h>
#include <string.h>

enum { KIT_TIME = 77, KIT_MACHINE = 3, KIT_REQUIRED = 40 };

bool landline_kit_begin(landline *line, uint32_t count) {
    memset(line, 0, sizeof *line);
    bool begun = kit_main_moved(line, 1) == LANDLINE_APPLIED;
    for (uint32_t seat = 1; begun && seat <= count; seat++) begun = landline_kit_join(line, seat) == LANDLINE_APPLIED;
    return begun;
}

landline_rc kit_join_version(landline *line, uint32_t seat, uint32_t change) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = change});
}

landline_rc landline_kit_join(landline *line, uint32_t seat) {
    return kit_join_version(line, seat, KIT_CHANGE + seat);
}

landline_rc kit_join_repair(landline *line, uint32_t seat) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = KIT_CHANGE + seat, .repair = true});
}

landline_rc kit_leave(landline *line, uint32_t seat) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LEFT, .seat = seat, .why = LANDLINE_WITHDRAWN});
}

landline_rc kit_landing(landline *line, uint64_t digest) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LANDING, .digest = digest});
}

landline_rc kit_landed(landline *line, uint64_t digest) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LANDED, .digest = digest});
}

landline_rc kit_main_moved(landline *line, uint32_t number) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = number});
}

landline_rc kit_main_red(landline *line, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_RED, .check = check, .time_s = KIT_TIME});
}

landline_rc kit_main_green(landline *line, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_GREEN, .check = check});
}

landline_rc landline_kit_start(landline *line, uint32_t build, uint32_t depth) {
    landline_fact fact = {.kind = LANDLINE_BUILD_STARTED, .build = build, .depth = depth, .machine = KIT_MACHINE, .time_s = KIT_TIME + build};
    fact.digest = landline_digest(line, depth);
    return landline_apply(line, &fact);
}

landline_rc landline_kit_end(landline *line, uint32_t build, landline_how how, uint32_t reds) {
    landline_fact fact = {.kind = LANDLINE_BUILD_ENDED, .build = build, .how = how, .required = KIT_REQUIRED, .seen = KIT_REQUIRED, .reds = reds};
    for (uint32_t index = 0; index < reds && index < LANDLINE_NAMED_REDS; index++) fact.named_reds[index] = KIT_CHECK + index;
    return landline_apply(line, &fact);
}

landline_rc kit_clear(landline *line, uint32_t build, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_RED_CLEARED, .build = build, .check = check});
}

landline_rc kit_hold(landline *line, uint32_t seat, uint32_t blocker) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_HELD, .seat = seat, .other_seat = blocker});
}

const landline_build *landline_kit_build(const landline *line, uint32_t build) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        if (line->builds[index].number == build) return &line->builds[index];
    }
    return NULL;
}

uint32_t kit_depth(const landline *line, uint32_t build) {
    const landline_build *row = landline_kit_build(line, build);
    uint32_t depth;
    return row != NULL && landline_depth_of(line, row->digest, &depth) ? depth : KIT_NOT_CURRENT;
}
