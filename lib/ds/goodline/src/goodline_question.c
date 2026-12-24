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
    if (line->good != 0) return true;
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        const goodline_landing *row = &line->landings[place];
        if (row->answer != GOODLINE_NOT_BUILT && row->number < landing) return true;
    }
    return false;
}

static uint32_t farthest_step(const goodline *line, uint32_t asked) {
    uint32_t step = asked > GOODLINE_STRIDE ? asked - GOODLINE_STRIDE : 1u;
    while (step < asked && !goodline_knows(line, step)) step++;
    return step < asked ? step : 0;
}

static uint32_t first_step(const goodline *line, uint32_t index, uint32_t asked) {
    uint32_t green = last_green(line, index, asked);
    if (green != 0 && asked - green <= GOODLINE_STRIDE) return green;
    return was_built_before(line, asked) ? farthest_step(line, asked) : 0;
}

void goodline_forget(goodline *line, uint32_t index) {
    for (uint32_t place = 0; place < GOODLINE_LANDINGS; place++) {
        goodline_landing *row = &line->landings[place];
        if ((row->red_marks >> index & 1u) == 0) continue;
        row->red_marks &= ~(1u << index);
        goodline_hold(line, row, line->marks[index].check);
    }
    memset(&line->marks[index], 0, sizeof line->marks[index]);
}

void goodline_ask(goodline *line, uint32_t index, uint32_t asked) {
    goodline_mark *mark = &line->marks[index];
    uint32_t older = first_step(line, index, asked);
    *mark = (goodline_mark){.state = GOODLINE_ASKED, .check = mark->check, .green = mark->green, .older = older, .asked = asked};
}

void goodline_green_again(goodline_mark *mark, uint32_t landing) {
    *mark = (goodline_mark){
        .state = GOODLINE_GREEN_AGAIN, .check = mark->check, .green = landing, .older = landing, .asked = landing};
}

void goodline_ask_again(goodline *line, uint32_t index) {
    uint32_t green = last_green(line, index, UINT32_MAX);
    uint32_t red = next_red(line, index, green);
    if (red != 0) goodline_ask(line, index, red);
    else if (goodline_newest_red(line, index) != 0) goodline_green_again(&line->marks[index], green);
    else goodline_forget(line, index);
}

void goodline_lose_green(goodline *line, uint32_t index, uint32_t landing) {
    goodline_mark *mark = &line->marks[index];
    if (mark->state != GOODLINE_ASKED && mark->state != GOODLINE_GREEN_AGAIN) return;
    if (mark->green == landing) mark->green = 0;
    if (mark->asked == landing || mark->older == landing) goodline_ask_again(line, index);
}
