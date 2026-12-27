#ifndef APPS_FACTORY_HANDBACK_SRC_HANDBACK_FACTS_H
#define APPS_FACTORY_HANDBACK_SRC_HANDBACK_FACTS_H

#include <stdbool.h>

#include "lib/rt/evhandback/evhandback.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/task/task_keep/task_keep.h"

bool handback_ledger(const run_ledger_book *book, evhandback_answer *answer);
bool handback_tasks(const task_book *book, evhandback_answer *answer);

#endif
