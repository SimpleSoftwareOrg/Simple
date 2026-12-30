#ifndef LIB_DS_DESIGNFIT_SRC_DESIGNFIT_INTERNAL_H
#define LIB_DS_DESIGNFIT_SRC_DESIGNFIT_INTERNAL_H

#include "lib/ds/designfit/designfit.h"

__attribute__((warn_unused_result)) bool designfit_tree_valid(const designfit_tree *tree);
__attribute__((warn_unused_result)) bool designfit_has_child(const designfit_tree *tree, uint32_t part);
void designfit_add(designfit_report *report, designfit_finding finding);
void designfit_check_circles(const designfit_tree *tree, designfit_report *report);
void designfit_check_parts(const designfit_tree *tree, designfit_report *report);
void designfit_check_lines(const designfit_tree *tree, designfit_report *report);
void designfit_check_rings(const designfit_tree *tree, designfit_room *room, designfit_report *report);

#endif
