#ifndef LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_INTERNAL_H
#define LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_INTERNAL_H

#include <stdint.h>

#include "lib/mod/nodework/nodeplace/nodeplace.h"

void nodeplace_nodes_read(const nodebook_state *book, nodeplace_node *nodes);
void nodeplace_node_take(nodeplace_node *node, const nodework_demand *demand);
nodeplace_rule nodeplace_rule_of(uint32_t number);

#endif
