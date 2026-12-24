#ifndef TOOLS_HWMETER_HWLEVEL_H
#define TOOLS_HWMETER_HWLEVEL_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum { HWLEVEL_GIVEN_MAX = 4, HWLEVEL_MAX = 16, HWLEVEL_GROUPS_MAX = HWLEVEL_MAX - 1, HWLEVEL_PATH_MAX = 1024 };

typedef enum hwlevel_rc {
    HWLEVEL_OK = 0,
    HWLEVEL_BAD_PATH,
    HWLEVEL_TOO_MANY,
    HWLEVEL_INSIDE,
    HWLEVEL_TOO_DEEP,
    HWLEVEL_NO_OWN
} hwlevel_rc;

typedef struct hwlevel_set {
    core_str_t given[HWLEVEL_GIVEN_MAX];
    core_str_t group[HWLEVEL_GROUPS_MAX];
    uint32_t givens;
    uint32_t groups;
    char own[HWLEVEL_PATH_MAX];
} hwlevel_set;

hwlevel_rc hwlevel_find(core_str_t own, core_str_t given, hwlevel_set *set);

#endif
