#include "lib/ds/designfit/src/designfit_internal.h"

static bool has_line(const designfit_tree *tree, uint32_t part) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        if (tree->lines[place].part == part) return true;
    }
    return false;
}

static bool is_lowest_of_a_circle(const designfit_tree *tree, uint32_t part) {
    uint32_t above = tree->parts[part].parent;
    for (uint32_t steps = 0; steps < tree->part_count && above > part && above != DESIGNFIT_NONE; steps++) above = tree->parts[above].parent;
    return above == part;
}

static designfit_rule rule_of(const designfit_tree *tree, uint32_t place) {
    const designfit_part *part = &tree->parts[place];
    bool children = designfit_has_child(tree, place);
    if (part->last && children) return DESIGNFIT_LAST_WITH_CHILDREN;
    if (part->outside && !part->last) return DESIGNFIT_UPPER_OUTSIDE;
    return (!part->last && !children) || !has_line(tree, place) ? DESIGNFIT_EMPTY : DESIGNFIT_NO_RULE;
}

void designfit_check_circles(const designfit_tree *tree, designfit_report *report) {
    for (uint32_t place = 0; place < tree->part_count; place++) {
        if (is_lowest_of_a_circle(tree, place)) {
            designfit_add(report, (designfit_finding){DESIGNFIT_OWN_ANCESTOR, place, DESIGNFIT_NONE, tree->parts[place].parent});
        }
    }
}

void designfit_check_parts(const designfit_tree *tree, designfit_report *report) {
    for (uint32_t place = 0; place < tree->part_count; place++) {
        designfit_rule rule = rule_of(tree, place);
        if (rule != DESIGNFIT_NO_RULE) designfit_add(report, (designfit_finding){rule, place, DESIGNFIT_NONE, DESIGNFIT_NONE});
    }
}
