#ifndef TOOLS_LAKE_USAGE_WINDOW_SRC_USAGE_WINDOW_INTERNAL_H
#define TOOLS_LAKE_USAGE_WINDOW_SRC_USAGE_WINDOW_INTERNAL_H

#include <stdint.h>

#include "tools/lake/usage/window/usage_window.h"

enum { USAGE_POINT_PPM = 10000 };

const usage_window_sample *usage_window_sample_at(const usage_window *window, uint32_t index);

#endif
