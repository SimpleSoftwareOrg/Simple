#ifndef TOOLS_LANDWATCH_SRC_LANDWATCH_INTERNAL_H
#define TOOLS_LANDWATCH_SRC_LANDWATCH_INTERNAL_H

#include <stdbool.h>

#include "tools/landwatch/landwatch.h"

landwatch_row *landwatch_find(landwatch *watch, core_str_t tree);
landwatch_row *landwatch_find_or_add(landwatch *watch, core_str_t tree);
bool landwatch_differs(const landwatch_row *row);
bool landwatch_is_wrong_green(const landwatch_row *row);

#endif
