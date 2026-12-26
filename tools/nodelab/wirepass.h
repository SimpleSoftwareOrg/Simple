#ifndef TOOLS_NODELAB_WIREPASS_H
#define TOOLS_NODELAB_WIREPASS_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/nodelab/wirerules.h"

enum { WIREPASS_BYTES = 65536 };

typedef struct wirepass {
    wirerule rule;
    uint32_t left;
    uint32_t start;
    uint32_t held;
    bool deaf;
    char bytes[WIREPASS_BYTES];
    uint32_t came[WIREPASS_BYTES];
} wirepass;

typedef struct wireroom {
    char *ptr;
    uint32_t len;
} wireroom;

void wirepass_start(wirepass *pass, wirerule rule);
void wirepass_rule(wirepass *pass, wirerule rule);
void wirepass_deafen(wirepass *pass);

wireroom wirepass_room(wirepass *pass);
void wirepass_add(wirepass *pass, uint32_t len, uint64_t now_ms);

core_str_t wirepass_due(const wirepass *pass, uint64_t now_ms);
bool wirepass_sent(wirepass *pass, uint32_t len);
uint32_t wirepass_wait(const wirepass *pass, uint64_t now_ms, uint32_t most_ms);

#endif
