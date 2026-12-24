#ifndef LIB_VIEW_LAYOUT_TESTS_LAYOUT_KIT_H
#define LIB_VIEW_LAYOUT_TESTS_LAYOUT_KIT_H

#include <stdbool.h>

#include "lib/view/layout/layout.h"

layout_rc kit_read(layout *tree, const char *text);
const char *kit_write(const layout *tree);
const char *kit_after(const char *before, const char *change);
bool kit_is_empty(const layout *tree);

#endif
