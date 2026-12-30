#ifndef APPS_FACTORY_ROOT_FACTORY_OTHERS_H
#define APPS_FACTORY_ROOT_FACTORY_OTHERS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/app/factory_programs.h"
#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_agent.h"
#include "apps/factory/root/factory_dirs.h"
#include "lib/drv/rootserve/rootserve.h"

enum { FACTORY_OTHERS_WHY = 192 };

typedef struct factory_others_room {
    const char *tools;
    factory_agent_box box;
    char mirror[ROOT_PATH_BYTES];
    char gate[ROOT_PATH_BYTES];
} factory_others_room;

typedef struct factory_others {
    factory_project_spec specs[FACTORY_PROJECTS_MORE];
    factory_others_room rooms[FACTORY_PROJECTS_MORE];
    uint32_t count;
    uint32_t reserved;
    char why[FACTORY_OTHERS_WHY];
} factory_others;

__attribute__((warn_unused_result)) bool factory_others_specs(factory_others *others, const projects_list *list, const factory_agent *agent,
                                                              const factory_programs_spec *first);
__attribute__((warn_unused_result)) const char *factory_others_refusal(factory_others *others, const factory_dirs *dirs);

#endif
