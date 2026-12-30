#ifndef SYSTEMS_FACTORY_WORK_SHARED_FACTORY_PROJECTS_SRC_FACTORY_PROJECTS_GLUE_H
#define SYSTEMS_FACTORY_WORK_SHARED_FACTORY_PROJECTS_SRC_FACTORY_PROJECTS_GLUE_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/shared/factory_projects/factory_projects.h"

void factory_projects_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail);
void factory_projects_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail);

#endif
