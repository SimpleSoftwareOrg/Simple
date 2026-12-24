#include <string.h>

#include "lib/ds/designpath/src/designpath_internal.h"

typedef enum move { MOVE_NOWHERE = 0, MOVE_OUT, MOVE_ACROSS, MOVE_DOWN } move;

typedef struct route {
    move kind;
    uint32_t part;
    uint32_t from;
} route;

typedef struct hand {
    const designfit_tree *tree;
    designpath_room *room;
    designpath_gift gift;
    uint32_t queued;
    bool ended;
} hand;

static bool comes_before(const designpath_step *left, const designpath_step *right) {
    if (left->event != right->event) return left->event < right->event;
    if (left->end != right->end) return left->end < right->end;
    return left->receiver == right->receiver ? left->giver < right->giver : left->receiver < right->receiver;
}

static void add_step(hand *way, designpath_end end, uint32_t part) {
    designpath_room *room = way->room;
    const designfit_part *parts = way->tree->parts;
    uint32_t receiver = part == DESIGNFIT_NONE ? DESIGNFIT_NONE : parts[part].name;
    uint32_t giver = way->gift.giver == DESIGNFIT_NONE ? DESIGNFIT_NONE : parts[way->gift.giver].name;
    designpath_step step = {.event = way->gift.event, .end = end, .receiver = receiver, .giver = giver, .part = part, .from = way->gift.stop};
    uint32_t first = room->stops[way->gift.stop].first_step;
    uint32_t place = room->step_count;
    way->ended = true;
    while (place > first && comes_before(&step, &room->steps[place - 1u])) place--;
    if (place > first && !comes_before(&room->steps[place - 1u], &step)) return;
    room->full = room->step_count == DESIGNPATH_STEPS;
    if (room->full) return;
    memmove(&room->steps[place + 1u], &room->steps[place], (room->step_count - place) * sizeof step);
    room->steps[place] = step;
    room->step_count++;
}

static bool leads(const designfit_tree *tree, const designfit_line *line, route next) {
    if (next.kind == MOVE_OUT) return line->part == next.part && line->way != DESIGNFIT_IN;
    if (next.kind == MOVE_NOWHERE || line->way != DESIGNFIT_IN || line->partner != next.from) return false;
    return next.kind == MOVE_ACROSS ? line->part == next.part : tree->parts[line->part].parent == next.part;
}

static bool queue_lines(hand *way, route next) {
    bool found = false;
    for (uint32_t place = 0; place < way->tree->line_count; place++) {
        const designfit_line *line = &way->tree->lines[place];
        if (line->event != way->gift.event || !leads(way->tree, line, next)) continue;
        found = true;
        if (way->room->seen[place]) continue;
        way->room->seen[place] = true;
        way->room->queue[way->queued] = place;
        way->queued++;
    }
    return found;
}

static route route_of(const designfit_tree *tree, const designfit_line *line) {
    uint32_t parent = tree->parts[line->part].parent;
    if (line->way == DESIGNFIT_IN) return (route){MOVE_DOWN, line->part, line->part};
    if (line->partner == parent) return (route){MOVE_OUT, parent, line->part};
    bool brother = line->partner != DESIGNFIT_NONE && tree->parts[line->partner].parent == parent;
    return (route){brother ? MOVE_ACROSS : MOVE_NOWHERE, line->partner, line->part};
}

static bool stays(const designfit_tree *tree, const designfit_line *line) {
    if (line->way == DESIGNFIT_RECORDED) return true;
    return line->way == DESIGNFIT_OUT && line->partner == DESIGNFIT_NONE && tree->parts[line->part].parent == DESIGNFIT_NONE;
}

static void follow_line(hand *way, const designfit_line *line) {
    if (stays(way->tree, line)) {
        add_step(way, DESIGNPATH_KEPT, DESIGNFIT_NONE);
    } else if (line->way == DESIGNFIT_IN && designpath_is_module(way->tree, line->part)) {
        add_step(way, DESIGNPATH_TAKEN, line->part);
    } else {
        route next = route_of(way->tree, line);
        if (!queue_lines(way, next)) add_step(way, DESIGNPATH_LOST, next.part);
    }
}

void designpath_hand_over(const designfit_tree *tree, designpath_gift gift, designpath_room *room) {
    hand way = {.tree = tree, .room = room, .gift = gift};
    route first = {gift.giver == DESIGNFIT_NONE ? MOVE_DOWN : MOVE_OUT, gift.giver, gift.giver};
    memset(room->seen, 0, sizeof room->seen);
    queue_lines(&way, first);
    for (uint32_t next = 0; next < way.queued && !room->full; next++) follow_line(&way, &tree->lines[room->queue[next]]);
    if (!way.ended && (gift.stop > 0 || way.queued > 0)) add_step(&way, DESIGNPATH_LOST, DESIGNFIT_NONE);
}
