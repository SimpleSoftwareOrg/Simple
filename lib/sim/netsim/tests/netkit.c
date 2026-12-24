#include "lib/sim/netsim/tests/netkit.h"

#include <string.h>

enum { HOSTS = 4, WORD_BYTES = 4 };

static uint32_t length_of(uint32_t number) {
    return number % NETKIT_BIG == 0 ? NETSIM_FRAME_BYTES : WORD_BYTES * (1u + number % NETKIT_BIG);
}

static void fill(netsim_frame *frame, uint32_t number) {
    frame->len = length_of(number);
    for (uint32_t offset = 0; offset < frame->len; offset += WORD_BYTES) {
        memcpy(frame->bytes + offset, &number, WORD_BYTES);
    }
}

static bool is_whole(const netsim_frame *frame, uint32_t number) {
    if (frame->len != length_of(number)) {
        return false;
    }
    for (uint32_t offset = 0; offset < frame->len; offset += WORD_BYTES) {
        if (memcmp(frame->bytes + offset, &number, WORD_BYTES) != 0) {
            return false;
        }
    }
    return true;
}

static void note(netkit *kit, uint64_t at_ms) {
    uint32_t number = 0;
    memcpy(&number, kit->frame.bytes, sizeof number);
    if (!is_whole(&kit->frame, number) || kit->seen_count == NETKIT_SEEN) {
        kit->broken++;
        return;
    }
    kit->seen[kit->seen_count] = (netkit_seen){at_ms, number, kit->frame.path};
    kit->seen_count++;
}

bool netkit_open(netkit *kit, uint64_t seed) {
    simrng_t random;
    memset(kit, 0, sizeof *kit);
    simrng_seed(&random, seed);
    return netsim_init(&kit->net, HOSTS, &random);
}

bool netkit_link(netkit *kit, netsim_path path, const netsim_link *link, uint64_t now_ms) {
    return netsim_link_set(&kit->net, path, link, now_ms);
}

bool netkit_send(netkit *kit, netsim_path path, uint32_t number, uint64_t now_ms) {
    kit->frame.path = path;
    fill(&kit->frame, number);
    return netsim_send(&kit->net, &kit->frame, now_ms) == NETSIM_OK;
}

void netkit_run_to(netkit *kit, uint64_t end_ms) {
    uint64_t at_ms = netsim_next_ms(&kit->net);
    while (at_ms <= end_ms) {
        while (netsim_take(&kit->net, at_ms, &kit->frame)) {
            note(kit, at_ms);
        }
        at_ms = netsim_next_ms(&kit->net);
    }
}

uint32_t netkit_seen_on(const netkit *kit, netsim_path path) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit->seen_count; index++) {
        count += kit->seen[index].path.from == path.from && kit->seen[index].path.into == path.into ? 1u : 0u;
    }
    return count;
}

bool netkit_balanced(const netkit *kit) {
    const netsim_counts *counts = &kit->net.counts;
    return kit->broken == 0 && counts->delivered == kit->seen_count &&
           counts->sent + counts->doubled == counts->delivered + counts->lost + counts->cut + counts->no_room;
}
