#ifndef LIB_DRV_ROOTWATCH_ROOTWATCH_H
#define LIB_DRV_ROOTWATCH_ROOTWATCH_H

#include "lib/drv/rootsetup/rootsetup.h"

__attribute__((warn_unused_result)) int32_t root_watch_fits(const root_crew *crew, const root_watch_plan *plan);
__attribute__((warn_unused_result)) int32_t root_watch_stands(const root_crew *crew);
void root_watch_begin(const root_crew *crew, const root_watch_plan *plan);
__attribute__((warn_unused_result)) bool root_watch_turn(const root_crew *crew);

#endif
