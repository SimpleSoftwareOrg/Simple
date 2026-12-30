#ifndef LIB_DRV_BOXOUT_SRC_BOXOUT_SIZE_H
#define LIB_DRV_BOXOUT_SRC_BOXOUT_SIZE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

__attribute__((warn_unused_result)) bool boxout_size(const ports_kfs_t *files, core_str_t name, uint64_t *size);

#endif
