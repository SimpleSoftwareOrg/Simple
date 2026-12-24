#ifndef TOOLS_NODELAB_WIRELOOP_H
#define TOOLS_NODELAB_WIRELOOP_H

#include <poll.h>
#include <stdio.h>

#include "lib/base/ports/ports.h"
#include "tools/nodelab/wirepass.h"

enum { WIRE_JOINS = 16, WIRE_LEAVE_MS = 2000, WIRE_LEAVES = 1 + WIRE_JOINS * WIRE_WAYS, WIRE_POLLS = WIRE_LEAVES + WIRE_JOINS };

typedef struct wirejoin {
    uint32_t number;
    uint32_t node;
    int32_t sources[WIRE_WAYS];
    bool ended[WIRE_WAYS];
    wirepass passes[WIRE_WAYS];
} wirejoin;

typedef struct wireleave {
    int32_t source;
    uint64_t until_ms;
} wireleave;

typedef struct wireloop {
    int32_t listener;
    const char *path;
    ports_clock_t clock;
    FILE *log;
    uint32_t opened;
    wirerules rules;
    wirejoin joins[WIRE_JOINS];
    wireleave leaves[WIRE_JOINS];
    char waste[WIREPASS_BYTES];
    struct pollfd polls[WIRE_POLLS];
} wireloop;

void wireloop_rules(wireloop *loop, const wirerules *rules);
bool wireloop_turn(wireloop *loop, uint32_t most_ms);

#endif
