#include <stddef.h>

#include "lib/ds/designpath/src/designpath_internal.h"

static bool counts_valid(const designfit_tree *tree) {
    if (tree->part_count > DESIGNFIT_PARTS || tree->line_count > DESIGNFIT_LINES || tree->give_count > DESIGNFIT_LINES) return false;
    if (tree->parts == NULL && tree->part_count > 0) return false;
    return (tree->lines != NULL || tree->line_count == 0) && (tree->gives != NULL || tree->give_count == 0);
}

static bool place_valid(const designfit_tree *tree, uint32_t place) {
    return place == DESIGNFIT_NONE || place < tree->part_count;
}

static bool part_valid(const designfit_tree *tree, uint32_t place) {
    const designfit_part *part = &tree->parts[place];
    for (uint32_t before = 0; before < place; before++) {
        if (tree->parts[before].name == part->name) return false;
    }
    return part->name != DESIGNFIT_NONE && place_valid(tree, part->parent);
}

static bool line_valid(const designfit_tree *tree, const designfit_line *line) {
    return line->part < tree->part_count && line->way <= DESIGNFIT_RECORDED && place_valid(tree, line->partner);
}

static bool tree_valid(const designfit_tree *tree) {
    for (uint32_t place = 0; place < tree->part_count; place++) {
        if (!part_valid(tree, place)) return false;
    }
    for (uint32_t place = 0; place < tree->line_count; place++) {
        if (!line_valid(tree, &tree->lines[place])) return false;
    }
    for (uint32_t place = 0; place < tree->give_count; place++) {
        if (tree->gives[place].part >= tree->part_count) return false;
    }
    return true;
}

bool designpath_design_valid(const designpath_design *design) {
    if (design == NULL || design->tree == NULL || design->field_count > DESIGNPATH_FIELDS) return false;
    return (design->fields != NULL || design->field_count == 0) && counts_valid(design->tree) && tree_valid(design->tree);
}

static bool event_valid(const designpath_event *event) {
    if (event->role > DESIGNPATH_NEVER || event->field_count > DESIGNPATH_EVENT_FIELDS) return false;
    if (event->fields == NULL) return event->field_count == 0;
    for (uint32_t place = 0; place < event->field_count; place++) {
        if (event->fields[place] == DESIGNFIT_NONE) return false;
    }
    return true;
}

bool designpath_example_valid(const designpath_example *example) {
    uint32_t now = 0;
    uint32_t asked = 0;
    if (example == NULL || example->events == NULL || example->event_count > DESIGNPATH_EVENTS) return false;
    for (uint32_t place = 0; place < example->event_count; place++) {
        if (!event_valid(&example->events[place])) return false;
        if (example->events[place].role == DESIGNPATH_WHEN) now++;
        if (example->events[place].role >= DESIGNPATH_THEN) asked++;
    }
    return now == 1 && asked > 0;
}

bool designpath_is_module(const designfit_tree *tree, uint32_t part) {
    for (uint32_t place = 0; place < tree->part_count; place++) {
        if (tree->parts[place].parent == part) return false;
    }
    return true;
}

uint32_t designpath_event_now(const designpath_example *example) {
    uint32_t place = 0;
    while (example->events[place].role != DESIGNPATH_WHEN) place++;
    return example->events[place].event;
}
