#ifndef TOOLS_MEASURE_PARTS_SRC_MEASUREPARTS_INTERNAL_H
#define TOOLS_MEASURE_PARTS_SRC_MEASUREPARTS_INTERNAL_H

#include "tools/measure/parts/measureparts.h"

typedef struct measureparts_sight {
    core_str_t screen;
    core_str_t folder;
    core_str_t element;
    core_str_t type;
    bool pressed;
    uint8_t reserved[7];
} measureparts_sight;

bool measureparts_folder_ok(core_str_t folder);
measureparts_fault measureparts_take(measureparts_list *list, const measureparts_sight *sight);
int measureparts_compare(const measureparts_list *left, uint32_t left_place, const measureparts_list *right, uint32_t right_place);

#endif
