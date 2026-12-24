#ifndef TOOLS_HWMETER_HWTURN_H
#define TOOLS_HWMETER_HWTURN_H

#include <stdbool.h>

#include "lib/fmt/hwline/hwline.h"
#include "tools/hwmeter/hwread.h"

bool hwturn_fill(const hwshot *before, const hwshot *after, hwline *line);

#endif
