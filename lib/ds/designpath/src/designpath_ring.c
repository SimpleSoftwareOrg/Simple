#include <string.h>

#include "lib/ds/designpath/src/designpath_internal.h"

static uint32_t queue_next(const designfit_tree *tree, uint32_t stop, designpath_room *room, uint32_t queued) {
    for (uint32_t place = room->stops[stop].first_step; place < room->stops[stop].step_end; place++) {
        const designpath_step *step = &room->steps[place];
        if (step->end != DESIGNPATH_TAKEN || room->seen[step->arrival] || tree->parts[step->part].outside) continue;
        room->seen[step->arrival] = true;
        room->queue[queued] = step->arrival;
        queued++;
    }
    return queued;
}

static bool closes(const designfit_tree *tree, uint32_t stop, designpath_room *room) {
    memset(room->seen, 0, sizeof room->seen);
    uint32_t queued = queue_next(tree, stop, room, 0);
    for (uint32_t next = 0; next < queued && !room->seen[stop]; next++) queued = queue_next(tree, room->queue[next], room, queued);
    return room->seen[stop];
}

static bool comes_before(const designfit_tree *tree, const designpath_stop *left, const designpath_stop *right) {
    if (left->event != right->event) return left->event < right->event;
    return tree->parts[left->part].name < tree->parts[right->part].name;
}

uint32_t designpath_find_ring(const designfit_tree *tree, designpath_room *room) {
    uint32_t found = 0;
    for (uint32_t stop = 1; stop < room->stop_count; stop++) {
        if (found > 0 && !comes_before(tree, &room->stops[stop], &room->stops[found])) continue;
        if (closes(tree, stop, room)) found = stop;
    }
    return found;
}
