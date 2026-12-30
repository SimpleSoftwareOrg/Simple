#ifndef SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_KEEP_SRC_PROJECTS_KEEP_GLUE_H
#define SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_KEEP_SRC_PROJECTS_KEEP_GLUE_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_keep/projects_keep.h"

void projects_keep_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail);
void projects_keep_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail);

#endif
