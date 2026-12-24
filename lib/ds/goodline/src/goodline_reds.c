#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static void enter_known(goodline *line, goodline_landing *row, const goodline_red *red) {
    uint32_t index = goodline_mark_index(line, red->check);
    goodline_mark *mark = &line->marks[index];
    if (red->owed) goodline_hold(line, row, red->check);
    if (index == GOODLINE_MARKS || (red->owed && mark->state == GOODLINE_GREEN_AGAIN)) return;
    row->red_marks |= 1u << index;
    if (mark->state == GOODLINE_GREEN_AGAIN && row->number >= mark->older) {
        goodline_ask(line, index, row->number);
    } else if (mark->state == GOODLINE_ASKED && row->number < mark->asked) {
        goodline_lose_green(line, index, row->number);
    }
}

static void enter_green(goodline *line, goodline_landing *row, uint32_t index) {
    const goodline_mark *mark = &line->marks[index];
    if (mark->state == GOODLINE_FREE || (row->red_marks >> index & 1u) != 0) return;
    if (mark->unsteady != 0) {
        if (row->number >= mark->fault) row->red_marks |= 1u << index;
        return;
    }
    if (mark->green != row->number && goodline_has_name(row, goodline_place_of(line, mark->check))) return;
    if (row->number >= mark->asked && row->number >= goodline_newest_red(line, index)) goodline_forget(line, index);
}

static void enter_new(goodline *line, goodline_landing *row, const goodline_red *red) {
    uint32_t index = 0;
    uint32_t newest = goodline_newest_built(line);
    if (red->owed || goodline_mark_index(line, red->check) != GOODLINE_MARKS) return;
    while (index < GOODLINE_MARKS && line->marks[index].state != GOODLINE_FREE) index++;
    if (index == GOODLINE_MARKS) {
        goodline_hold(line, row, red->check);
        return;
    }
    line->marks[index].check = red->check;
    row->red_marks |= 1u << index;
    if (newest <= row->number) {
        goodline_ask(line, index, row->number);
        return;
    }
    goodline_green_again(&line->marks[index], newest);
    line->marks[index].green = 0;
}

goodline_rc goodline_end_build(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = &line->landings[fact->landing % GOODLINE_LANDINGS];
    if (line->building == 0 || line->building != fact->landing) return GOODLINE_NOT_BUILDING;
    if (!goodline_knows(line, fact->landing)) return GOODLINE_NO_SUCH_LANDING;
    line->building = 0;
    row->answer = GOODLINE_BUILT;
    line->last_built = larger(line->last_built, fact->landing);
    for (uint32_t index = 0; index < fact->red_count; index++) enter_known(line, row, &fact->reds[index]);
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) enter_green(line, row, index);
    for (uint32_t index = 0; index < fact->red_count; index++) enter_new(line, row, &fact->reds[index]);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}

goodline_rc goodline_mark_check(goodline *line, const goodline_fact *fact) {
    uint32_t index = goodline_mark_index(line, fact->check);
    goodline_mark *mark = &line->marks[index];
    uint32_t first = 0;
    uint32_t landing = fact->landing;
    if (index == GOODLINE_MARKS || mark->state != GOODLINE_ASKED) return GOODLINE_NOT_ASKED;
    first = mark->older != 0 ? mark->older : mark->asked;
    if (landing == 0) landing = first;
    if (landing < first || landing > mark->asked) return GOODLINE_OUTSIDE_SPAN;
    mark->state = GOODLINE_MARKED;
    mark->fault = landing == first ? 0 : landing;
    return GOODLINE_APPLIED;
}

goodline_rc goodline_end_mark(goodline *line, const goodline_fact *fact) {
    uint32_t index = goodline_mark_index(line, fact->check);
    goodline_mark *mark = &line->marks[index];
    uint32_t red = 0;
    bool same_tree_may = false;
    if (index == GOODLINE_MARKS || mark->state != GOODLINE_MARKED) return GOODLINE_NOT_MARKED;
    if (!goodline_knows(line, fact->landing)) return GOODLINE_NO_SUCH_LANDING;
    red = larger(mark->asked, goodline_newest_red(line, index));
    same_tree_may = mark->fault == 0 || mark->unsteady != 0;
    if (fact->landing < red || (fact->landing == red && !same_tree_may)) return GOODLINE_OLD_GREEN;
    line->landings[fact->landing % GOODLINE_LANDINGS].red_marks &= ~(1u << index);
    goodline_green_again(mark, fact->landing);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}

static goodline_rc mark_unsteady(goodline *line, const goodline_fact *fact, uint32_t index) {
    goodline_mark *mark = &line->marks[index];
    if (mark->state != GOODLINE_ASKED) return GOODLINE_NOT_ASKED;
    if (mark->older == 0 || fact->since <= mark->older || fact->since > mark->asked) return GOODLINE_OUTSIDE_SPAN;
    mark->state = GOODLINE_MARKED;
    mark->fault = fact->since;
    mark->unsteady = 1;
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        goodline_landing *row = &line->landings[place];
        if (row->answer == GOODLINE_BUILT && row->number >= fact->since) row->red_marks |= 1u << index;
    }
    return GOODLINE_APPLIED;
}

static void answer_question(goodline *line, uint32_t index, uint32_t landing) {
    const goodline_mark *mark = &line->marks[index];
    if (mark->state == GOODLINE_ASKED && mark->asked == landing) goodline_ask_again(line, index);
}

goodline_rc goodline_clear_red(goodline *line, const goodline_fact *fact) {
    uint32_t index = goodline_mark_index(line, fact->check);
    goodline_landing *row = &line->landings[fact->landing % GOODLINE_LANDINGS];
    const goodline_mark *mark = &line->marks[index];
    if (index == GOODLINE_MARKS || !goodline_knows(line, fact->landing)) return GOODLINE_NOT_RED;
    if ((row->red_marks >> index & 1u) == 0) return GOODLINE_NOT_RED;
    if (!fact->green_alone) return GOODLINE_NOT_GREEN_ALONE;
    if (fact->since != 0) return mark_unsteady(line, fact, index);
    if (mark->state == GOODLINE_MARKED && fact->landing >= mark->fault) return GOODLINE_MARKED_ALREADY;
    row->red_marks &= ~(1u << index);
    answer_question(line, index, fact->landing);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}
