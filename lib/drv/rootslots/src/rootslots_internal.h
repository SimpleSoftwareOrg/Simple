#ifndef LIB_DRV_ROOTSLOTS_SRC_ROOTSLOTS_INTERNAL_H
#define LIB_DRV_ROOTSLOTS_SRC_ROOTSLOTS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"

__attribute__((warn_unused_result)) bool root_slot_add(root_wiring *wiring, const root_wish *wish, uint8_t slot);
__attribute__((warn_unused_result)) bool root_socket_entry(const ev_entry *entry);

#endif
