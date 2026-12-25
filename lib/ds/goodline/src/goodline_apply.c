#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

typedef goodline_rc (*fact_rule)(goodline *line, const goodline_fact *fact);

static goodline_rc start_build(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = goodline_row(line, fact->landing);
    if (line->building != 0) return GOODLINE_BUILD_RUNS;
    if (row == 0) return GOODLINE_NO_SUCH_LANDING;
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

static goodline_rc doubt_forgotten_good(goodline *line, uint32_t landing) {
    const goodline_landing *oldest = goodline_at(line, goodline_oldest_rank(line));
    bool is_forgotten = line->landed > GOODLINE_LANDINGS && landing < oldest->number;
    if (landing == 0 || landing != line->good || !is_forgotten) return GOODLINE_NO_SUCH_LANDING;
    if (line->doubted != 0) return GOODLINE_NO_ANSWER;
    doubt(line);
    return GOODLINE_APPLIED;
}

static goodline_rc withdraw(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = goodline_row(line, fact->landing);
    if (row == 0) return doubt_forgotten_good(line, fact->landing);
    if (row->answer != GOODLINE_BUILT) return GOODLINE_NO_ANSWER;
    row->answer = GOODLINE_ANSWER_GONE;
    row->red_marks = 0;
    row->held = 0;
    row->unnamed = 0;
    memset(row->named, 0, sizeof row->named);
    if (row->number == line->good && goodline_same_tree(row->tree, line->good_tree)) doubt(line);
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) goodline_lose_green(line, index, fact->landing);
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
    line->stands = GOODLINE_GOOD_BY_BUILD;
    line->good = best;
    line->good_rank = goodline_rank(line, best);
    memcpy(line->good_tree, goodline_at(line, line->good_rank)->tree, sizeof line->good_tree);
}

static const fact_rule rules[] = {
    [GOODLINE_LANDED] = goodline_land,
    [GOODLINE_BUILD_STARTED] = start_build,
    [GOODLINE_BUILD_ENDED] = goodline_end_build,
    [GOODLINE_BUILD_LOST] = lose_build,
    [GOODLINE_CHECK_MARKED] = goodline_mark_check,
    [GOODLINE_MARK_GONE] = goodline_end_mark,
    [GOODLINE_RED_CLEARED] = goodline_clear_red,
    [GOODLINE_WITHDRAWN] = withdraw,
    [GOODLINE_LATEST_MOVED] = goodline_move_latest,
    [GOODLINE_GOOD_MOVED] = goodline_move_good,
};

goodline_rc goodline_apply(goodline *line, const goodline_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == GOODLINE_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return GOODLINE_UNKNOWN_FACT;
    return rules[kind](line, fact);
}
