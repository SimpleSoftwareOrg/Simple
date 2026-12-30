#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/designfit/src/designfit_internal.h"

enum { SEARCH_HALVES = 2 };

typedef struct walk {
    const designfit_give *gives;
    designfit_room *room;
    uint32_t count;
    uint32_t queued;
} walk;

static const designfit_give *at(const walk *steps, uint32_t place) {
    return &steps->gives[steps->room->order[place]];
}

static bool comes_before(const designfit_give *left, const designfit_give *right) {
    if (left->on != right->on) return left->on < right->on;
    return left->event == right->event ? left->part < right->part : left->event < right->event;
}

static void sort_in(walk *steps, uint32_t give) {
    uint16_t row = 0;
    if (give >= DESIGNFIT_LINES || steps->count >= DESIGNFIT_LINES || !core_narrow_u16(give, &row)) return;
    uint32_t place = steps->count++;
    for (; place > 0 && comes_before(&steps->gives[give], at(steps, place - 1u)); place--) {
        steps->room->order[place] = steps->room->order[place - 1u];
    }
    steps->room->order[place] = row;
}

static uint32_t first_on(const walk *steps, uint32_t event) {
    uint32_t low = 0;
    uint32_t high = steps->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (at(steps, middle)->on < event) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static void queue_all_on(walk *steps, uint32_t event) {
    uint32_t place = first_on(steps, event);
    if (place == steps->count || steps->room->seen[place]) return;
    steps->room->seen[place] = true;
    for (; place < steps->count && at(steps, place)->on == event; place++) {
        uint16_t entry = 0;
        if (place >= DESIGNFIT_LINES || steps->queued >= DESIGNFIT_LINES || !core_narrow_u16(place, &entry)) return;
        steps->room->queue[steps->queued] = entry;
        steps->queued++;
    }
}

static const designfit_give *closes(walk *steps, uint32_t event) {
    memset(steps->room->seen, 0, sizeof steps->room->seen);
    steps->queued = 0;
    queue_all_on(steps, event);
    for (uint32_t next = 0; next < steps->queued; next++) {
        const designfit_give *give = at(steps, steps->room->queue[next]);
        if (give->event == event) return give;
        if (give->event > event) queue_all_on(steps, give->event);
    }
    return NULL;
}

void designfit_check_rings(const designfit_tree *tree, designfit_room *room, designfit_report *report) {
    walk steps = {.gives = tree->gives, .room = room};
    for (uint32_t give = 0; give < tree->give_count; give++) {
        uint32_t part = tree->gives[give].part;
        if (!tree->parts[part].outside && !designfit_has_child(tree, part)) sort_in(&steps, give);
    }
    for (uint32_t place = 0; place < steps.count; place++) {
        uint32_t event = at(&steps, place)->on;
        if (place > 0 && at(&steps, place - 1u)->on == event) continue;
        const designfit_give *last = closes(&steps, event);
        if (last != NULL) designfit_add(report, (designfit_finding){DESIGNFIT_RING, last->part, event, DESIGNFIT_NONE});
    }
}
