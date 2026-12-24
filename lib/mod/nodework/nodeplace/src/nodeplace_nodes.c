#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

static uint64_t left_of(uint64_t size, uint64_t used) {
    return size > used ? size - used : 0;
}

static uint32_t left_of_32(uint32_t size, uint32_t used) {
    return size > used ? size - used : 0;
}

static nodework_demand room_of(const nodework_demand *size, const nodework_demand *used) {
    return (nodework_demand){.memory_bytes = left_of(size->memory_bytes, used->memory_bytes),
                             .disk_bytes = left_of(size->disk_bytes, used->disk_bytes),
                             .network_bytes = left_of(size->network_bytes, used->network_bytes),
                             .cpu_milli = left_of_32(size->cpu_milli, used->cpu_milli),
                             .disk_operations = left_of_32(size->disk_operations, used->disk_operations)};
}

static uint32_t open_tries(const nodebook_state *book, uint16_t number) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &book->tries[index];
        if (row->node == number && nodebook_try_open(row)) count++;
    }
    return count;
}

bool nodeplace_has_size(const nodework_demand *size) {
    return size->memory_bytes != 0 && size->cpu_milli != 0;
}

void nodeplace_nodes_read(const nodebook_state *book, nodeplace_node *nodes) {
    for (uint16_t number = 0; number < NODEBOOK_NODES; number++) {
        const nodebook_node *known = &book->nodes[number];
        nodework_demand used = nodebook_room_used(book, number);
        nodeplace_node node = {.size = known->size, .room = room_of(&known->size, &used), .health = known->health};
        node.open_tries = open_tries(book, number);
        node.places = nodebook_places_used(book, number);
        node.open = known->health == NODEWORK_HEALTHY && known->no_new_work == 0 && known->no_room == 0 &&
                    node.places < NODEWORK_TRIES_MOST && nodeplace_has_size(&known->size);
        nodes[number] = node;
    }
}

void nodeplace_node_take(nodeplace_node *node, const nodework_demand *demand) {
    node->room = room_of(&node->room, demand);
    node->open_tries++;
    node->places++;
    if (node->places >= NODEWORK_TRIES_MOST) node->open = false;
}

bool nodeplace_fits(const nodeplace_node *node, const nodework_demand *demand) {
    const nodework_demand *room = &node->room;
    return node->open && demand->memory_bytes <= room->memory_bytes && demand->disk_bytes <= room->disk_bytes &&
           demand->network_bytes <= room->network_bytes && demand->cpu_milli <= room->cpu_milli &&
           demand->disk_operations <= room->disk_operations;
}
