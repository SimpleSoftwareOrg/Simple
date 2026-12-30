#ifndef LIB_DRV_NODEHEALTH_NODEHEALTH_H
#define LIB_DRV_NODEHEALTH_NODEHEALTH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodework_catalog.h"

enum {
    NODEHEALTH_NODES = NODEWORK_NODE_LAST + 1,
    NODEHEALTH_SUSPECT_MS = 5000,
    NODEHEALTH_AWAY_MS = 60000,
    NODEHEALTH_PAUSE_MS = 3000,
    NODEHEALTH_TURN_MS = 1000
};

typedef struct nodehealth_sign {
    uint64_t echo_ms;
    uint64_t echo_starts;
    uint16_t node;
} nodehealth_sign;

typedef struct nodehealth_node {
    uint64_t heard_ms;
    uint64_t echo_ms;
    uint8_t health;
    bool echoed;
} nodehealth_node;

typedef struct nodehealth {
    nodehealth_node nodes[NODEHEALTH_NODES];
    uint64_t starts;
    uint64_t turned_ms;
    uint32_t watched;
} nodehealth;

__attribute__((warn_unused_result)) bool nodehealth_init(nodehealth *health, uint32_t watched, uint64_t starts, uint64_t now_ms);
void nodehealth_heard(nodehealth *health, const nodehealth_sign *sign, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t nodehealth_turn(nodehealth *health, uint64_t now_ms, nodework_node_changed *changes, uint32_t capacity);

#endif
