#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

uint32_t goodline_newest_red(const goodline *line, uint32_t index) {
    uint32_t newest = 0;
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        if ((line->landings[place].red_marks >> index & 1u) != 0) newest = larger(newest, line->landings[place].number);
    }
    return newest;
}

uint32_t goodline_newest_built(const goodline *line) {
    uint32_t newest = 0;
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        if (line->landings[place].answer == GOODLINE_BUILT) newest = larger(newest, line->landings[place].number);
    }
    return newest;
}

static uint32_t next_red(const goodline *line, uint32_t index, uint32_t landing) {
    uint32_t next = 0;
    uint32_t name = goodline_place_of(line, line->marks[index].check);
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        const goodline_landing *row = &line->landings[place];
        if ((row->red_marks >> index & 1u) == 0 || row->number <= landing || goodline_has_name(row, name)) continue;
        if (next == 0 || row->number < next) next = row->number;
    }
    return next;
}

static bool is_green(const goodline_landing *row, uint32_t index, uint32_t name) {
    if (row->answer != GOODLINE_BUILT || row->unnamed != 0) return false;
    return (row->red_marks >> index & 1u) == 0 && !goodline_has_name(row, name);
}

static uint32_t last_green(const goodline *line, uint32_t index, uint32_t limit) {
    uint32_t found = line->marks[index].green;
    uint32_t name = goodline_place_of(line, line->marks[index].check);
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        const goodline_landing *row = &line->landings[place];
        if (row->number < limit && is_green(row, index, name)) found = larger(found, row->number);
    }
    return found;
}

static bool was_built_before(const goodline *line, uint32_t landing) {
    if (line->stands != GOODLINE_NO_GOOD) return true;
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        const goodline_landing *row = &line->landings[place];
        if (row->answer != GOODLINE_NOT_BUILT && row->number < landing) return true;
    }
    return false;
}

static bool good_counts(const goodline *line, uint32_t index) {
    const goodline_landing *row = goodline_find(line, line->good);
    if (line->stands != GOODLINE_GOOD_BY_HAND || line->doubted != 0) return false;
    if (row == 0 || row->answer != GOODLINE_BUILT || !goodline_same_tree(row->tree, line->good_tree)) return true;
    return is_green(row, index, goodline_place_of(line, line->marks[index].check));
}

bool goodline_good_passed(const goodline *line, uint32_t index, uint32_t landing) {
    return line->good >= landing && good_counts(line, index);
}

static void begin_steps(goodline *line, uint32_t index, uint32_t older, const uint8_t *tree) {
    goodline_span *span = &line->spans[index];
    line->marks[index].older = older;
    *span = (goodline_span){.count = 1, .landings = {older}};
    memcpy(span->older_tree, tree, sizeof span->older_tree);
}

static void add_step(goodline_span *span, uint32_t landing) {
    span->landings[span->count] = landing;
    span->count++;
}

static bool add_steps(goodline *line, uint32_t index, uint32_t rank) {
    uint32_t last = goodline_rank(line, line->marks[index].asked);
    if (last - rank > GOODLINE_STRIDE || (rank < last && goodline_at(line, rank + 1u) == 0)) return false;
    for (uint32_t next = rank + 1u; next <= last; next++) add_step(&line->spans[index], goodline_at(line, next)->number);
    return true;
}

static bool begin_at_landing(goodline *line, uint32_t index, uint32_t rank) {
    const goodline_landing *row = goodline_at(line, rank);
    if (row == 0) return false;
    begin_steps(line, index, row->number, row->tree);
    return add_steps(line, index, rank);
}

static uint32_t farthest_rank(const goodline *line, uint32_t asked) {
    uint32_t last = goodline_rank(line, asked);
    uint32_t rank = last > GOODLINE_STRIDE ? last - GOODLINE_STRIDE : 1u;
    return was_built_before(line, asked) ? larger(rank, goodline_oldest_rank(line)) : last;
}

void goodline_forget(goodline *line, uint32_t index) {
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        goodline_landing *row = &line->landings[place];
        if ((row->red_marks >> index & 1u) == 0) continue;
        row->red_marks &= ~(1u << index);
        goodline_hold(line, row, line->marks[index].check);
    }
    memset(&line->marks[index], 0, sizeof line->marks[index]);
    memset(&line->spans[index], 0, sizeof line->spans[index]);
}

