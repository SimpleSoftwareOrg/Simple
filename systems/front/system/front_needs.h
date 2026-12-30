#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_H

#include <stddef.h>

#include "lib/view/may/may.h"

typedef struct front_why {
    const char *action;
    const char *why;
} front_why;

typedef struct front_whys {
    const front_why *const *parts;
    const size_t *part_counts;
    size_t part_count;
} front_whys;

typedef struct front_page_argument {
    const char *read;
    const char *argument;
} front_page_argument;

enum { FRONT_PAGE_READS = 21, FRONT_PAGE_ARGUMENTS = 21 };

extern const may_needs front_needs;
extern const front_whys front_need_whys;
extern const char *const front_page_reads[FRONT_PAGE_READS];
extern const front_page_argument front_page_arguments[FRONT_PAGE_ARGUMENTS];

#endif
