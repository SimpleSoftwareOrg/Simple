#ifndef LIB_DRV_BOXGROUP_SRC_BOXGROUP_PARTS_H
#define LIB_DRV_BOXGROUP_SRC_BOXGROUP_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/boxgroup/boxgroup.h"

__attribute__((warn_unused_result)) bool boxgroup_path(boxgroup *group, core_str_t folder, const char *file);
__attribute__((warn_unused_result)) bool boxgroup_put(boxgroup *group, core_str_t folder, const char *file, core_str_t text);
void boxgroup_hand_down(boxgroup *group);
__attribute__((warn_unused_result)) uint32_t boxgroup_asked(const boxgroup_limits *limits);
__attribute__((warn_unused_result)) uint32_t boxgroup_set_limits(boxgroup *group);
__attribute__((warn_unused_result)) boxgroup_rc boxgroup_clear(boxgroup *group);

#endif
