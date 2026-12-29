#ifndef LIB_VIEW_PAGEBLOCKS_HOLDS_PAGEBLOCKS_HOLDS_H
#define LIB_VIEW_PAGEBLOCKS_HOLDS_PAGEBLOCKS_HOLDS_H

#include <stdbool.h>

#include "lib/base/core/str.h"
#include "lib/view/blockpage/blockpage.h"

__attribute__((warn_unused_result)) bool pageblocks_holds_read(core_str_t holds, blockpage_page *page);

#endif
