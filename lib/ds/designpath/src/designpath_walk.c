#include <string.h>

#include "lib/ds/designpath/src/designpath_internal.h"

static bool knows_event(const designfit_tree *tree, uint32_t event) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        if (tree->lines[place].event == event) return true;
    }
    for (uint32_t place = 0; place < tree->give_count; place++) {
        if (tree->gives[place].event == event && designpath_is_module(tree, tree->gives[place].part)) return true;
    }
    return false;
}

static bool may_have_field(const designpath_design *design, designpath_field wanted) {
    bool said = false;
    for (uint32_t place = 0; place < design->field_count; place++) {
        if (design->fields[place].event != wanted.event) continue;
        if (design->fields[place].field == wanted.field) return true;
        said = true;
    }
    return !said;
}

static void add_unknown(designpath_unknowns *unknown, designpath_field field) {
    if (unknown->count < DESIGNPATH_NAMED) unknown->named[unknown->count] = field;
    unknown->count++;
}

static void find_unknown(const designpath_design *design, const designpath_event *event, designpath_unknowns *unknown) {
    if (!knows_event(design->tree, event->event)) {
        add_unknown(unknown, (designpath_field){event->event, DESIGNFIT_NONE});
        return;
    }
    for (uint32_t place = 0; place < event->field_count; place++) {
        designpath_field field = {event->event, event->fields[place]};
        if (!may_have_field(design, field)) add_unknown(unknown, field);
    }
}

static uint32_t stop_at(designpath_room *room, const designpath_step *step) {
    uint32_t place = 1;
    while (place < room->stop_count && (room->stops[place].part != step->part || room->stops[place].event != step->event)) place++;
    if (place < room->stop_count) return place;
    room->stops[place] = (designpath_stop){.part = step->part, .event = step->event, .previous = step->from};
    room->stops[place].depth = room->stops[step->from].depth + 1u;
    room->stop_count++;
    return place;
}

static void arrive(designpath_room *room, uint32_t stop) {
    room->stops[stop].step_end = room->step_count;
    for (uint32_t place = room->stops[stop].first_step; place < room->step_count; place++) {
        designpath_step *step = &room->steps[place];
        if (step->end == DESIGNPATH_TAKEN) step->arrival = stop_at(room, step);
    }
}

static void start(const designfit_tree *tree, uint32_t now, designpath_room *room) {
    room->step_count = 0;
    room->stop_count = 1;
    room->full = false;
    room->stops[0] = (designpath_stop){.part = DESIGNFIT_NONE, .event = now};
    designpath_hand_over(tree, (designpath_gift){0, DESIGNFIT_NONE, now}, room);
    for (uint32_t part = 0; part < tree->part_count; part++) {
        if (designpath_is_module(tree, part)) designpath_hand_over(tree, (designpath_gift){0, part, now}, room);
    }
    arrive(room, 0);
}

static void take(const designfit_tree *tree, uint32_t stop, designpath_room *room) {
    room->stops[stop].first_step = room->step_count;
    for (uint32_t place = 0; place < tree->give_count && !room->full; place++) {
        const designfit_give *give = &tree->gives[place];
        if (give->part != room->stops[stop].part || give->on != room->stops[stop].event) continue;
        designpath_hand_over(tree, (designpath_gift){stop, give->part, give->event}, room);
    }
    arrive(room, stop);
}

designpath_verdict designpath_walk(const designpath_design *design, const designpath_example *example, designpath_room *room) {
    memset(&room->unknown, 0, sizeof room->unknown);
    for (uint32_t place = 0; place < example->event_count; place++) find_unknown(design, &example->events[place], &room->unknown);
    if (room->unknown.count > 0) return DESIGNPATH_UNKNOWN;
    start(design->tree, designpath_event_now(example), room);
    for (uint32_t stop = 1; stop < room->stop_count && !room->full; stop++) take(design->tree, stop, room);
    if (room->full) return DESIGNPATH_UNFINISHED;
    return room->stop_count > 1 ? DESIGNPATH_POSSIBLE : DESIGNPATH_STUCK;
}
