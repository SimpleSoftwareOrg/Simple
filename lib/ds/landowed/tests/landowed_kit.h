#ifndef LIB_DS_LANDOWED_TESTS_LANDOWED_KIT_H
#define LIB_DS_LANDOWED_TESTS_LANDOWED_KIT_H

#include <stdint.h>

#include "lib/ds/landowed/landowed.h"

enum { LANDOWED_KIT_TIME = 5000, LANDOWED_KIT_CHECK = 700 };

__attribute__((warn_unused_result)) landowed_rc landowed_kit_name(landowed *table, landowed_change change, uint64_t first_folder, uint32_t count);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_agree(landowed *table, landowed_change change);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_gone(landowed *table, uint32_t change);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_land(landowed *table, uint32_t landing, const landowed_build *build);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_land_one(landowed *table, uint32_t landing, landowed_change change, landowed_red red);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_break(landowed *table, uint32_t landing, landowed_change change, landowed_red red);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_task(landowed *table, landowed_red red, uint32_t task);
__attribute__((warn_unused_result)) landowed_rc landowed_kit_green(landowed *table, uint32_t landing, landowed_red red);

#endif
