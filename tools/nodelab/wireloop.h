#ifndef TOOLS_NODELAB_WIRELOOP_H
#define TOOLS_NODELAB_WIRELOOP_H

#include <stdio.h>

#include "lib/base/ports/ports.h"
#include "tools/nodelab/wirepass.h"

enum { WIRE_JOINS = 16 };

typedef struct wirejoin {
    uint32_t number;
    uint32_t node;
    int32_t sources[WIRE_WAYS];
    bool ended[WIRE_WAYS];
    wirepass passes[WIRE_WAYS];
} wirejoin;

typedef struct wireloop {
    int32_t listener;
    const char *path;
    ports_clock_t clock;
    FILE *log;
    uint32_t opened;
    wirerules rules;
    wirejoin joins[WIRE_JOINS];
} wireloop;

void wireloop_rules(wireloop *loop, const wirerules *rules);
bool wireloop_turn(wireloop *loop, uint32_t most_ms);

#endif
