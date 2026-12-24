#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

bool goodline_knows(const goodline *line, uint32_t landing) {
    return landing != 0 && line->landings[landing % GOODLINE_LANDINGS].number == landing;
}

const goodline_landing *goodline_find(const goodline *line, uint32_t landing) {
    return goodline_knows(line, landing) ? &line->landings[landing % GOODLINE_LANDINGS] : 0;
}

uint32_t goodline_mark_index(const goodline *line, uint32_t check) {
    uint32_t index = 0;
    while (index < GOODLINE_MARKS && (line->marks[index].state == GOODLINE_FREE || line->marks[index].check != check)) index++;
    return index;
}

uint32_t goodline_farthest(const goodline *line) {
    uint32_t limit = line->last_built + GOODLINE_STRIDE;
    if (line->last_built == 0 || line->newest - line->last_built <= GOODLINE_STRIDE) return line->newest;
    return goodline_knows(line, limit) ? limit : line->newest - (GOODLINE_LANDINGS - 1u);
}

static bool lacks_answer(const goodline *line, uint32_t landing) {
    return goodline_knows(line, landing) && line->landings[landing % GOODLINE_LANDINGS].answer != GOODLINE_BUILT;
}

static uint32_t first_fault(const goodline *line) {
    uint32_t first = 0;
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) {
        const goodline_mark *mark = &line->marks[index];
        if (mark->state != GOODLINE_MARKED || mark->fault == 0) continue;
        if (first == 0 || mark->fault < first) first = mark->fault;
    }
    return first;
}

uint32_t goodline_next_build(const goodline *line) {
    uint32_t fault = first_fault(line);
    uint32_t farthest = goodline_farthest(line);
    if (line->building != 0) return 0;
    if (line->doubted != 0 && lacks_answer(line, line->good)) return line->good;
    if (fault > line->good + 1u && lacks_answer(line, fault - 1u)) return fault - 1u;
    return lacks_answer(line, farthest) ? farthest : 0;
}

goodline_span goodline_span_of(const goodline *line, uint32_t check) {
    uint32_t index = goodline_mark_index(line, check);
    goodline_span span = {0};
    if (index == GOODLINE_MARKS || line->marks[index].state != GOODLINE_ASKED) return span;
    for (uint32_t landing = line->marks[index].older; landing < line->marks[index].asked; landing++) {
        if (landing == 0) break;
        span.landings[span.count] = landing;
        span.count++;
    }
    span.landings[span.count] = line->marks[index].asked;
    span.count++;
    return span;
}

goodline_view goodline_look(const goodline *line, const goodline_limits *limits, uint32_t now_s) {
    uint32_t start = line->good != 0 ? line->good : line->before;
    goodline_view view = {.good = line->good, .behind = line->newest - start, .doubted = line->doubted != 0};
    uint32_t first = goodline_knows(line, start + 1u) ? start + 1u : line->newest - (GOODLINE_LANDINGS - 1u);
    bool late = false;
    if (view.behind == 0) return view;
    view.since_s = line->landings[first % GOODLINE_LANDINGS].time_s;
    late = now_s >= view.since_s && now_s - view.since_s >= limits->seconds;
    view.only_repairs = late || view.behind >= limits->landings;
    return view;
}
