#ifndef LIB_DS_DESIGNPATH_SRC_DESIGNPATH_INTERNAL_H
#define LIB_DS_DESIGNPATH_SRC_DESIGNPATH_INTERNAL_H

#include "lib/ds/designpath/designpath.h"

typedef struct designpath_gift {
    uint32_t stop;
    uint32_t giver;
    uint32_t event;
} designpath_gift;

__attribute__((warn_unused_result)) bool designpath_design_valid(const designpath_design *design);
__attribute__((warn_unused_result)) bool designpath_example_valid(const designpath_example *example);
__attribute__((warn_unused_result)) bool designpath_is_module(const designfit_tree *tree, uint32_t part);
__attribute__((warn_unused_result)) uint32_t designpath_event_now(const designpath_example *example);
void designpath_hand_over(const designfit_tree *tree, designpath_gift gift, designpath_room *room);
__attribute__((warn_unused_result)) designpath_verdict designpath_walk(const designpath_design *design, const designpath_example *example,
                                                                       designpath_room *room);
__attribute__((warn_unused_result)) uint32_t designpath_find_ring(const designfit_tree *tree, designpath_room *room);

#endif
