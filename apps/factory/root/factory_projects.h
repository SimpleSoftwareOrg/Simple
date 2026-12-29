#ifndef APPS_FACTORY_ROOT_FACTORY_PROJECTS_H
#define APPS_FACTORY_ROOT_FACTORY_PROJECTS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/projects/projects.h"
#include "lib/base/ports/ports.h"

enum { FACTORY_PROJECTS_WHY = 256 };

typedef struct factory_projects_given {
    core_str_t image;
    core_str_t toolchains;
    core_str_t label;
} factory_projects_given;

typedef struct factory_projects {
    projects_list list;
    char text[PROJECTS_FILE_MOST];
    char why[FACTORY_PROJECTS_WHY];
    bool filed;
    uint8_t reserved[7];
} factory_projects;

__attribute__((warn_unused_result)) const char *factory_projects_refusal(factory_projects *projects, ports_kfs_t data, const factory_projects_given *given);
__attribute__((warn_unused_result)) bool factory_projects_tools(const factory_projects *projects);
__attribute__((warn_unused_result)) const projects_row *factory_projects_first(const factory_projects *projects);

#endif
