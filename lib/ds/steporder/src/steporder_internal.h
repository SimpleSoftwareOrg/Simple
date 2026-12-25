#ifndef LIB_DS_STEPORDER_SRC_STEPORDER_INTERNAL_H
#define LIB_DS_STEPORDER_SRC_STEPORDER_INTERNAL_H

#include <stdint.h>

#include "lib/ds/steporder/steporder.h"

steporder_row *steporder_row_at(const steporder *order, uint32_t step);
void steporder_push(steporder *order, uint32_t step);
uint32_t steporder_pop(steporder *order);
void steporder_open(steporder *order, uint32_t step);
void steporder_spread(steporder *order);

#endif
