#ifndef LIB_DRV_BOXGROUP_SRC_BOXGROUP_PARTS_H
#define LIB_DRV_BOXGROUP_SRC_BOXGROUP_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/boxgroup/boxgroup.h"

bool boxgroup_path(boxgroup *group, core_str_t folder, const char *file);
bool boxgroup_put(boxgroup *group, core_str_t folder, const char *file, core_str_t text);
void boxgroup_hand_down(boxgroup *group);
uint32_t boxgroup_asked(const boxgroup_limits *limits);
uint32_t boxgroup_set_limits(boxgroup *group);
boxgroup_rc boxgroup_clear(boxgroup *group);

#endif
