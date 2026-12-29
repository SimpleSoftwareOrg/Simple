#ifndef LIB_VIEW_SPANROWS_SRC_SPANROWS_INTERNAL_H
#define LIB_VIEW_SPANROWS_SRC_SPANROWS_INTERNAL_H

#include "lib/view/spanrows/spanrows.h"

enum { SPANROWS_NOWHERE = SPANROWS_SPANS_MAX + 1, SPANROWS_LEFT_OUT };

enum { SPANROWS_MICROSECONDS_IN_SECOND = 1000000 };

typedef struct spanrows_work {
    const spanrows_span *spans;
    spanrows_room *room;
    spanrows *rows;
    uint64_t now_us;
    uint64_t from_us;
    uint64_t whole_us;
    uint32_t count;
    uint32_t step;
} spanrows_work;

__attribute__((warn_unused_result)) spanrows_answer spanrows_take_keys(const spanrows_work *work);
void spanrows_find_causes(const spanrows_work *work);
void spanrows_cut_rings(const spanrows_work *work);

void spanrows_set_order(const spanrows_work *work);
void spanrows_find_slowest(const spanrows_work *work);

#endif
