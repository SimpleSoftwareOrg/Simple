#ifndef LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_INTERNAL_H
#define LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/nodeplace.h"

typedef struct nodeplace_way {
    nodeplace_rule rule;
    nodeplace_order before;
    nodeplace_fit fits;
} nodeplace_way;

bool nodeplace_has_size(const nodework_demand *size);
void nodeplace_nodes_read(const nodebook_state *book, nodeplace_node *nodes);
void nodeplace_node_take(nodeplace_node *node, const nodework_demand *demand);
uint64_t nodeplace_waited_ms(const nodeplace_request *request, uint64_t job);
uint32_t nodeplace_queue_fill(const nodeplace_request *request);
const nodebook_job *nodeplace_queue_take(const nodeplace_request *request, uint32_t *count);
const nodeplace_way *nodeplace_way_of(uint32_t number);

#endif
