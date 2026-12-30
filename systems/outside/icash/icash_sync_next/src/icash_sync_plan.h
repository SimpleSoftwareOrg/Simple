#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_NEXT_SRC_ICASH_SYNC_PLAN_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_NEXT_SRC_ICASH_SYNC_PLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync_next/icash_sync_next.h"

typedef struct icash_sync_plan {
    icash_arg arg;
    uint16_t operation;
    uint8_t reserved[6];
} icash_sync_plan;

__attribute__((warn_unused_result)) bool icash_sync_detail_due(const icash_sync_sync *sync, const icash_sync_clock *clock);
__attribute__((warn_unused_result)) bool icash_sync_pick_push(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick);
__attribute__((warn_unused_result)) bool icash_sync_pick_category(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick);
__attribute__((warn_unused_result)) bool icash_sync_pull_first_page(icash_sync_plan *pick);

#endif
