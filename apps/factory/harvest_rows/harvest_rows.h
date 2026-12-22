#ifndef APPS_FACTORY_HARVEST_ROWS_HARVEST_ROWS_H
#define APPS_FACTORY_HARVEST_ROWS_HARVEST_ROWS_H

#include <stdbool.h>

#include "apps/factory/container/container.h"
#include "lib/drv/proc/proc.h"

enum { HARVEST_ROWS_IDS = 4 };

typedef struct harvest_rows {
    container_mount mounts[CONTAINER_MOUNTS_MAX];
    char prefix[CONTAINER_PREFIX_MAX + 1];
    container_list list;
    procd_template templates[PROCD_TEMPLATES_MAX];
    procd_program row;
} harvest_rows;

extern const char harvest_rows_program[];

bool harvest_rows_build(const container_spec *run, harvest_rows *rows);

#endif
