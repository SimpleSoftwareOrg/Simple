#ifndef APPS_FACTORY_HANDBACK_SRC_HANDBACK_FACTS_H
#define APPS_FACTORY_HANDBACK_SRC_HANDBACK_FACTS_H

#include <stdbool.h>

#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evhandback/evhandback.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

__attribute__((warn_unused_result)) const project_book *handback_projects(const evhost *host);
__attribute__((warn_unused_result)) bool handback_held(const project_book *book, char *into, size_t bytes);
__attribute__((warn_unused_result)) bool handback_ledger(const run_ledger_book *book, const project_book *projects, evhandback_answer *answer);
__attribute__((warn_unused_result)) bool handback_tasks(const task_book *book, evhandback_answer *answer);

#endif
