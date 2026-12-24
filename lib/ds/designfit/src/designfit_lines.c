#include "lib/ds/designfit/src/designfit_internal.h"

typedef struct ends {
    bool found;
    bool other_layout;
} ends;

static bool is_edge(const designfit_tree *tree, const designfit_line *line) {
    return line->partner == tree->parts[line->part].parent;
}

static bool answers(const designfit_line *line, const designfit_line *far, bool edge) {
    if (far->part != line->partner || far->event != line->event) return false;
    if (edge) return (far->way == DESIGNFIT_IN) == (line->way == DESIGNFIT_IN);
    return far->partner == line->part && (far->way == DESIGNFIT_IN) != (line->way == DESIGNFIT_IN);
}

static bool has_other_layout(const designfit_line *line, const designfit_line *far) {
    return far->layout != 0 && line->layout != 0 && far->layout != line->layout;
}

static ends far_ends(const designfit_tree *tree, const designfit_line *line) {
    ends result = {false, false};
    bool edge = is_edge(tree, line);
    if (line->partner == DESIGNFIT_NONE) return (ends){edge, false};
    if (!edge && tree->parts[line->partner].parent != tree->parts[line->part].parent) return result;
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *far = &tree->lines[place];
        if (!answers(line, far, edge)) continue;
        result.found = true;
        if (has_other_layout(line, far)) result.other_layout = edge || line->way == DESIGNFIT_IN;
    }
    return result;
}

static void check_ends(const designfit_tree *tree, const designfit_line *line, designfit_report *report) {
    ends far = far_ends(tree, line);
    designfit_rule rule = line->way == DESIGNFIT_IN ? DESIGNFIT_NO_SENDER : DESIGNFIT_NO_RECEIVER;
    if (!far.found) designfit_add(report, (designfit_finding){rule, line->part, line->event, line->partner});
    if (far.other_layout) designfit_add(report, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, line->part, line->event, line->partner});
}

static void check_record(const designfit_tree *tree, const designfit_line *line, designfit_report *report) {
    uint32_t parent = tree->parts[line->part].parent;
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *far = &tree->lines[place];
        if (far->part != parent || far->event != line->event || far->way != DESIGNFIT_RECORDED) continue;
        if (has_other_layout(line, far)) designfit_add(report, (designfit_finding){DESIGNFIT_OTHER_LAYOUT, line->part, line->event, parent});
    }
}

static bool is_carried(const designfit_tree *tree, const designfit_line *line) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *child = &tree->lines[place];
        if (child->event != line->event || tree->parts[child->part].parent != line->part) continue;
        if (child->way == line->way && (child->partner == line->part || line->way == DESIGNFIT_RECORDED)) return true;
        if (line->way == DESIGNFIT_RECORDED && child->way == DESIGNFIT_OUT && child->partner == line->part) return true;
    }
    return false;
}

static void check_edge(const designfit_tree *tree, const designfit_line *line, designfit_report *report) {
    designfit_rule rule = line->way == DESIGNFIT_IN ? DESIGNFIT_NO_CHILD_TAKES : DESIGNFIT_NO_CHILD_SENDS;
    if (designfit_has_child(tree, line->part) && !is_carried(tree, line)) {
        designfit_add(report, (designfit_finding){rule, line->part, line->event, line->partner});
    }
}

static bool comes_from_outside(const designfit_tree *tree, uint32_t event) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *line = &tree->lines[place];
        if (line->event == event && line->way == DESIGNFIT_IN && line->partner == DESIGNFIT_NONE && is_edge(tree, line)) return true;
    }
    return false;
}

static bool comes_before(const designfit_line *left, const designfit_line *right) {
    return left->partner == right->partner ? left->way < right->way : left->partner < right->partner;
}

static bool is_sender(const designfit_tree *tree, const designfit_line *line) {
    return line->way != DESIGNFIT_IN && !designfit_has_child(tree, line->part);
}

static void check_sender(const designfit_tree *tree, const designfit_line *line, designfit_report *report) {
    uint32_t first = line->part;
    if (!is_sender(tree, line)) return;
    for (uint32_t place = 0; place < tree->line_count; place++) {
        const designfit_line *other = &tree->lines[place];
        if (other->event != line->event || !is_sender(tree, other)) continue;
        if (other->part == line->part && comes_before(other, line)) return;
        if (other->part < first) first = other->part;
    }
    if (comes_from_outside(tree, line->event)) first = DESIGNFIT_NONE;
    if (first != line->part) designfit_add(report, (designfit_finding){DESIGNFIT_SECOND_SENDER, line->part, line->event, first});
}

void designfit_check_lines(const designfit_tree *tree, designfit_report *report) {
    for (uint32_t place = 0; place < tree->line_count; place++) {
        if (tree->lines[place].way == DESIGNFIT_RECORDED) check_record(tree, &tree->lines[place], report);
        else check_ends(tree, &tree->lines[place], report);
        check_edge(tree, &tree->lines[place], report);
        check_sender(tree, &tree->lines[place], report);
    }
}
