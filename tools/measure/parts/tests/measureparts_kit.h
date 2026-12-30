#ifndef TOOLS_MEASURE_PARTS_TESTS_MEASUREPARTS_KIT_H
#define TOOLS_MEASURE_PARTS_TESTS_MEASUREPARTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/measure/parts/measureparts.h"

measureparts_list *measureparts_kit_list(uint32_t which);
measureparts_answer measureparts_kit_screens(measureparts_list *list, const char *folder, const char *text);
const char *measureparts_kit_line(const char *screen, const char *element, const char *type);
const char *measureparts_kit_written(const measureparts_list *list);
const char *measureparts_kit_refused(const measureparts_list *list);
const char *measureparts_kit_changed(const measureparts_list *before, const measureparts_list *after);
measureparts_out measureparts_kit_out(uint32_t refused_write);
void measureparts_kit_require(bool holds);

#endif
