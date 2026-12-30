#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"

uint32_t goodline_mark_index(const goodline *line, uint32_t check) {
    uint32_t index = 0;
    while (index < GOODLINE_MARKS && (line->marks[index].state == GOODLINE_FREE || line->marks[index].check != check)) index++;
    return index;
}

uint32_t goodline_farthest(const goodline *line) {
    uint32_t base = line->built_rank > line->good_rank ? line->built_rank : line->good_rank;
    uint32_t limit = base + GOODLINE_STRIDE;
    if (line->last_built == 0 && line->stands == GOODLINE_NO_GOOD) return line->newest;
    if (line->landed - base <= GOODLINE_STRIDE) return line->newest;
    if (limit < goodline_oldest_rank(line)) limit = goodline_oldest_rank(line);
    return goodline_at(line, limit)->number;
}

static bool lacks_answer(const goodline_landing *row) {
    return row != 0 && row->answer != GOODLINE_BUILT;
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
    const goodline_landing *ahead = fault != 0 ? goodline_at(line, goodline_rank(line, fault) - 1u) : 0;
    if (line->building != 0) return 0;
    if (line->doubted != 0 && lacks_answer(goodline_find(line, line->good))) return line->good;
    if (lacks_answer(ahead) && ahead->number > line->good) return ahead->number;
    return lacks_answer(goodline_find(line, farthest)) ? farthest : 0;
}

goodline_span goodline_span_of(const goodline *line, uint32_t check) {
    uint32_t index = goodline_mark_index(line, check);
    if (index == GOODLINE_MARKS || line->marks[index].state != GOODLINE_ASKED) return (goodline_span){0};
    return line->spans[index];
}

goodline_view goodline_look(const goodline *line, const goodline_limits *limits, uint32_t now_s) {
    goodline_view view = {.good = line->good, .behind = line->landed - line->good_rank, .doubted = line->doubted != 0};
    const goodline_landing *first = goodline_at(line, line->good_rank + 1u);
    bool late = false;
    view.has_good = line->stands != GOODLINE_NO_GOOD;
    if (view.behind == 0) return view;
    if (first == 0) first = goodline_at(line, goodline_oldest_rank(line));
    view.since_s = first->time_s;
    late = now_s >= view.since_s && now_s - view.since_s >= limits->seconds;
    view.only_repairs = late || view.behind >= limits->landings;
    return view;
}
