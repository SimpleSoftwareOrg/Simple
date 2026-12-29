#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_PURSE_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_PURSE_H

#include <stdint.h>

#include "systems/factory_crew/work/catalog/crew_money_records.h"

__attribute__((warn_unused_result)) uint64_t crew_purse_limit(const crew_purse_set *set);

#endif
