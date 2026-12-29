#ifndef LIB_VIEW_PAGEBLOCKS_BOUND_SRC_PAGEBLOCKS_BOUND_INTERNAL_H
#define LIB_VIEW_PAGEBLOCKS_BOUND_SRC_PAGEBLOCKS_BOUND_INTERNAL_H

#include "lib/view/pageblocks/bound/pageblocks_bound.h"

__attribute__((warn_unused_result)) bool pageblocks_settings_sound(const pageblocks_part *part);
__attribute__((warn_unused_result)) bool pageblocks_setting_fits(const pageblocks_part *part, const char *parameter, const face_argument *argument);

#endif
