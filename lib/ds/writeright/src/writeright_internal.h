#ifndef LIB_DS_WRITERIGHT_SRC_WRITERIGHT_INTERNAL_H
#define LIB_DS_WRITERIGHT_SRC_WRITERIGHT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

__attribute__((warn_unused_result)) bool writeright_good(core_str_t path, bool star_allowed);
__attribute__((warn_unused_result)) size_t writeright_covers(core_str_t folder, core_str_t path);

#endif
