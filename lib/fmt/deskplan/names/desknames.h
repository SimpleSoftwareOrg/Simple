#ifndef LIB_FMT_DESKPLAN_NAMES_DESKNAMES_H
#define LIB_FMT_DESKPLAN_NAMES_DESKNAMES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

bool desknames_valid(core_str_t name, size_t *bad_at);
bool desknames_same(core_str_t left, core_str_t right);

#endif
