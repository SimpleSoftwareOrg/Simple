#include <stdint.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

static void enter(goodline *line, const goodline_fact *fact, uint32_t repair) {
    goodline_landing row = {.number = fact->landing, .time_s = fact->time_s, .repair = repair};
    memcpy(row.tree, fact->tree, sizeof row.tree);
    line->landed++;
    line->landings[line->landed % GOODLINE_LANDINGS] = row;
    line->newest = fact->landing;
}

goodline_rc goodline_land(goodline *line, const goodline_fact *fact) {
    if (fact->landing == 0) return GOODLINE_NOT_THE_NEXT;
    if (line->newest != 0 && fact->landing != line->newest + 1u) return GOODLINE_NOT_THE_NEXT;
    enter(line, fact, fact->repair ? 1u : 0u);
    return GOODLINE_APPLIED;
}

goodline_rc goodline_move_latest(goodline *line, const goodline_fact *fact) {
    if (fact->landing <= line->newest) return GOODLINE_OLD_LATEST;
    enter(line, fact, 0);
    return GOODLINE_APPLIED;
}

goodline_rc goodline_move_good(goodline *line, const goodline_fact *fact) {
    uint32_t old_good = line->good;
    if (fact->landing > line->newest) return GOODLINE_ABOVE_LATEST;
    line->stands = GOODLINE_GOOD_BY_HAND;
    line->good = fact->landing;
    line->good_rank = goodline_rank(line, fact->landing);
    memcpy(line->good_tree, fact->tree, sizeof line->good_tree);
    line->doubted = 0;
    goodline_begin_at_good(line, old_good);
    return GOODLINE_APPLIED;
}
