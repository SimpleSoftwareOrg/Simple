#ifndef LIB_DRV_ROOTTIMES_ROOTTIMES_H
#define LIB_DRV_ROOTTIMES_ROOTTIMES_H

#include "lib/drv/rootsetup/rootsetup.h"

void root_times_start(const root_crew *crew, bool wanted);
void root_times_turn_begin(root_memory *memory);
void root_times_turn_end(const root_crew *crew);
void root_times_end(const root_crew *crew);

void root_times_turned(root_memory *memory, core_str_t name);
__attribute__((warn_unused_result)) bool root_times_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery);

#endif
