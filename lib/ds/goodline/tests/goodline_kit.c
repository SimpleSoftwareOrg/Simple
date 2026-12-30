#include "lib/ds/goodline/tests/goodline_kit.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

goodline_rc goodline_kit_land(goodline *line, uint32_t landing, uint32_t time_s) {
    goodline_fact fact = {.kind = GOODLINE_LANDED, .landing = landing, .time_s = time_s};
    memcpy(fact.tree, &landing, sizeof landing);
    return goodline_apply(line, &fact);
}

void goodline_kit_land_to(goodline *line, uint32_t landing) {
    while (line->newest < landing) {
        if (goodline_kit_land(line, line->newest + 1u, GOODLINE_KIT_TIME + line->newest) != GOODLINE_APPLIED) abort();
    }
}

goodline_rc goodline_kit_start(goodline *line, uint32_t landing) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_BUILD_STARTED, .landing = landing});
}

goodline_rc goodline_kit_end(goodline *line, uint32_t landing, const goodline_red *reds, uint32_t count) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_BUILD_ENDED, .landing = landing, .reds = reds, .red_count = count});
}

goodline_rc goodline_kit_lost(goodline *line, uint32_t landing) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_BUILD_LOST, .landing = landing});
}

static goodline_rc build(goodline *line, uint32_t landing, const goodline_red *reds, uint32_t count) {
    goodline_rc answer = goodline_kit_start(line, landing);
    return answer == GOODLINE_APPLIED ? goodline_kit_end(line, landing, reds, count) : answer;
}

goodline_rc goodline_kit_green(goodline *line, uint32_t landing) {
    return build(line, landing, 0, 0);
}

goodline_rc goodline_kit_red(goodline *line, uint32_t landing, uint32_t check) {
    return build(line, landing, &(goodline_red){.check = check}, 1);
}

goodline_rc goodline_kit_owed(goodline *line, uint32_t landing, uint32_t check) {
    return build(line, landing, &(goodline_red){.check = check, .owed = true}, 1);
}

goodline_rc goodline_kit_mark(goodline *line, uint32_t check, uint32_t landing) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_CHECK_MARKED, .check = check, .landing = landing});
}

goodline_rc goodline_kit_gone(goodline *line, uint32_t check, uint32_t landing) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_MARK_GONE, .check = check, .landing = landing});
}

goodline_rc goodline_kit_since(goodline *line, uint32_t check, uint32_t landing, uint32_t since) {
    goodline_fact fact = {.kind = GOODLINE_RED_CLEARED, .check = check, .landing = landing, .since = since, .green_alone = true};
    return goodline_apply(line, &fact);
}

goodline_rc goodline_kit_clear(goodline *line, uint32_t check, uint32_t landing) {
    return goodline_kit_since(line, check, landing, 0);
}

goodline_rc goodline_kit_withdraw(goodline *line, uint32_t landing) {
    return goodline_apply(line, &(goodline_fact){.kind = GOODLINE_WITHDRAWN, .landing = landing});
}

goodline_rc goodline_kit_outside(goodline *line, uint32_t number) {
    goodline_fact fact = {.kind = GOODLINE_LATEST_MOVED, .landing = number, .time_s = GOODLINE_KIT_TIME + line->newest, .repair = true};
    memcpy(fact.tree, &number, sizeof number);
    return goodline_apply(line, &fact);
}

goodline_rc goodline_kit_good(goodline *line, uint32_t number, uint8_t sign) {
    goodline_fact fact = {.kind = GOODLINE_GOOD_MOVED, .landing = number, .tree = {[GOODLINE_TREE_BYTES - 1] = sign}};
    memcpy(fact.tree, &number, sizeof number);
    return goodline_apply(line, &fact);
}

goodline_mark goodline_kit_of(const goodline *line, uint32_t check) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        if (line->marks[index].state != GOODLINE_FREE && line->marks[index].check == check) return line->marks[index];
    }
    return (goodline_mark){0};
}
