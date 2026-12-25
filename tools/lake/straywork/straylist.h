#ifndef TOOLS_LAKE_STRAYWORK_STRAYLIST_H
#define TOOLS_LAKE_STRAYWORK_STRAYLIST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { STRAYLIST_NAMES_MAX = 64, STRAYLIST_GROUPS_MAX = 16, STRAYLIST_NAME_BYTES = 31, STRAYLIST_KERNEL_BYTES = 15 };
enum { STRAYLIST_NO_NAME = STRAYLIST_NAMES_MAX };

typedef struct straylist {
    core_str_t name[STRAYLIST_NAMES_MAX];
    core_str_t group[STRAYLIST_GROUPS_MAX];
    uint32_t names;
    uint32_t groups;
} straylist;

bool straylist_read(straylist *list, core_str_t names, core_str_t groups);
uint32_t straylist_find(const straylist *list, core_str_t kernel_name);
bool straylist_booked(const straylist *list, core_str_t group);

#endif
