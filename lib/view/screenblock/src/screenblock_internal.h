#ifndef LIB_VIEW_SCREENBLOCK_SRC_SCREENBLOCK_INTERNAL_H
#define LIB_VIEW_SCREENBLOCK_SRC_SCREENBLOCK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screenblock/screenblock_drawn.h"

__attribute__((warn_unused_result)) bool screenblock_setting_sound(const screenblock_setting *setting);
__attribute__((warn_unused_result)) bool screenblock_need_add(screenblock_need *all, const screenblock_need *more);
__attribute__((warn_unused_result)) bool screenblock_need_either(const screenblock_need *need);
__attribute__((warn_unused_result)) bool screenblock_need_same(const screenblock_need *one, const screenblock_need *other);

#endif