void goodline_ask(goodline *line, uint32_t index, uint32_t asked) {
    goodline_mark *mark = &line->marks[index];
    uint32_t green = last_green(line, index, asked);
    bool from_good = green <= line->good && line->good < asked && good_counts(line, index);
    *mark = (goodline_mark){.state = GOODLINE_ASKED, .check = mark->check, .green = mark->green, .asked = asked};
    if (from_good) {
        begin_steps(line, index, line->good, line->good_tree);
        if (add_steps(line, index, line->good_rank)) return;
    }
    if (begin_at_landing(line, index, goodline_rank(line, green))) return;
    if (!begin_at_landing(line, index, farthest_rank(line, asked))) goodline_forget(line, index);
}

void goodline_green_again(goodline *line, uint32_t index, uint32_t green, uint32_t from) {
    goodline_mark *mark = &line->marks[index];
    *mark = (goodline_mark){.state = GOODLINE_GREEN_AGAIN, .check = mark->check, .green = green, .older = from, .asked = from};
    memset(&line->spans[index], 0, sizeof line->spans[index]);
}

static bool is_red_on(const goodline *line, uint32_t index, uint32_t landing) {
    const goodline_landing *row = goodline_find(line, landing);
    return row != 0 && (row->red_marks >> index & 1u) != 0;
}

static uint32_t last_green_of_all(goodline *line, uint32_t index) {
    if (is_red_on(line, index, line->marks[index].green)) line->marks[index].green = 0;
    return last_green(line, index, UINT32_MAX);
}

void goodline_ask_again(goodline *line, uint32_t index) {
    uint32_t green = last_green_of_all(line, index);
    uint32_t from = goodline_good_passed(line, index, green) ? line->good : green;
    uint32_t red = next_red(line, index, from);
    if (red != 0) goodline_ask(line, index, red);
    else if (goodline_newest_red(line, index) != 0) goodline_green_again(line, index, green, from);
    else goodline_forget(line, index);
}

static bool begins_at(const goodline *line, uint32_t index, uint32_t landing) {
    if (line->marks[index].older != landing) return false;
    if (line->marks[index].state != GOODLINE_ASKED) return true;
    return goodline_same_tree(goodline_find(line, landing)->tree, line->spans[index].older_tree);
}

void goodline_lose_green(goodline *line, uint32_t index, uint32_t landing) {
    goodline_mark *mark = &line->marks[index];
    if (mark->state != GOODLINE_ASKED && mark->state != GOODLINE_GREEN_AGAIN) return;
    if (mark->green == landing) mark->green = 0;
    if (mark->asked == landing || begins_at(line, index, landing)) goodline_ask_again(line, index);
}

static void cut_steps(goodline *line, uint32_t index) {
    goodline_span span = line->spans[index];
    begin_steps(line, index, line->good, line->good_tree);
    for (uint32_t step = 0; step < span.count; step++) {
        if (span.landings[step] > line->good) add_step(&line->spans[index], span.landings[step]);
    }
}

static void begin_question_at_good(goodline *line, uint32_t index) {
    const goodline_mark *mark = &line->marks[index];
    bool has_older = line->spans[index].count > 1;
    if (has_older && mark->older > line->good) return;
    if (has_older && last_green(line, index, mark->asked) <= line->good) cut_steps(line, index);
    else if (goodline_find(line, mark->asked) != 0) goodline_ask(line, index, mark->asked);
}

static bool ended_at(const goodline_mark *mark, uint32_t good) {
    return mark->state == GOODLINE_GREEN_AGAIN && mark->older == good && mark->green < good;
}

void goodline_begin_at_good(goodline *line, uint32_t old_good) {
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        const goodline_mark *mark = &line->marks[index];
        if (ended_at(mark, old_good)) goodline_ask_again(line, index);
        if (mark->state != GOODLINE_ASKED || !good_counts(line, index)) continue;
        if (mark->asked <= line->good) goodline_ask_again(line, index);
        else begin_question_at_good(line, index);
    }
}
