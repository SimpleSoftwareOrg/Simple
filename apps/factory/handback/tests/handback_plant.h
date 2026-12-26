#ifndef APPS_FACTORY_HANDBACK_TESTS_HANDBACK_PLANT_H
#define APPS_FACTORY_HANDBACK_TESTS_HANDBACK_PLANT_H

#include "apps/factory/handback/handback.h"

extern const evhost_skip_kind handback_plant_skip;

void handback_plant_make(handback_plan *plan, uint64_t presses);
uint16_t handback_plant_kind(void);

#endif
