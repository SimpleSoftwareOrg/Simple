#ifndef LIB_IO_POSIX_DL_SRC_STEPS_H
#define LIB_IO_POSIX_DL_SRC_STEPS_H

#include <stdbool.h>

#include "lib/io/posix_dl/posix_dl.h"

__attribute__((warn_unused_result)) pdl_result pdl_step_copy(pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_step_check(const pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_step_load(pdl_file *file, const pdl_order *order);
__attribute__((warn_unused_result)) pdl_result pdl_step_end(pdl_file *file, pdl_result result);
__attribute__((warn_unused_result)) pdl_result pdl_steps(pdl_file *file, const pdl_order *order, bool has_loader);

#endif
