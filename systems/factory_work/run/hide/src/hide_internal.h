#ifndef SYSTEMS_FACTORY_WORK_RUN_HIDE_SRC_HIDE_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_HIDE_SRC_HIDE_INTERNAL_H

#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

void hide_put_line_counted(core_buf_t *text, core_str_t line, size_t *reads);

#endif
