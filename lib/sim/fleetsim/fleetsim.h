#ifndef LIB_SIM_FLEETSIM_FLEETSIM_H
#define LIB_SIM_FLEETSIM_FLEETSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/nodehealth/nodehealth.h"
#include "lib/drv/nodekeep/nodekeep.h"
#include "lib/fmt/attemptfile/attemptfile.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/boxsim/boxsim.h"
#include "lib/sim/machinesim/machinesim.h"
#include "lib/sim/netsim/netsim.h"
#include "lib/sim/simrng/simrng.h"

enum { FLEETSIM_HOSTS = NETSIM_HOSTS, FLEETSIM_HEAD = 0, FLEETSIM_TURN_MS = 1000, FLEETSIM_BEAT_MS = 2000 };

enum { FLEETSIM_HEAD_FILES = 8, FLEETSIM_NODE_FILES = 140, FLEETSIM_NODE_CONTENT = 32768, FLEETSIM_NODE_DISK = 65536 };

typedef enum {
    FLEETSIM_SENT = 1, FLEETSIM_TAKEN, FLEETSIM_MISSED, FLEETSIM_BEGAN, FLEETSIM_ENDED,
    FLEETSIM_STORED, FLEETSIM_HEALTH, FLEETSIM_TURNED, FLEETSIM_OPENED, FLEETSIM_STOPPED
} fleetsim_what;

typedef struct fleetsim_note {
    uint64_t world_ms;
    uint64_t number;
    const unsigned char *bytes;
    uint32_t len;
    uint16_t host;
    uint16_t kind;
    fleetsim_what what;
    bool again;
} fleetsim_note;

typedef struct fleetsim_caller {
    void *context;
    const boxsim_script *(*script)(void *context, const attemptfile_spec *spec);
    void (*watch)(void *context, const fleetsim_note *note);
} fleetsim_caller;

typedef struct fleetsim_kinds {
    uint16_t system;
    uint16_t job_wanted;
    uint16_t report;
    uint16_t refused;
    uint16_t node_changed;
    uint16_t want;
} fleetsim_kinds;

typedef struct fleetsim_setup {
    uint64_t seed;
    int64_t wall_sec;
    uint32_t hosts;
    uint32_t cluster;
    const machinesim_profile *profiles;
    netsim_link link;
    fleetsim_caller caller;
    fleetsim_kinds kinds;
    evhost_config core;
    evhost_memory disk;
} fleetsim_setup;

typedef struct fleetsim_head {
    evhost core;
    rawfile_guard guard;
    nodehealth health;
    simrng_t random;
    uint64_t turn_at_ms;
    uint64_t beat_at_ms;
    bool up;
} fleetsim_head;

typedef struct fleetsim fleetsim;

typedef struct fleetsim_node {
    _Alignas(16) uint8_t disk[FLEETSIM_NODE_DISK];
    fleetsim *fleet;
    nodekeep keep;
    boxsim boxes;
    uint64_t box_ms;
    uint64_t turn_at_ms;
    uint16_t host;
    bool up;
} fleetsim_node;

struct fleetsim {
    fleetsim_setup setup;
    uint64_t world_ms;
    uint64_t trace;
    uint32_t stops;
    uint8_t record[ATTEMPTFILE_END_BYTES];
    netsim_frame taken;
    netsim_frame sent;
    fleetsim_head head;
    machinesim machines[FLEETSIM_HOSTS];
    fleetsim_node nodes[FLEETSIM_HOSTS];
    netsim net;
};

bool fleetsim_init(fleetsim *fleet, const fleetsim_setup *setup);
bool fleetsim_start(fleetsim *fleet, uint16_t host);
void fleetsim_kill(fleetsim *fleet, uint16_t host);
uint64_t fleetsim_ask(fleetsim *fleet, const nodework_job_wanted *wanted);
bool fleetsim_run_to(fleetsim *fleet, uint64_t world_ms);

#endif
