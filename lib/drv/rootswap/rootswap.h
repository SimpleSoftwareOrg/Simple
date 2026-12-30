#ifndef LIB_DRV_ROOTSWAP_ROOTSWAP_H
#define LIB_DRV_ROOTSWAP_ROOTSWAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/drv/root/src/root_internal.h"
#include "lib/drv/socket/socket.h"
#include "lib/rt/evhost/evhost.h"

enum {
    ROOTSWAP_FOLD_COST = 20000000,
    ROOTSWAP_DRAIN_MS = 1000,
    ROOTSWAP_AGAIN_MS = 5000,
    ROOTSWAP_GIVE_UP_MS = 600000,
    ROOTSWAP_READY_MS = 5000,
    ROOTSWAP_BACKLOG = 64,
    ROOTSWAP_SAID_BYTES = 256
};

typedef enum { ROOTSWAP_NOTHING = 0, ROOTSWAP_GOING, ROOTSWAP_FOUND } rootswap_found;

typedef enum { ROOTSWAP_REFUSED = 0, ROOTSWAP_SWITCHED, ROOTSWAP_BACK } rootswap_end;

typedef struct rootswap_sight {
    uint64_t now_ms;
    const ports_kfs_t *data;
} rootswap_sight;

typedef struct rootswap_ended {
    rootswap_end end;
    bool wanted;
    const char *sentence;
} rootswap_ended;

typedef struct rootswap_port {
    void *context;
    rootswap_found (*look)(void *context, const rootswap_sight *sight, const root_config **config);
    bool (*instead)(void *context, const root_config **config);
    bool (*begins)(void *context, const rootswap_sight *sight, const rawfile_place *place);
    bool (*begun)(void *context, rawfile_place *place);
    bool (*settled)(void *context, const rootswap_sight *sight, const rootswap_ended *how);
    bool (*wants_back)(void *context, const rootswap_sight *sight);
    void (*ended)(void *context, const rootswap_ended *ended);
} rootswap_port;

typedef enum { ROOTSWAP_LOOKING = 0, ROOTSWAP_FOLDING, ROOTSWAP_DRAINING, ROOTSWAP_OPENING } rootswap_step;

typedef struct rootswap {
    rootswap_port port;
    root_world world;
    const root_world *real;
    char said[ROOTSWAP_SAID_BYTES];
    root_job running;
    root_job other;
    root_words words;
    evhost_beside beside;
    sock parked;
    root_ports ports;
    rootswap_step step;
    rawfile_place place;
    uint32_t rows_changed;
    uint64_t again_ms;
    uint64_t give_up_ms;
    uint64_t until_ms;
    uint64_t shut_ms;
} rootswap;

__attribute__((warn_unused_result)) int32_t rootswap_turn(rootswap *swap);
__attribute__((warn_unused_result)) int32_t rootswap_main(const root_config *config, const rootswap_port *port, const root_words *words);
__attribute__((warn_unused_result)) const char *rootswap_part(const void *place);

#endif
