#include <stddef.h>

#include "lib/ds/designfit/src/designfit_internal.h"

static bool part_valid(const designfit_tree *tree, uint32_t place) {
    uint32_t parent = tree->parts[place].parent;
    for (uint32_t before = 0; before < place; before++) {
        if (tree->parts[before].name == tree->parts[place].name) return false;
    }
    return parent == DESIGNFIT_NONE || parent < tree->part_count;
}

static bool line_valid(const designfit_tree *tree, uint32_t place) {
    const designfit_line *line = &tree->lines[place];
    for (uint32_t before = 0; before < place; before++) {
        const designfit_line *old = &tree->lines[before];
        if (old->part == line->part && old->event == line->event && old->way == line->way && old->partner == line->partner) return false;
    }
    return line->part < tree->part_count && line->way <= DESIGNFIT_RECORDED &&
           (line->partner == DESIGNFIT_NONE || (line->partner < tree->part_count && line->way != DESIGNFIT_RECORDED));
}

static bool counts_valid(const designfit_tree *tree) {
    if (tree->part_count > DESIGNFIT_PARTS || tree->line_count > DESIGNFIT_LINES || tree->give_count > DESIGNFIT_LINES) return false;
    if (tree->parts == NULL && tree->part_count > 0) return false;
    return (tree->lines != NULL || tree->line_count == 0) && (tree->gives != NULL || tree->give_count == 0);
}

static bool gives_valid(const designfit_tree *tree) {
    for (uint32_t place = 0; place < tree->give_count; place++) {
        if (tree->gives[place].part >= tree->part_count) return false;
    }
    return true;
}

bool designfit_tree_valid(const designfit_tree *tree) {
    if (tree == NULL || !counts_valid(tree)) return false;
    for (uint32_t place = 0; place < tree->part_count; place++) {
        if (!part_valid(tree, place)) return false;
    }
    for (uint32_t place = 0; place < tree->line_count; place++) {
        if (!line_valid(tree, place)) return false;
    }
    return gives_valid(tree);
}

bool designfit_has_child(const designfit_tree *tree, uint32_t part) {
    for (uint32_t place = 0; place < tree->part_count; place++) {
        if (tree->parts[place].parent == part) return true;
    }
    return false;
}
