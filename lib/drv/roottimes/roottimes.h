#ifndef LIB_DRV_ROOTTIMES_ROOTTIMES_H
#define LIB_DRV_ROOTTIMES_ROOTTIMES_H

#include "lib/drv/rootsetup/rootsetup.h"

enum { ROOT_TIMES_RUN = DRVLOOP_DRIVERS };

typedef struct root_times_switch {
    const evhost_config *before;
    uint64_t waited_ms;
    bool came_back;
} root_times_switch;

void root_times_start(const root_crew *crew, bool wanted);
void root_times_serving(const root_crew *crew);
void root_times_stopping(const root_crew *crew);
void root_times_switched(const root_crew *crew, const root_times_switch *how);
void root_times_turn_begin(root_memory *memory);
__attribute__((warn_unused_result)) uint8_t root_times_ran(root_memory *memory);
void root_times_turn_end(const root_crew *crew, core_str_t longest);
void root_times_end(const root_crew *crew);

__attribute__((warn_unused_result)) bool root_times_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery);

#endif
