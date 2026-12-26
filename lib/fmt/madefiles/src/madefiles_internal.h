#ifndef LIB_FMT_MADEFILES_SRC_MADEFILES_INTERNAL_H
#define LIB_FMT_MADEFILES_SRC_MADEFILES_INTERNAL_H

#include <stdbool.h>

#include "lib/fmt/madefiles/madefiles.h"

bool madefiles_is_folder(core_str_t path);
bool madefiles_path_ok(core_str_t path);

#endif
