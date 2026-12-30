#ifndef LIB_VIEW_LAYOUT_TESTS_LAYOUT_KIT_H
#define LIB_VIEW_LAYOUT_TESTS_LAYOUT_KIT_H

#include <stdbool.h>

#include "lib/view/layout/layout.h"

__attribute__((warn_unused_result)) layout_rc kit_read(layout *tree, const char *text);
__attribute__((warn_unused_result)) const char *layout_kit_write(const layout *tree);
__attribute__((warn_unused_result)) const char *kit_after(const char *before, const char *change);
__attribute__((warn_unused_result)) bool kit_is_empty(const layout *tree);

#endif
