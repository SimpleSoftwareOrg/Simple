#ifndef SYSTEMS_FACTORY_WORK_SHARED_FACTORY_PROJECTS_FACTORY_PROJECTS_H
#define SYSTEMS_FACTORY_WORK_SHARED_FACTORY_PROJECTS_FACTORY_PROJECTS_H

#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct factory_projects_state {
    project_book book;
} factory_projects_state;

extern const ev_module factory_projects_module;

#endif
