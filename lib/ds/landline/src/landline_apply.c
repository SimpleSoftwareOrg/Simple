#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landline/src/landline_internal.h"

typedef landline_rc (*fact_rule)(landline *line, const landline_fact *fact);

static bool change_waits(const landline *line, uint32_t change) {
    for (uint32_t index = 0; index < line->count; index++) {
        if (line->changes[index].change == change) return true;
    }
    return false;
}

static landline_rc join(landline *line, const landline_fact *fact) {
    landline_change change = {.seat = fact->seat, .change = fact->change, .repair = fact->repair, .alone = fact->alone ? 1u : 0u};
    if (change.repair > LANDLINE_REPAIR_FOR_PRODUCTION) return LANDLINE_UNKNOWN_FACT;
    if (line->landing != 0) return LANDLINE_LANDING_OPEN;
    if (change.seat <= line->newest_seat) return LANDLINE_SEAT_USED;
    if (change_waits(line, change.change)) return LANDLINE_CHANGE_WAITS;
    if (line->count == LANDLINE_CHANGES) return LANDLINE_FULL;
    line->newest_seat = change.seat;
    line->newest_place++;
    change.place = line->newest_place;
    landline_put(line, &change, 0, landline_waiting(line));
    return LANDLINE_APPLIED;
}

static landline_rc leave(landline *line, const landline_fact *fact) {
    uint32_t index = landline_find(line, fact->seat);
    if (line->landing != 0) return LANDLINE_LANDING_OPEN;
    if (index == line->count) return LANDLINE_NO_SUCH_SEAT;
    if (index >= landline_waiting(line)) line->held--;
    landline_take(line, index, 1);
    landline_free_held(line);
    return LANDLINE_APPLIED;
}

static landline_rc open_landing(landline *line, const landline_fact *fact) {
    uint32_t depth;
    if (line->landing != 0) return LANDLINE_LANDING_OPEN;
    if (!landline_depth_of(line, fact->digest, &depth) || depth == 0) return LANDLINE_NO_SUCH_STACK;
    line->landing = depth;
    return LANDLINE_APPLIED;
}

static void set_main(landline *line, uint64_t digest) {
    line->main_digest = digest;
    line->landing = 0;
    line->mark_count = 0;
}

static landline_rc match_landing(const landline *line, uint64_t digest) {
    if (line->landing == 0) return LANDLINE_NO_LANDING;
    return landline_digest(line, line->landing) == digest ? LANDLINE_APPLIED : LANDLINE_OTHER_DIGEST;
}

static landline_rc refuse_landing(landline *line, const landline_fact *fact) {
    landline_rc answer = match_landing(line, fact->digest);
    if (answer != LANDLINE_APPLIED) return answer;
    line->landing = 0;
    return LANDLINE_APPLIED;
}

static landline_rc land(landline *line, const landline_fact *fact) {
    landline_rc answer = match_landing(line, fact->digest);
    if (answer != LANDLINE_APPLIED) return answer;
    landline_take(line, 0, line->landing);
    landline_free_held(line);
    set_main(line, fact->digest);
    return LANDLINE_APPLIED;
}

static landline_rc move_main(landline *line, const landline_fact *fact) {
    if (fact->main_number <= line->main_number) return LANDLINE_OLD_MAIN;
    line->main_number = fact->main_number;
    set_main(line, landline_mix(0, fact->main_number));
    return LANDLINE_APPLIED;
}

static uint32_t mark_of(const landline *line, uint32_t check) {
    uint32_t index = 0;
    while (index < line->mark_count && line->marks[index].check != check) index++;
    return index;
}

static landline_rc mark(landline *line, const landline_fact *fact) {
    if (mark_of(line, fact->check) != line->mark_count) return LANDLINE_ALREADY_MARKED;
    if (line->mark_count == LANDLINE_MARKS) return LANDLINE_MARKS_FULL;
    line->marks[line->mark_count] = (landline_mark){fact->check, fact->time_s};
    line->mark_count++;
    return LANDLINE_APPLIED;
}

static landline_rc unmark(landline *line, const landline_fact *fact) {
    uint32_t index = mark_of(line, fact->check);
    if (index == line->mark_count) return LANDLINE_NOT_MARKED;
    line->mark_count--;
    memmove(&line->marks[index], &line->marks[index + 1u], (line->mark_count - index) * sizeof line->marks[0]);
    return LANDLINE_APPLIED;
}

static const fact_rule rules[] = {
    [LANDLINE_JOINED] = join,
    [LANDLINE_LEFT] = leave,
    [LANDLINE_LANDING] = open_landing,
    [LANDLINE_LANDED] = land,
    [LANDLINE_MAIN_MOVED] = move_main,
    [LANDLINE_MAIN_RED] = mark,
    [LANDLINE_MAIN_GREEN] = unmark,
    [LANDLINE_BUILD_STARTED] = landline_start_build,
    [LANDLINE_BUILD_ENDED] = landline_end_build,
    [LANDLINE_RED_CLEARED] = landline_clear_red,
    [LANDLINE_HELD] = landline_hold,
    [LANDLINE_LANDING_REFUSED] = refuse_landing,
    [LANDLINE_PUT_FIRST] = landline_put_first,
};

landline_rc landline_apply(landline *line, const landline_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == LANDLINE_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return LANDLINE_UNKNOWN_FACT;
    return rules[kind](line, fact);
}
