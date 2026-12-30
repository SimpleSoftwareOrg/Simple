#ifndef LIB_VIEW_PAGELOOK_PAGELOOK_CLEAN_H
#define LIB_VIEW_PAGELOOK_PAGELOOK_CLEAN_H

#include <stddef.h>

#include "lib/base/core/str.h"

__attribute__((warn_unused_result)) core_str_t pagelook_clean(char *words, size_t capacity, core_str_t text);

#endif
