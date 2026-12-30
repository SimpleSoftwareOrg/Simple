#ifndef LIB_DRV_ROOTTIMES_ROOTTIMES_H
#define LIB_DRV_ROOTTIMES_ROOTTIMES_H

#include "lib/drv/rootsetup/rootsetup.h"

void root_times_start(const root_crew *crew, bool wanted);
void root_times_turn_begin(root_memory *memory);
void root_times_turn_end(const root_crew *crew);
void root_times_end(const root_crew *crew);

__attribute__((warn_unused_result)) root_exchanger root_times_exchanger(root_memory *memory, root_exchanger inner);
__attribute__((warn_unused_result)) evhost_outlet root_times_outlet(root_memory *memory, evhost_outlet inner);
__attribute__((warn_unused_result)) drv root_times_driver(root_memory *memory, uint8_t slot, const char *name, drv inner);
__attribute__((warn_unused_result)) pageserve_asks root_times_asks(root_memory *memory, pageserve_asks inner);
__attribute__((warn_unused_result)) pageserve_presses root_times_presses(root_memory *memory, pageserve_presses inner);

#endif
