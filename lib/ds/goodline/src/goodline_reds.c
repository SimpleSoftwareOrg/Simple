#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static void question_red(goodline *line, uint32_t index, uint32_t landing) {
    const goodline_mark *mark = &line->marks[index];
    if (landing < mark->older) return;
    if (!goodline_good_passed(line, index, landing)) goodline_ask(line, index, landing);
    else goodline_green_again(line, index, mark->green == landing ? 0 : mark->green, line->good);
}

static void enter_known(goodline *line, goodline_landing *row, const goodline_red *red) {
    uint32_t index = goodline_mark_index(line, red->check);
    const goodline_mark *mark = &line->marks[index];
    if (red->owed) goodline_hold(line, row, red->check);
    if (index == GOODLINE_MARKS || (red->owed && mark->state == GOODLINE_GREEN_AGAIN)) return;
    row->red_marks |= 1u << index;
    if (mark->state == GOODLINE_GREEN_AGAIN) question_red(line, index, row->number);
    else if (mark->state == GOODLINE_ASKED && row->number < mark->asked) goodline_lose_green(line, index, row->number);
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
    if (goodline_good_passed(line, index, larger(newest, row->number))) newest = line->good;
    else if (newest <= row->number) {
        goodline_ask(line, index, row->number);
        return;
    }
    goodline_green_again(line, index, 0, newest);
}

goodline_rc goodline_end_build(goodline *line, const goodline_fact *fact) {
    goodline_landing *row = goodline_row(line, fact->landing);
    if (line->building == 0 || line->building != fact->landing) return GOODLINE_NOT_BUILDING;
    if (row == 0) return GOODLINE_NO_SUCH_LANDING;
    line->building = 0;
    row->answer = GOODLINE_BUILT;
    line->last_built = larger(line->last_built, fact->landing);
    line->built_rank = larger(line->built_rank, goodline_rank(line, fact->landing));
    for (uint32_t index = 0; index < fact->red_count; index++) enter_known(line, row, &fact->reds[index]);
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) enter_green(line, row, index);
    for (uint32_t index = 0; index < fact->red_count; index++) enter_new(line, row, &fact->reds[index]);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}

static uint32_t step_of(const goodline_span *span, uint32_t landing) {
    uint32_t step = 0;
    while (step < span->count && span->landings[step] != landing) step++;
    return step;
}

goodline_rc goodline_mark_check(goodline *line, const goodline_fact *fact) {
    uint32_t index = goodline_mark_index(line, fact->check);
    goodline_mark *mark = &line->marks[index];
    uint32_t step = 0;
    if (index == GOODLINE_MARKS || mark->state != GOODLINE_ASKED) return GOODLINE_NOT_ASKED;
    if (fact->landing != 0) step = step_of(&line->spans[index], fact->landing);
    if (step == line->spans[index].count) return GOODLINE_OUTSIDE_SPAN;
    mark->state = GOODLINE_MARKED;
    mark->fault = step == 0 ? 0 : fact->landing;
    return GOODLINE_APPLIED;
}

goodline_rc goodline_end_mark(goodline *line, const goodline_fact *fact) {
    uint32_t index = goodline_mark_index(line, fact->check);
    goodline_mark *mark = &line->marks[index];
    goodline_landing *row = goodline_row(line, fact->landing);
    uint32_t red = 0;
    bool same_tree_may = false;
    if (index == GOODLINE_MARKS || mark->state != GOODLINE_MARKED) return GOODLINE_NOT_MARKED;
    if (row == 0) return GOODLINE_NO_SUCH_LANDING;
    red = larger(mark->asked, goodline_newest_red(line, index));
    same_tree_may = mark->fault == 0 || mark->unsteady != 0;
    if (fact->landing < red || (fact->landing == red && !same_tree_may)) return GOODLINE_OLD_GREEN;
    row->red_marks &= ~(1u << index);
    goodline_green_again(line, index, fact->landing, fact->landing);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}

static goodline_rc mark_unsteady(goodline *line, const goodline_fact *fact, uint32_t index) {
    goodline_mark *mark = &line->marks[index];
    uint32_t step = step_of(&line->spans[index], fact->since);
    if (mark->state != GOODLINE_ASKED) return GOODLINE_NOT_ASKED;
    if (step == 0 || step == line->spans[index].count) return GOODLINE_OUTSIDE_SPAN;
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
    goodline_landing *row = goodline_row(line, fact->landing);
    const goodline_mark *mark = &line->marks[index];
    if (index == GOODLINE_MARKS || row == 0) return GOODLINE_NOT_RED;
    if ((row->red_marks >> index & 1u) == 0) return GOODLINE_NOT_RED;
    if (!fact->green_alone) return GOODLINE_NOT_GREEN_ALONE;
    if (fact->since != 0) return mark_unsteady(line, fact, index);
    if (mark->state == GOODLINE_MARKED && fact->landing >= mark->fault) return GOODLINE_MARKED_ALREADY;
    row->red_marks &= ~(1u << index);
    answer_question(line, index, fact->landing);
    goodline_settle(line);
    return GOODLINE_APPLIED;
}
