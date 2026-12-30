#ifndef LIB_FMT_MADEFILES_SRC_MADEFILES_INTERNAL_H
#define LIB_FMT_MADEFILES_SRC_MADEFILES_INTERNAL_H

#include <stdbool.h>

#include "lib/fmt/madefiles/madefiles.h"

__attribute__((warn_unused_result)) bool madefiles_is_folder(core_str_t path);
__attribute__((warn_unused_result)) bool madefiles_path_ok(core_str_t path);

#endif
