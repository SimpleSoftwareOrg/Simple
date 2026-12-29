#ifndef LIB_SIM_QUEUESIM_QUEUESIM_H
#define LIB_SIM_QUEUESIM_QUEUESIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"

typedef struct queuesim_place {
    const evplan *plan;
    const ev_system *system;
    uint16_t number;
    uint16_t services;
    uint16_t tick;
    uint16_t want;
    uint16_t go;
    uint16_t done;
} queuesim_place;

typedef struct queuesim_result {
    uint32_t waiting;
    uint32_t first_gos;
    uint32_t most_gos;
    uint32_t kept;
    uint32_t went_once;
    uint32_t ended_once;
    uint32_t out_of_order;
    uint32_t others;
    uint32_t left;
    bool same_after_replay;
} queuesim_result;

__attribute__((warn_unused_result)) bool queuesim_run(const queuesim_place *place, queuesim_result *result);

#endif
