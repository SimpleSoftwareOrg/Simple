#include <string.h>

#include "lib/ds/designpath/src/designpath_internal.h"

static designpath_place place_at(const designfit_tree *tree, const designpath_stop *stop) {
    return (designpath_place){tree->parts[stop->part].name, stop->event, DESIGNFIT_NONE};
}

static bool counts(const designpath_step *step, bool lost) {
    return lost ? step->end == DESIGNPATH_LOST : step->from > 0;
}

static bool is_said(const designpath_room *room, uint32_t place, bool lost) {
    const designpath_step *step = &room->steps[place];
    for (uint32_t before = 0; before < place; before++) {
        const designpath_step *old = &room->steps[before];
        if (!counts(old, lost) || old->event != step->event || old->giver != step->giver) continue;
        if (!lost || old->receiver == step->receiver) return true;
    }
    return false;
}

static void add_place(const designpath_room *room, uint32_t place, bool lost, designpath_places *places) {
    const designpath_step *step = &room->steps[place];
    if (!counts(step, lost) || is_said(room, place, lost)) return;
    if (places->count < DESIGNPATH_NAMED) {
        places->named[places->count] = (designpath_place){step->giver, step->event, lost ? step->receiver : DESIGNFIT_NONE};
    }
    places->count++;
}

static bool must_not_come(const designpath_example *example, uint32_t event) {
    for (uint32_t place = 0; place < example->event_count; place++) {
        if (example->events[place].role == DESIGNPATH_NEVER && example->events[place].event == event) return true;
    }
    return false;
}

static uint32_t stop_that_gives(const designpath_room *room, uint32_t event) {
    for (uint32_t place = 0; place < room->step_count; place++) {
        if (room->steps[place].event == event && room->steps[place].from > 0) return room->steps[place].from;
    }
    return 0;
}

static void add_expected(const designfit_tree *tree, uint32_t event, const designpath_room *room, designpath_answer *answer) {
    designpath_expected *expected = &answer->expected[answer->expected_count];
    uint32_t stop = stop_that_gives(room, event);
    expected->event = event;
    expected->way.count = stop == 0 ? 0 : room->stops[stop].depth;
    answer->expected_count++;
    if (stop == 0) answer->missing++;
    for (; stop > 0; stop = room->stops[stop].previous) {
        uint32_t place = room->stops[stop].depth - 1u;
        if (place < DESIGNPATH_NAMED) expected->way.named[place] = place_at(tree, &room->stops[stop]);
    }
}

static void tell(const designfit_tree *tree, const designpath_example *example, designpath_room *room, designpath_answer *answer) {
    for (uint32_t place = 0; place < example->event_count; place++) {
        if (example->events[place].role == DESIGNPATH_THEN) add_expected(tree, example->events[place].event, room, answer);
    }
    for (uint32_t place = 0; place < room->step_count; place++) {
        add_place(room, place, true, &answer->lost);
        if (must_not_come(example, room->steps[place].event)) add_place(room, place, false, &answer->forbidden);
    }
    if (room->stop_count > 1) answer->last = tree->parts[room->stops[room->stop_count - 1u].part].name;
    if (answer->missing > 0) answer->verdict = DESIGNPATH_STUCK;
    uint32_t ring = designpath_find_ring(tree, room);
    if (ring == 0) return;
    answer->has_ring = true;
    answer->ring = place_at(tree, &room->stops[ring]);
}

bool designpath_follow(const designpath_design *design, const designpath_example *example, designpath_room *room, designpath_answer *answer) {
    if (answer == NULL) return false;
    memset(answer, 0, sizeof *answer);
    answer->last = DESIGNFIT_NONE;
    if (room == NULL || !designpath_design_valid(design) || !designpath_example_valid(example)) return false;
    answer->verdict = designpath_walk(design, example, room);
    if (answer->verdict == DESIGNPATH_UNKNOWN) {
        answer->unknown = room->unknown;
        return true;
    }
    answer->steps = room->step_count;
    if (answer->verdict != DESIGNPATH_UNFINISHED) tell(design->tree, example, room, answer);
    return true;
}
