#include <stddef.h>

#include "lib/ds/designfit/src/designfit_internal.h"

static bool comes_before(const designfit_finding *left, const designfit_finding *right) {
    if (left->rule != right->rule) return left->rule < right->rule;
    if (left->part != right->part) return left->part < right->part;
    return left->event == right->event ? left->other < right->other : left->event < right->event;
}

void designfit_add(designfit_report *report, designfit_finding finding) {
    uint32_t place = report->count < DESIGNFIT_FINDINGS ? report->count : DESIGNFIT_FINDINGS;
    report->count++;
    for (; place > 0 && comes_before(&finding, &report->findings[place - 1u]); place--) {
        if (place < DESIGNFIT_FINDINGS) report->findings[place] = report->findings[place - 1u];
    }
    if (place < DESIGNFIT_FINDINGS) report->findings[place] = finding;
}

bool designfit_check(const designfit_tree *tree, designfit_room *room, designfit_report *report) {
    if (report == NULL) return false;
    report->count = 0;
    if (room == NULL || !designfit_tree_valid(tree)) return false;
    designfit_check_circles(tree, report);
    if (report->count > 0) return true;
    designfit_check_parts(tree, report);
    designfit_check_lines(tree, report);
    designfit_check_rings(tree, room, report);
    return true;
}
