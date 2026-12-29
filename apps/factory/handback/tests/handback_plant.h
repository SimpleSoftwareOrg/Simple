#ifndef APPS_FACTORY_HANDBACK_TESTS_HANDBACK_PLANT_H
#define APPS_FACTORY_HANDBACK_TESTS_HANDBACK_PLANT_H

#include "apps/factory/handback/handback.h"

extern const evhost_skip_kind handback_plant_skip;

void handback_plant_make(handback_plan *plan, uint64_t presses);
__attribute__((warn_unused_result)) uint16_t handback_plant_kind(void);
void handback_plant_stop(handback_plan *plan, bool held);
void handback_plant_lift(handback_plan *plan);
void handback_plant_reopen(handback_plan *plan);
void handback_plant_before(handback_plan *plan);
void handback_plant_bookless(handback_plan *plan);
void handback_plant_guarded(handback_plan *plan);
void handback_plant_list(handback_plan *plan);

#endif
