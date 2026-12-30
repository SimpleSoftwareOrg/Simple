#ifndef LIB_SIM_NETSIM_NETSIM_H
#define LIB_SIM_NETSIM_NETSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"

#define NETSIM_NEVER UINT64_MAX

enum { NETSIM_HOSTS = 24, NETSIM_FRAMES = 512, NETSIM_FRAME_BYTES = 4096, NETSIM_MILLION = 1000000 };

typedef enum { NETSIM_OK = 0, NETSIM_E_HOST, NETSIM_E_SIZE } netsim_rc;

typedef struct netsim_path {
    uint16_t from;
    uint16_t into;
} netsim_path;

typedef struct netsim_link {
    uint32_t least_ms;
    uint32_t most_ms;
    uint32_t lost_ppm;
    uint32_t doubled_ppm;
    bool ordered;
    bool cut;
    bool stalled;
} netsim_link;

typedef struct netsim_frame {
    netsim_path path;
    uint32_t len;
    unsigned char bytes[NETSIM_FRAME_BYTES];
} netsim_frame;

typedef struct netsim_counts {
    uint64_t sent;
    uint64_t delivered;
    uint64_t lost;
    uint64_t doubled;
    uint64_t cut;
    uint64_t no_room;
} netsim_counts;

typedef struct netsim_way {
    netsim_link link;
    simrng_t random;
    uint64_t last_due_ms;
} netsim_way;

typedef struct netsim_place {
    uint64_t due_ms;
    uint64_t number;
    uint32_t len;
    netsim_path path;
    bool used;
    bool arrived;
} netsim_place;

typedef struct netsim {
    netsim_counts counts;
    uint64_t placed;
    uint32_t hosts;
    netsim_way ways[NETSIM_HOSTS][NETSIM_HOSTS];
    netsim_place places[NETSIM_FRAMES];
    unsigned char bytes[NETSIM_FRAMES][NETSIM_FRAME_BYTES];
} netsim;

__attribute__((warn_unused_result)) bool netsim_init(netsim *net, uint32_t hosts, const simrng_t *random);
__attribute__((warn_unused_result)) bool netsim_link_set(netsim *net, netsim_path path, const netsim_link *link, uint64_t now_ms);
__attribute__((warn_unused_result)) netsim_rc netsim_send(netsim *net, const netsim_frame *frame, uint64_t now_ms);
__attribute__((warn_unused_result)) uint64_t netsim_next_ms(const netsim *net);
__attribute__((warn_unused_result)) bool netsim_take(netsim *net, uint64_t now_ms, netsim_frame *frame);

#endif
