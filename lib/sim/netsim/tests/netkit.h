#ifndef LIB_SIM_NETSIM_TESTS_NETKIT_H
#define LIB_SIM_NETSIM_TESTS_NETKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/netsim/netsim.h"

enum { NETKIT_SEEN = 2048, NETKIT_BIG = 100 };

typedef struct netkit_seen {
    uint64_t at_ms;
    uint32_t number;
    netsim_path path;
} netkit_seen;

typedef struct netkit {
    netsim net;
    netsim_frame frame;
    netkit_seen seen[NETKIT_SEEN];
    uint32_t seen_count;
    uint32_t broken;
} netkit;

__attribute__((warn_unused_result)) bool netkit_open(netkit *kit, uint64_t seed);
__attribute__((warn_unused_result)) bool netkit_link(netkit *kit, netsim_path path, const netsim_link *link, uint64_t now_ms);
__attribute__((warn_unused_result)) bool netkit_send(netkit *kit, netsim_path path, uint32_t number, uint64_t now_ms);
void netkit_run_to(netkit *kit, uint64_t end_ms);
__attribute__((warn_unused_result)) uint32_t netkit_seen_on(const netkit *kit, netsim_path path);
__attribute__((warn_unused_result)) bool netkit_balanced(const netkit *kit);

#endif
