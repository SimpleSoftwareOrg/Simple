#include "systems/factory_crew/work/catalog/crew_purse.h"

uint64_t crew_purse_limit(const crew_purse_set *set) {
    return set->act == 0 ? 0 : set->limit;
}
