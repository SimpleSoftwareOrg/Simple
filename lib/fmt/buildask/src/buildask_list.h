#ifndef LIB_FMT_BUILDASK_SRC_BUILDASK_LIST_H
#define LIB_FMT_BUILDASK_SRC_BUILDASK_LIST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

bool buildask_list_valid(core_str_t list);
uint64_t buildask_list_count(core_str_t list);
bool buildask_list_holds(core_str_t list, core_str_t wanted);

#endif
