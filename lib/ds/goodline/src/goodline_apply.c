#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

typedef goodline_rc (*fact_rule)(goodline *line, const goodline_fact *fact);

static goodline_rc land(goodline *line, const goodline_fact *fact) {
    goodline_landing row = {.number = fact->landing, .time_s = fact->time_s, .repair = fact->repair ? 1u : 0u};
    if (fact->landing == 0) return GOODLINE_NOT_THE_NEXT;
    if (line->newest != 0 && fact->landing != line->newest + 1u) return GOODLINE_NOT_THE_NEXT;
    if (line->newest == 0) line->before = fact->landing - 1u;
    memcpy(row.tree, fact->tree, sizeof row.tree);
    line->landings[fact->landing % GOODLINE_LANDINGS] = row;
    line->newest = fact->landing;
    return GOODLINE_APPLIED;
}

static goodline_rc start_build(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = &line->landings[fact->landing % GOODLINE_LANDINGS];
    if (line->building != 0) return GOODLINE_BUILD_RUNS;
    if (!goodline_knows(line, fact->landing)) return GOODLINE_NO_SUCH_LANDING;
    if (row->answer == GOODLINE_BUILT) return GOODLINE_BUILT_ALREADY;
    if (fact->landing > goodline_farthest(line)) return GOODLINE_TOO_FAR;
    row->fresh = 1;
    line->building = fact->landing;
    return GOODLINE_APPLIED;
}

static goodline_rc lose_build(goodline *line, const goodline_fact *fact) {
    if (line->building == 0 || line->building != fact->landing) return GOODLINE_NOT_BUILDING;
    line->building = 0;
    return GOODLINE_APPLIED;
}

static void doubt(goodline *line) {
    line->doubted = 1;
    for (uint32_t index = 0; index < GOODLINE_LANDINGS; index++) line->landings[index].fresh = 0;
}

static goodline_rc withdraw(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = &line->landings[fact->landing % GOODLINE_LANDINGS];
    bool is_good = fact->landing != 0 && fact->landing == line->good;
    if (goodline_knows(line, fact->landing)) {
        if (row->answer != GOODLINE_BUILT) return GOODLINE_NO_ANSWER;
        row->answer = GOODLINE_ANSWER_GONE;
        row->red_marks = 0;
        row->held = 0;
        row->unnamed = 0;
        memset(row->named, 0, sizeof row->named);
        for (uint32_t index = 0; index < GOODLINE_MARKS; index++) goodline_lose_green(line, index, fact->landing);
    } else {
        if (!is_good) return GOODLINE_NO_SUCH_LANDING;
        if (line->doubted != 0) return GOODLINE_NO_ANSWER;
    }
    if (is_good) doubt(line);
    return GOODLINE_APPLIED;
}

static bool is_green_in_whole(const goodline_landing *row) {
    return row->answer == GOODLINE_BUILT && row->red_marks == 0 && row->held == 0;
}

void goodline_settle(goodline *line) {
    uint32_t best = line->good;
    for (uint32_t index = 0; index < GOODLINE_LANDINGS; index++) {
        const goodline_landing *row = &line->landings[index];
        if (row->number < line->good || !is_green_in_whole(row)) continue;
        if (row->fresh != 0) line->doubted = 0;
        if (row->number > best) best = row->number;
    }
    if (line->doubted != 0 || best == line->good) return;
    line->good = best;
    memcpy(line->good_tree, line->landings[best % GOODLINE_LANDINGS].tree, sizeof line->good_tree);
}

static const fact_rule rules[] = {
    [GOODLINE_LANDED] = land,
    [GOODLINE_BUILD_STARTED] = start_build,
    [GOODLINE_BUILD_ENDED] = goodline_end_build,
    [GOODLINE_BUILD_LOST] = lose_build,
    [GOODLINE_CHECK_MARKED] = goodline_mark_check,
    [GOODLINE_MARK_GONE] = goodline_end_mark,
    [GOODLINE_RED_CLEARED] = goodline_clear_red,
    [GOODLINE_WITHDRAWN] = withdraw,
};

goodline_rc goodline_apply(goodline *line, const goodline_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == GOODLINE_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return GOODLINE_UNKNOWN_FACT;
    return rules[kind](line, fact);
}
