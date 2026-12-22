#ifndef TOOLS_E2E_APP_SRC_NEW_LINES_H
#define TOOLS_E2E_APP_SRC_NEW_LINES_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

bool new_lines_split(core_str_t text, core_buf_t *into);
bool new_lines_join(core_str_t lines, core_buf_t *into);

#endif
