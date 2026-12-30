#ifndef SYSTEMS_FACTORY_WORK_PROJECTS_CATALOG_PROJECTS_KINDS_H
#define SYSTEMS_FACTORY_WORK_PROJECTS_CATALOG_PROJECTS_KINDS_H

#include "lib/mod/project/catalog/project_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    PROJECTS_SCOPE = 4,
    PROJECTS_SET = PROJECTS_SCOPE * EV_SCOPE_KINDS + 0,
    PROJECTS_HELD = PROJECTS_SCOPE * EV_SCOPE_KINDS + 1
};

extern const ev_catalog factory_projects_catalog;

#endif
