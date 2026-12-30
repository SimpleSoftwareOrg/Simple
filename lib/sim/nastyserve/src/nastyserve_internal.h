#ifndef LIB_SIM_NASTYSERVE_SRC_NASTYSERVE_INTERNAL_H
#define LIB_SIM_NASTYSERVE_SRC_NASTYSERVE_INTERNAL_H

#include "lib/sim/nastyserve/nastyserve.h"

typedef struct nastyserve_pick {
    nastyserve_order order;
    simrng_t random;
} nastyserve_pick;

typedef struct nastyserve_turn {
    uint32_t fake;
    uint32_t number;
    bool message;
} nastyserve_turn;

typedef struct nastyserve_asked {
    const https_exchange *call;
    https_reply *reply;
    nastyserve_work work;
} nastyserve_asked;

typedef struct nastyserve_body {
    char *bytes;
    size_t len;
    size_t capacity;
} nastyserve_body;

__attribute__((warn_unused_result)) bool nastyserve_config_fits(const nastyserve_config *config);
__attribute__((warn_unused_result)) nastyserve_pick nastyserve_choose(const nastyserve *serve, const nastyserve_turn *turn);

__attribute__((warn_unused_result)) bool nastyserve_strange(nastyserve_body *body, nastyserve_pick *pick);

void nastyserve_work_name(nastyserve_work *work, const https_wire *wire);
void nastyserve_work_keep(nastyserve *serve, const nastyserve_work *work);

#endif
