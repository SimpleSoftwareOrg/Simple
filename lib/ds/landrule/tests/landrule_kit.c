#include "lib/ds/landrule/tests/landrule_kit.h"

#include <string.h>

#include "lib/ds/landrule/landrule.h"

enum { KIT_CHANGE = 1000 };

bool rulekit_begin(landline *line, uint32_t count) {
    memset(line, 0, sizeof *line);
    bool begun = rulekit_main_moved(line, 1) == LANDLINE_APPLIED;
    for (uint32_t seat = 1; begun && seat <= count; seat++) begun = rulekit_join(line, seat) == LANDLINE_APPLIED;
    return begun;
}

bool rulekit_begin_full(landline *line, uint32_t time_s) {
    bool begun = rulekit_begin(line, LANDRULE_BATCH + LANDLINE_BUILDS);
    for (uint32_t build = 1; begun && build <= LANDLINE_BUILDS; build++) {
        begun = rulekit_start(line, build, LANDRULE_BATCH + build, time_s) == LANDLINE_APPLIED &&
                rulekit_end(line, build, LANDLINE_MACHINE_FAILED, 0) == LANDLINE_APPLIED;
    }
    return begun;
}

bool rulekit_begin_repairs(landline *line, uint32_t time_s) {
    bool begun = rulekit_begin(line, 1) && rulekit_green(line, 1, 1, time_s) == LANDLINE_APPLIED &&
                 rulekit_land(line, 1) == LANDLINE_APPLIED && rulekit_main_red(line, KIT_CHECK, time_s - 1) == LANDLINE_APPLIED;
    for (uint32_t repair = 1; begun && repair < LANDRULE_REPAIRS; repair++) {
        begun = rulekit_join_repair(line, repair + 1) == LANDLINE_APPLIED &&
                rulekit_start(line, repair + 1, repair, time_s) == LANDLINE_APPLIED &&
                rulekit_end(line, repair + 1, LANDLINE_DONE, 1) == LANDLINE_APPLIED;
    }
    return begun && rulekit_join_repair(line, LANDRULE_REPAIRS + 1) == LANDLINE_APPLIED;
}

landline_rc rulekit_join(landline *line, uint32_t seat) {
    return rulekit_join_as(line, seat, LANDLINE_USUAL, false);
}

landline_rc rulekit_join_repair(landline *line, uint32_t seat) {
    return rulekit_join_as(line, seat, LANDLINE_REPAIR_OF_LATEST, false);
}

landline_rc rulekit_join_as(landline *line, uint32_t seat, uint16_t repair, bool alone) {
    landline_fact fact = {.kind = LANDLINE_JOINED, .seat = seat, .change = KIT_CHANGE + seat, .repair = repair, .alone = alone};
    return landline_apply(line, &fact);
}

landline_rc rulekit_leave(landline *line, uint32_t seat) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LEFT, .seat = seat, .why = LANDLINE_SENT_BACK});
}

landline_rc rulekit_hold(landline *line, uint32_t seat, uint32_t blocker) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_HELD, .seat = seat, .other_seat = blocker});
}

landline_rc rulekit_open(landline *line, uint32_t depth) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LANDING, .digest = landline_digest(line, depth)});
}

landline_rc rulekit_land(landline *line, uint32_t depth) {
    landline_fact fact = {.kind = LANDLINE_LANDED, .digest = landline_digest(line, depth)};
    landline_rc opened = rulekit_open(line, depth);
    return opened == LANDLINE_APPLIED ? landline_apply(line, &fact) : opened;
}

landline_rc rulekit_main_moved(landline *line, uint32_t number) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = number});
}

landline_rc rulekit_main_red(landline *line, uint32_t check, uint32_t time_s) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_RED, .check = check, .time_s = time_s});
}

landline_rc rulekit_main_green(landline *line, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_GREEN, .check = check});
}

landline_rc rulekit_start(landline *line, uint32_t build, uint32_t depth, uint32_t time_s) {
    landline_fact fact = {.kind = LANDLINE_BUILD_STARTED, .build = build, .depth = depth, .time_s = time_s};
    fact.digest = landline_digest(line, depth);
    return landline_apply(line, &fact);
}

landline_rc rulekit_end(landline *line, uint32_t build, landline_how how, uint32_t reds) {
    landline_fact fact = {.kind = LANDLINE_BUILD_ENDED, .build = build, .how = how, .required = KIT_REQUIRED, .seen = KIT_REQUIRED, .reds = reds};
    for (uint32_t index = 0; index < reds && index < LANDLINE_NAMED_REDS; index++) fact.named_reds[index] = KIT_CHECK + index;
    return landline_apply(line, &fact);
}

landline_rc rulekit_end_seen(landline *line, uint32_t build, uint32_t required, uint32_t seen) {
    return landline_apply(
        line, &(landline_fact){.kind = LANDLINE_BUILD_ENDED, .build = build, .how = LANDLINE_DONE, .required = required, .seen = seen});
}

landline_rc rulekit_green(landline *line, uint32_t build, uint32_t depth, uint32_t time_s) {
    landline_rc started = rulekit_start(line, build, depth, time_s);
    return started == LANDLINE_APPLIED ? rulekit_end(line, build, LANDLINE_DONE, 0) : started;
}

landline_rc rulekit_clear(landline *line, uint32_t build, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_RED_CLEARED, .build = build, .check = check});
}
