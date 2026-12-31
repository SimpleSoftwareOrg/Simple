#ifndef SYSTEMS_FACTORY_WORK_RUN_HIDE_HIDE_H
#define SYSTEMS_FACTORY_WORK_RUN_HIDE_HIDE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

__attribute__((warn_unused_result)) size_t hide_bytes(core_str_t line, size_t place);
__attribute__((warn_unused_result)) size_t hide_step(core_str_t line, size_t place, bool *hide);
void hide_put_line(core_buf_t *text, core_str_t line);
void hide_put_line_counted(core_buf_t *text, core_str_t line, size_t *reads);

#endif
