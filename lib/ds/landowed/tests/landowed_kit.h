#ifndef LIB_DS_LANDOWED_TESTS_LANDOWED_KIT_H
#define LIB_DS_LANDOWED_TESTS_LANDOWED_KIT_H

#include <stdint.h>

#include "lib/ds/landowed/landowed.h"

enum { LANDOWED_KIT_TIME = 5000, LANDOWED_KIT_CHECK = 700 };

landowed_rc landowed_kit_name(landowed *table, landowed_change change, uint64_t first_folder, uint32_t count);
landowed_rc landowed_kit_agree(landowed *table, landowed_change change);
landowed_rc landowed_kit_gone(landowed *table, uint32_t change);
landowed_rc landowed_kit_land(landowed *table, uint32_t landing, const landowed_build *build);
landowed_rc landowed_kit_land_one(landowed *table, uint32_t landing, landowed_change change, landowed_red red);
landowed_rc landowed_kit_break(landowed *table, uint32_t landing, landowed_change change, landowed_red red);
landowed_rc landowed_kit_task(landowed *table, landowed_red red, uint32_t task);
landowed_rc landowed_kit_green(landowed *table, uint32_t landing, landowed_red red);

#endif
