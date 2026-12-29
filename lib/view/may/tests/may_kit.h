#ifndef LIB_VIEW_MAY_TESTS_MAY_KIT_H
#define LIB_VIEW_MAY_TESTS_MAY_KIT_H

#include "lib/view/may/may.h"

enum { KIT_PLANTS = 1, KIT_TOOLS = 2, KIT_WATER = 3, KIT_AREAS = 3, KIT_WIDE = 16 };
enum { KIT_NONE_ARMED = 0, KIT_PLANTS_ARMED = 1, KIT_TOOLS_ARMED = 2, KIT_BOTH_ARMED = 3, KIT_WATER_ARMED = 4, KIT_ALL_ARMED = 7 };
enum { KIT_NOW = 1000, KIT_PEOPLE = 8 };

__attribute__((warn_unused_result)) const may_areas *may_kit_areas(uint32_t armed);
__attribute__((warn_unused_result)) const may_areas *may_kit_wide(void);
__attribute__((warn_unused_result)) const may_needs *may_kit_needs(const may_need *rows, size_t count, uint32_t armed);
__attribute__((warn_unused_result)) may_person *may_kit_person(uint8_t flags);
void may_kit_give(may_person *person, uint16_t area, uint8_t level, int64_t until_s);
__attribute__((warn_unused_result)) may_person *may_kit_holder(uint16_t area, uint8_t level, int64_t until_s);
__attribute__((warn_unused_result)) may_asking may_kit_asks(const may_person *person, uint8_t door);

#endif
