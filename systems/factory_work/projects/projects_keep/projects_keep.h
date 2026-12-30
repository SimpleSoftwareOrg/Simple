#ifndef SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_KEEP_PROJECTS_KEEP_H
#define SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_KEEP_PROJECTS_KEEP_H

#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct projects_keep_state {
    project_book book;
} projects_keep_state;

extern const ev_module projects_keep_module;

#endif
