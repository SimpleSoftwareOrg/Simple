#ifndef APPS_FACTORY_HARVEST_ROWS_HARVEST_ROWS_H
#define APPS_FACTORY_HARVEST_ROWS_HARVEST_ROWS_H

#include <stdbool.h>

#include "apps/factory/container/container.h"
#include "lib/drv/proc/proc.h"

enum { HARVEST_ROWS_IDS = 4, HARVEST_ROWS_CLEAR = 3, HARVEST_ROWS_CLEAR_BOTH = 4, HARVEST_ROWS_COUNT = 4 };

enum { HARVEST_ROWS_MEMORY_MIB = 2048, HARVEST_ROWS_MIB = 1048576 };

typedef struct harvest_rows {
    container_mount mounts[CONTAINER_MOUNTS_MAX];
    char prefix[CONTAINER_PREFIX_MAX + 1];
    container_list list;
    procd_template templates[PROCD_TEMPLATES_MAX];
    procd_program row;
    procd_template again_templates[PROCD_TEMPLATES_MAX];
    procd_program again;
    procd_template clear_templates[HARVEST_ROWS_CLEAR_BOTH];
    procd_program clear;
    char agent_name[CONTAINER_PREFIX_MAX + 2];
    procd_template agent_templates[HARVEST_ROWS_CLEAR];
    procd_program agent_clear;
} harvest_rows;

extern const char harvest_rows_program[];
extern const char harvest_rows_again_program[];
extern const char harvest_rows_clear_program[];
extern const char harvest_rows_agent_program[];

__attribute__((warn_unused_result)) bool harvest_rows_build(const container_spec *run, harvest_rows *rows);

#endif
